#include <stdarg.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "sim.h"
#include "ic_registry.h"
#include "ic_timing.h"
#include "ic_memory.h"

/* An event-driven simulation: every output change is an event at a certain
   picosecond, and only the ICs behind a changed net are evaluated again.

   Between frames everything worth keeping is in the Circuit (pin values and
   seq_state), so after any edit the netlist here is simply built anew. */

typedef int64_t SimTime; /* picoseconds */
#define SIM_NS ((SimTime)1000)
#define SIM_US ((SimTime)1000000)
#define SIM_MS ((SimTime)1000000000)

#define FRAME_TIME (1000 * SIM_MS / 60)
/* Keeps a circuit that never settles (a ring oscillator) from freezing the
   window. Time then simply passes more slowly. */
#define MAX_EVENTS_PER_FRAME 15000
#define OSCILLATION_FRAMES 3 /* this many in a row used up make it a finding */

/* Half a period of a TLC555 without its RC network, which Isonic doesn't have. */
#define TIMER_HALF_PERIOD (500 * SIM_MS)

#define LONG_AGO (-1000000 * SIM_MS)
#define SIM_NEVER INT64_MAX

/* Inside this file a signal is SIG_LOW, SIG_HIGH, X (some level, but unknown)
   or, for nets and tri-state outputs, SIG_HIZ. A net whose drivers fight is
   SIG_CONFLICT; every input reads that, and a floating net, as X. */
#define X SIG_UNKNOWN

/* An X that lasts longer than this comes from a pin nobody wired up, which
   diagnostics.c shows. A shorter one is a signal on its way. */
#define TRANSIENT SIM_US

/* A pulse shorter than this part of the output's delay is swallowed, one
   shorter than the second part comes out as X: the output may or may not reach
   a valid level. Datasheets say nothing about this, both are assumptions. */
#define PULSE_SWALLOWED 0.2
#define PULSE_UNCERTAIN 0.5

/* Delays are specified for 50 pF. More load slows an output down by about this
   much (between the 50 pF and 150 pF columns of the SN74HC373 datasheet). */
#define RATED_LOAD_PF 50.0f
#define LOAD_NS_PER_PF 0.1f

/* Two drivers overlap for a moment at every bus handover, only longer ones are
   reported. One that lasts is visible anyway, see diagnostics.c. */
#define OVERLAP_MIN (50 * SIM_NS)
#define OVERLAP_MAX SIM_MS

#define NONE (-1)

/* While settling there are no delays and no checks, outputs follow their inputs
   at once. First every latch holds what it has stored, so that LE lines on their
   way to their final level can't open one by accident. */
typedef enum { NOT_SETTLING, SETTLING_LATCHES_HELD, SETTLING } Settling;

typedef enum { EV_DRIVE, EV_TIMER, EV_BUSY_OVER } EventKind;

typedef struct {
    SimTime t;
    uint32_t id; /* order among events of the same time, and what a pending change is matched by */
    EventKind kind;
    int target; /* pin or component, depending on kind */
} Event;

#define PENDING_MAX 6
typedef struct {
    SimTime t;
    uint32_t event_id;
    unsigned char value;
    int latch;
} Pending;

/* `latch` here and below: the latch IC a signal's last change came out of, also
   through gates, or NONE. */
typedef struct {
    int net;
    unsigned char is_output, is_input; /* both for PIN_BIDIR, neither for PIN_POWER */
    /* outputs only: */
    unsigned char value;  /* what the pin drives right now */
    unsigned char target; /* what it will drive once all delays have passed */
    unsigned char pending_count;
    int latch;
    int changes; /* in this frame */
    Pending pending[PENDING_MAX]; /* in order of time */
} PinState;

typedef struct {
    unsigned char value;
    unsigned char fixed; /* SIG_LOW/SIG_HIGH on a ground/power plane (SIG_CONFLICT on both), else SIG_HIZ */
    unsigned char dirty;
    float capacitance;
    SimTime changed;
    int low_driver, high_driver; /* pins of the ICs fighting in a conflict, or NONE */
    int latch;
    int driver_first, driver_count; /* in net_drivers: a pin, or pin_total + input index */
    int load_first, load_count;     /* in net_loads: pins */
} Net;

typedef struct {
    int wire_id;
    int net;
    unsigned char value;
} InputState;

/* An input that acts on its edges: LE, CLK, CLR, WE. For a RAM CE and WE
   together, low while a write runs. */
typedef struct {
    unsigned char level;     /* the last defined one, X if there was none yet */
    SimTime rise, fall;      /* last edges */
    SimTime undefined_since; /* SIM_NEVER while defined */
} ControlPin;

typedef enum {
    EDGE_NONE,
    EDGE_RISE,
    EDGE_FALL,
    EDGE_GLITCH /* undefined for a moment, now back at the old level */
} Edge;

typedef struct {
    int in_use;
    const IC_Def *def;
    const IC_Timing *timing;
    int unit;
    int pin_count;
    unsigned changed; /* inputs whose net changed at the current time */
    int queued;
    ControlPin control; /* LE, CLK or WE */

    unsigned char seq_state[IC_SEQ_STATE_BYTES]; /* only for TIMED_GATE */

    /* latch */
    int open;
    unsigned char bits[8];
    unsigned char bits_before[8]; /* before LE opened */
    int data_latch;               /* another open latch that data came through while this one was open, or NONE */
    SimTime data_latch_time;

    /* counter; for a timer, count is its output */
    ControlPin clear;
    unsigned count, count_before; /* before the last clear */
    int short_low;                /* CLK was low too briefly, the next falling edge may be missed */
    SimTime phase_start;
    uint32_t timer_event; /* 0 = not running */

    /* EEPROM, RAM */
    unsigned char *mem;
    int writing, write_ignored, write_address;
    SimTime write_start, busy_until, address_changed, ce_changed, oe_changed;
    unsigned char written;
} CompState;

#define FINDINGS_MAX 64

static struct {
    unsigned topology_version; /* of the circuit this was built from, 0 = none */
    SimTime now;
    uint32_t last_event_id;
    uint32_t coin_flips;
    Settling settling;
    int busy_frames; /* in a row that used up MAX_EVENTS_PER_FRAME */

    CompState *comps;
    int comp_total;
    PinState *pins; /* comp_total * MAX_PINS_PER_COMPONENT */
    int pin_total;
    InputState *inputs;
    int input_total;
    int *wire_nets; /* NONE for unused slots */
    int wire_total;
    Net *nets;
    int net_total;
    int *net_drivers, *net_loads;

    int *dirty_nets, *dirty_comps;
    int dirty_net_count, dirty_comp_count;

    Event *heap;
    int heap_count, heap_capacity;

    SimFinding findings[FINDINGS_MAX];
    int finding_count;
} g;

/* ---- small helpers ---- */

static uint32_t hash_mix(uint32_t h, uint32_t v) {
    h ^= v + 0x9e3779b9u + (h << 6) + (h >> 2);
    h ^= h >> 16;
    h *= 0x7feb352du;
    h ^= h >> 15;
    return h;
}

/* 0..1, always the same for the same arguments. */
static float hash_unit(uint32_t a, uint32_t b) {
    return (float)(hash_mix(hash_mix(0x51ed270bu, a), b) & 0xFFFF) / 65536.0f;
}

/* Decides how something ends that a real chip leaves to chance. Repeating the
   same steps gives the same result. */
static int coin_flip(int comp) {
    return (hash_mix(hash_mix(0x6a09e667u, (uint32_t)g.comps[comp].unit), g.coin_flips++) >> 7) & 1;
}

static SimTime ns_to_time(float ns) {
    return (SimTime)((double)ns * (double)SIM_NS + 0.5);
}

static double time_to_ns(SimTime t) {
    return (double)t / (double)SIM_NS;
}

static int pin_id(int comp, int pin_index) {
    return comp * MAX_PINS_PER_COMPONENT + pin_index;
}

/* The pin numbers below are the datasheets', starting at 1. */
static const Net *pin_net(int comp, int number) {
    return &g.nets[g.pins[pin_id(comp, number - 1)].net];
}

static int is_floating(int comp, int number) {
    return pin_net(comp, number)->value == SIG_HIZ;
}

static SignalValue read_pin(int comp, int number) {
    unsigned char v = pin_net(comp, number)->value;
    return v == SIG_LOW || v == SIG_HIGH ? (SignalValue)v : X;
}

/* One per kind and IC, the first one counts unless a later one is worse. */
static void report(int is_error, int comp, int number, const char *summary, const char *format, ...) {
    SimFinding *f = NULL;
    for (int i = 0; i < g.finding_count && f == NULL; i++) {
        if (g.findings[i].component_id == comp && strcmp(g.findings[i].summary, summary) == 0) f = &g.findings[i];
    }
    if (f != NULL && f->is_error >= is_error) return;
    if (f == NULL) {
        if (g.finding_count == FINDINGS_MAX) return;
        f = &g.findings[g.finding_count++];
    }
    f->is_error = is_error;
    f->component_id = comp;
    f->pin_index = number - 1;
    snprintf(f->summary, sizeof(f->summary), "%s", summary);
    va_list args;
    va_start(args, format);
    vsnprintf(f->detail, sizeof(f->detail), format, args);
    va_end(args);
}

int sim_finding_count(void) {
    return g.finding_count;
}

const SimFinding *sim_finding(int index) {
    return &g.findings[index];
}

/* ---- event queue: a binary heap ---- */

static int event_before(const Event *a, const Event *b) {
    return a->t != b->t ? a->t < b->t : a->id < b->id;
}

/* Returns the event's id. */
static uint32_t push_event(SimTime t, EventKind kind, int target) {
    uint32_t id = ++g.last_event_id;
    if (g.heap_count == g.heap_capacity) {
        int capacity = g.heap_capacity > 0 ? g.heap_capacity * 2 : 1024;
        Event *grown = realloc(g.heap, (size_t)capacity * sizeof(*grown));
        if (grown == NULL) return id; /* the change is lost, but nothing breaks */
        g.heap = grown;
        g.heap_capacity = capacity;
    }
    Event e = { t, id, kind, target };
    int i = g.heap_count++;
    while (i > 0 && event_before(&e, &g.heap[(i - 1) / 2])) {
        g.heap[i] = g.heap[(i - 1) / 2];
        i = (i - 1) / 2;
    }
    g.heap[i] = e;
    return id;
}

static Event pop_event(void) {
    Event first = g.heap[0];
    Event e = g.heap[--g.heap_count];
    int i = 0;
    for (;;) {
        int child = 2 * i + 1;
        if (child >= g.heap_count) break;
        if (child + 1 < g.heap_count && event_before(&g.heap[child + 1], &g.heap[child])) child++;
        if (!event_before(&g.heap[child], &e)) break;
        g.heap[i] = g.heap[child];
        i = child;
    }
    g.heap[i] = e;
    return first;
}

/* An event whose change was replaced or withdrawn stays in the heap and is
   skipped when its turn comes. */
static int event_is_live(const Event *e) {
    const PinState *p = &g.pins[e->target];
    switch (e->kind) {
        case EV_DRIVE: return p->pending_count > 0 && p->pending[0].event_id == e->id;
        case EV_TIMER: return g.comps[e->target].timer_event == e->id;
        default: return 1;
    }
}

/* ---- delays and driving outputs ---- */

/* Every IC has its own speed, like parts out of a bag, and its pins differ a
   little. It depends on Component.unit, so it stays the same for good. */
static SimTime pick_delay(int comp, int pin_index, DelayRange range) {
    uint32_t unit = (uint32_t)g.comps[comp].unit;
    float speed = 0.75f * hash_unit(unit, 0xFFFF) + 0.25f * hash_unit(unit, (uint32_t)pin_index);
    float extra_pf = g.nets[g.pins[pin_id(comp, pin_index)].net].capacitance - RATED_LOAD_PF;
    if (extra_pf < 0) extra_pf = 0;
    return ns_to_time(timing_pick_ns(range, speed) + extra_pf * LOAD_NS_PER_PF);
}

static void mark_net_dirty(int net) {
    if (g.nets[net].dirty) return;
    g.nets[net].dirty = 1;
    g.dirty_nets[g.dirty_net_count++] = net;
}

/* Has the pin take on a value at time t. Changes already pending for later
   than that are withdrawn. filter_delay > 0 applies the pulse rules above. */
static void schedule_pin(int pin, SignalValue value, SimTime t, int latch, SimTime filter_delay) {
    PinState *p = &g.pins[pin];
    p->target = (unsigned char)value;
    if (g.settling) {
        if (p->value != value) mark_net_dirty(p->net);
        p->value = (unsigned char)value;
        p->pending_count = 0;
        return;
    }
    if (t <= g.now) t = g.now + 1;
    while (p->pending_count > 0 && p->pending[p->pending_count - 1].t >= t) p->pending_count--;
    int n = p->pending_count;
    if ((n > 0 ? p->pending[n - 1].value : p->value) == value) return;
    if (filter_delay > 0 && n > 0) {
        Pending *start = &p->pending[n - 1];
        unsigned char before = n > 1 ? p->pending[n - 2].value : p->value;
        double part = (double)(t - start->t) / (double)filter_delay;
        if (before == value && part < PULSE_SWALLOWED) {
            p->pending_count--;
            return;
        }
        if (before == value && part < PULSE_UNCERTAIN && value != SIG_HIZ && start->value != SIG_HIZ) start->value = X;
    }
    if (p->pending_count == PENDING_MAX) p->pending_count--;
    Pending *slot = &p->pending[p->pending_count++];
    slot->t = t;
    slot->value = (unsigned char)value;
    slot->latch = latch;
    slot->event_id = push_event(t, EV_DRIVE, pin);
}

/* Lets an output change to `value` after the delay that the inputs in
   `changed` have to it - the slowest one, if several changed at once. */
static void drive_output(int comp, int pin_index, SignalValue value, unsigned changed, int latch) {
    const IC_Timing *timing = g.comps[comp].timing;
    int pin = pin_id(comp, pin_index);
    SignalValue old = (SignalValue)g.pins[pin].target;
    if (old == value) return;

    SimTime delay = 0;
    for (int pass = 0; pass < 2 && delay == 0; pass++) {
        for (int i = 0; i < TIMING_MAX_ARCS && timing->arcs[i].to != 0; i++) {
            const TimingArc *arc = &timing->arcs[i];
            if (!(arc->to & (1u << pin_index)) || (pass == 0 && !(arc->from & changed))) continue;
            DelayRange range = arc->prop;
            if (value == SIG_HIZ && arc->disable.max > 0) range = arc->disable;
            else if (old == SIG_HIZ && arc->enable.max > 0) range = arc->enable;
            SimTime d = pick_delay(comp, pin_index, range);
            if (d > delay) delay = d;
        }
    }
    schedule_pin(pin, value, g.now + delay, latch, delay);
}

/* ---- IC models ---- */

static Edge track_control(ControlPin *c, SignalValue v) {
    if (g.settling) {
        c->level = (unsigned char)v;
        c->rise = c->fall = LONG_AGO;
        c->undefined_since = v == X ? LONG_AGO : SIM_NEVER;
        return EDGE_NONE;
    }
    if (v == X) {
        if (c->undefined_since == SIM_NEVER) c->undefined_since = g.now;
        return EDGE_NONE;
    }
    int was_undefined = c->undefined_since != SIM_NEVER;
    int for_long = was_undefined && g.now - c->undefined_since >= TRANSIENT;
    c->undefined_since = SIM_NEVER;
    if (v == c->level) return was_undefined && !for_long ? EDGE_GLITCH : EDGE_NONE;
    c->level = (unsigned char)v;
    if (v == SIG_HIGH) c->rise = g.now;
    else c->fall = g.now;
    if (for_long) return EDGE_NONE;
    return v == SIG_HIGH ? EDGE_RISE : EDGE_FALL;
}

/* True if an input has no level yet, but is about to get one or just lost it. */
static int is_unfinished(int comp, int number) {
    return read_pin(comp, number) == X && g.now - pin_net(comp, number)->changed < TRANSIENT;
}

static void eval_gate(int comp, unsigned changed) {
    CompState *c = &g.comps[comp];
    SignalValue in[MAX_PINS_PER_COMPONENT], out[MAX_PINS_PER_COMPONENT];
    int unknown[MAX_PINS_PER_COMPONENT];
    int unknown_count = 0;
    int latch = NONE;
    for (int i = 0; i < c->pin_count; i++) {
        const PinState *p = &g.pins[pin_id(comp, i)];
        in[i] = p->is_output && !p->is_input ? (SignalValue)p->target : read_pin(comp, i + 1);
        if (!p->is_input) continue;
        if (in[i] == X && !is_floating(comp, i + 1) && (c->timing->select_pins & (1u << i))) unknown[unknown_count++] = i;
        if ((changed & (1u << i)) && g.nets[p->net].latch != NONE) latch = g.nets[p->net].latch;
    }
    unsigned char state[IC_SEQ_STATE_BYTES];
    int combo = 0;
    do {
        SignalValue v[MAX_PINS_PER_COMPONENT];
        memcpy(v, in, sizeof(v));
        memcpy(state, c->seq_state, sizeof(state));
        for (int i = 0; i < unknown_count; i++) v[unknown[i]] = (combo >> i) & 1 ? SIG_HIGH : SIG_LOW;
        c->def->eval(v, c->pin_count, state);
        for (int i = 0; i < c->pin_count; i++) out[i] = combo == 0 || out[i] == v[i] ? v[i] : X;
    } while (++combo < (1 << unknown_count));
    memcpy(c->seq_state, state, sizeof(state));
    for (int i = 0; i < c->pin_count; i++) {
        if (g.pins[pin_id(comp, i)].is_output) drive_output(comp, i, out[i] == SIG_CONFLICT ? X : out[i], changed, latch);
    }
}

#define LATCH_LE 11
#define LATCH_OE 1
static const int k_latch_d[8] = { 3, 4, 7, 8, 13, 14, 17, 18 };
static const int k_latch_q[8] = { 2, 5, 6, 9, 12, 15, 16, 19 };

/* Two latches only separate anything if one closes before the other opens. If
   both are open for long that is intended, but not in passing. */
static void check_latch_overlap(int comp) {
    const CompState *c = &g.comps[comp];
    if (c->data_latch == NONE) return;
    const CompState *source = &g.comps[c->data_latch];
    SimTime start = c->control.rise > source->control.rise ? c->control.rise : source->control.rise;
    if (c->data_latch_time < start || g.now - start >= TRANSIENT) return;
    report(1, comp, LATCH_LE, "Latch Overlap",
           "LE of this %s and of the one before it were high at the same time for %.1f ns. New data ran through both "
           "at once. One has to close before the other opens.", c->def->name, time_to_ns(g.now - start));
}

static void close_latch(int comp) {
    CompState *c = &g.comps[comp];
    check_latch_overlap(comp);
    for (int i = 0; i < g.comp_total; i++) {
        if (i != comp && g.comps[i].in_use && g.comps[i].open && g.comps[i].data_latch == comp) check_latch_overlap(i);
    }
    c->open = 0;
    c->data_latch = NONE;

    SimTime width = g.now - c->control.rise;
    if (width < ns_to_time(c->timing->width)) {
        int at_risk = 0;
        for (int i = 0; i < 8; i++) {
            if (c->bits[i] == c->bits_before[i]) continue;
            at_risk = 1;
            if (coin_flip(comp)) c->bits[i] = c->bits_before[i];
        }
        report(at_risk, comp, LATCH_LE, "Short Pulse",
               "LE of this %s was only high for %.1f ns, the datasheet asks for %.0f ns. %s", c->def->name,
               time_to_ns(width), c->timing->width,
               at_risk ? "It may have stored the new data or kept the old." : "The data was the same as before, so nothing was lost this time.");
    }

    for (int i = 0; i < 8; i++) {
        int d = k_latch_d[i];
        SimTime stable = g.now - pin_net(comp, d)->changed;
        int unfinished = is_unfinished(comp, d);
        if (stable >= ns_to_time(c->timing->setup) && !unfinished) continue;
        c->bits[i] = coin_flip(comp) ? SIG_HIGH : SIG_LOW;
        if (unfinished) {
            report(1, comp, d, "Setup Time",
                   "%dD of this %s had no valid level yet, or no longer, when LE went low. The stored bit is random.",
                   i + 1, c->def->name);
        } else {
            report(1, comp, d, "Setup Time",
                   "%dD of this %s still changed %.1f ns before LE went low, the datasheet asks for %.0f ns. The stored "
                   "bit is random.", i + 1, c->def->name, time_to_ns(stable), c->timing->setup);
        }
    }
}

static void eval_latch(int comp, unsigned changed) {
    CompState *c = &g.comps[comp];
    Edge edge = track_control(&c->control, read_pin(comp, LATCH_LE));
    int is_new_pulse = 0;

    if (g.settling) {
        c->open = c->control.level == SIG_HIGH && g.settling == SETTLING;
    } else if (c->control.level == SIG_HIGH && !c->open) {
        c->open = 1;
        is_new_pulse = 1;
        c->data_latch = NONE;
        memcpy(c->bits_before, c->bits, sizeof(c->bits));
    } else if (edge == EDGE_FALL && c->open) {
        close_latch(comp);
    } else if (c->control.level == SIG_LOW) {
        c->open = 0;
    }

    int glitch_hit = 0;
    for (int i = 0; i < 8; i++) {
        int d_pin = k_latch_d[i];
        SignalValue d = read_pin(comp, d_pin);
        if (c->open) {
            c->bits[i] = (unsigned char)d;
        } else if (edge == EDGE_GLITCH && d != c->bits[i]) {
            glitch_hit = 1;
            if (coin_flip(comp)) c->bits[i] = (unsigned char)d;
        } else if (!g.settling && (changed & PIN_BIT(d_pin)) && d != c->bits[i] && g.now > c->control.fall &&
                   g.now - c->control.fall < ns_to_time(c->timing->hold)) {
            c->bits[i] = coin_flip(comp) ? SIG_HIGH : SIG_LOW;
            report(1, comp, d_pin, "Hold Time",
                   "%dD of this %s already changed %.1f ns after LE went low, the datasheet asks for %.0f ns. The stored "
                   "bit is random.", i + 1, c->def->name, time_to_ns(g.now - c->control.fall), c->timing->hold);
        }

        /* new data out of another latch that is still open, too */
        int from = pin_net(comp, d_pin)->latch;
        if (!g.settling && c->open && !is_new_pulse && (changed & PIN_BIT(d_pin)) && from != NONE && g.comps[from].open) {
            if (from == comp) {
                report(1, comp, LATCH_LE, "Latch Feedback",
                       "Data from this %s came back to its own input %dD while LE was still high, so it runs in circles. "
                       "A second latch with an opposite LE has to separate them.", c->def->name, i + 1);
            } else {
                c->data_latch = from;
                c->data_latch_time = g.now;
            }
        }
    }
    if (edge == EDGE_GLITCH && c->control.level == SIG_LOW) {
        report(glitch_hit, comp, LATCH_LE, "Glitch",
               "LE of this %s had no valid level for a moment, e.g. a pulse too short to be one or an EEPROM that was "
               "still reading. %s", c->def->name,
               glitch_hit ? "It may have stored the wrong data." : "The data was the same as before, so nothing was lost this time.");
    }

    SignalValue oe = read_pin(comp, LATCH_OE);
    for (int i = 0; i < 8; i++) {
        SignalValue q = oe == SIG_LOW ? (SignalValue)c->bits[i] : oe == SIG_HIGH || is_floating(comp, LATCH_OE) ? SIG_HIZ : X;
        unsigned relevant = changed & (PIN_BIT(LATCH_LE) | PIN_BIT(LATCH_OE) | PIN_BIT(k_latch_d[i]));
        drive_output(comp, k_latch_q[i] - 1, q, relevant, comp);
    }
}

#define COUNTER_CLK 10
#define COUNTER_CLR 11
static const int k_counter_q[12] = { 9, 7, 6, 5, 3, 2, 4, 13, 12, 14, 15, 1 };

static void report_counter_pulse(int comp, int number, const char *what, SimTime width, float needed) {
    report(1, comp, number, "Short Pulse", "%s of this %s only for %.1f ns, the datasheet asks for %.0f ns. The count may be wrong now.",
           what, g.comps[comp].def->name, time_to_ns(width), needed);
}

static void report_counter_glitch(int comp, int number, const char *name) {
    report(1, comp, number, "Glitch",
           "%s of this %s had no valid level for a moment, e.g. a pulse too short to be one or an EEPROM that was still "
           "reading. The count may be wrong now.", name, g.comps[comp].def->name);
}

static void eval_counter(int comp) {
    CompState *c = &g.comps[comp];
    const IC_Timing *t = c->timing;
    unsigned count = c->count;
    int by_clear = 0;

    SimTime last_rise = c->control.rise, last_fall = c->control.fall, clear_rise = c->clear.rise;
    Edge clear_edge = track_control(&c->clear, read_pin(comp, COUNTER_CLR));
    Edge edge = track_control(&c->control, read_pin(comp, COUNTER_CLK));

    if (clear_edge == EDGE_RISE) c->count_before = count;
    if (clear_edge == EDGE_FALL && g.now - clear_rise < ns_to_time(t->clear_width)) {
        report_counter_pulse(comp, COUNTER_CLR, "CLR high", g.now - clear_rise, t->clear_width);
        if (coin_flip(comp)) count = c->count_before;
    }
    if (clear_edge == EDGE_GLITCH && c->clear.level == SIG_LOW) {
        report_counter_glitch(comp, COUNTER_CLR, "CLR");
        if (coin_flip(comp)) {
            count = 0;
            by_clear = 1;
        }
    }

    if (c->clear.level == SIG_HIGH) {
        count = 0;
        by_clear = 1;
        c->short_low = 0;
    } else if (edge == EDGE_RISE) {
        c->short_low = g.now - last_fall < ns_to_time(t->width);
        if (c->short_low) report_counter_pulse(comp, COUNTER_CLK, "CLK low", g.now - last_fall, t->width);
    } else if (edge == EDGE_FALL) {
        int short_high = g.now - last_rise < ns_to_time(t->width);
        int short_recovery = g.now - c->clear.fall < ns_to_time(t->clear_recovery);
        if (short_high) report_counter_pulse(comp, COUNTER_CLK, "CLK high", g.now - last_rise, t->width);
        if (short_recovery) {
            report(1, comp, COUNTER_CLR, "Recovery Time",
                   "CLR of this %s went low only %.1f ns before the falling edge of CLK, the datasheet asks for %.0f ns. "
                   "The count may be wrong now.", c->def->name, time_to_ns(g.now - c->clear.fall), t->clear_recovery);
        }
        if (!(short_high || short_recovery || c->short_low) || coin_flip(comp)) count = (count + 1) & 0xFFF;
        c->short_low = 0;
    } else if (edge == EDGE_GLITCH) {
        report_counter_glitch(comp, COUNTER_CLK, "CLK");
        if (coin_flip(comp)) count = (count + 1) & 0xFFF;
    }
    c->count = count;

    /* asynchronous: each stage is clocked by the one before it */
    SimTime ripple = 0;
    for (int i = 0; i < 12; i++) {
        int pi = k_counter_q[i] - 1, pin = pin_id(comp, pi);
        SignalValue q = (count >> i) & 1 ? SIG_HIGH : SIG_LOW;
        ripple += pick_delay(comp, pi, t->arcs[i == 0 ? 0 : 1].prop);
        if (g.pins[pin].target == q) continue;
        schedule_pin(pin, q, g.now + (by_clear ? pick_delay(comp, pi, t->arcs[2].prop) : ripple), NONE, 0);
    }
}

#define SYNC_CLR 1
#define SYNC_CLK 2
#define SYNC_ENP 7
#define SYNC_LOAD 9
#define SYNC_ENT 10
#define SYNC_RCO 15
static const int k_sync_d[4] = { 3, 4, 5, 6 };
static const int k_sync_q[4] = { 14, 13, 12, 11 };

/* True if the input was stable for long enough before CLK. */
static int is_settled(int comp, int number, float setup) {
    return read_pin(comp, number) != X && g.now - pin_net(comp, number)->changed >= ns_to_time(setup);
}

/* The level that a clock edge finds at an input. One that changed too late, or
   has no level at all, is left to chance. */
static SignalValue sample_at_clock(int comp, int number, float setup) {
    if (is_settled(comp, number, setup)) return read_pin(comp, number);
    const IC_Def *def = g.comps[comp].def;
    const char *name = def->pins[number - 1].name;
    if (read_pin(comp, number) != X) {
        report(1, comp, number, "Setup Time",
               "%s of this %s still changed %.1f ns before the rising edge of CLK, the datasheet asks for %.0f ns. The "
               "count may be wrong now.", name, def->name, time_to_ns(g.now - pin_net(comp, number)->changed), setup);
    } else if (pin_net(comp, number)->driver_count > 0) { /* else it is unwired, which diagnostics.c shows */
        report(1, comp, number, "Setup Time",
               "%s of this %s had no valid level at the rising edge of CLK. The count may be wrong now.", name, def->name);
    }
    return coin_flip(comp) ? SIG_HIGH : SIG_LOW;
}

/* The count after a clock edge. Only inputs that matter for it are checked. */
static unsigned next_sync_count(int comp) {
    const CompState *c = &g.comps[comp];
    const IC_Timing *t = c->timing;
    if (sample_at_clock(comp, SYNC_CLR, t->clear_setup) == SIG_LOW) return 0;
    if (sample_at_clock(comp, SYNC_LOAD, t->load_setup) == SIG_LOW) {
        unsigned loaded = 0;
        for (int i = 0; i < 4; i++) {
            if (sample_at_clock(comp, k_sync_d[i], t->setup) == SIG_HIGH) loaded |= 1u << i;
        }
        return loaded;
    }
    /* one of them surely low is enough to stop it */
    if (is_settled(comp, SYNC_ENP, t->enable_setup) && read_pin(comp, SYNC_ENP) == SIG_LOW) return c->count;
    if (is_settled(comp, SYNC_ENT, t->enable_setup) && read_pin(comp, SYNC_ENT) == SIG_LOW) return c->count;
    int enp = sample_at_clock(comp, SYNC_ENP, t->enable_setup) == SIG_HIGH;
    int ent = sample_at_clock(comp, SYNC_ENT, t->enable_setup) == SIG_HIGH;
    return enp && ent ? (c->count + 1) & 0xF : c->count;
}

static void eval_sync_counter(int comp, unsigned changed) {
    CompState *c = &g.comps[comp];
    float width = c->timing->width;
    SimTime last_rise = c->control.rise, last_fall = c->control.fall;
    Edge edge = track_control(&c->control, read_pin(comp, SYNC_CLK));

    if (edge == EDGE_RISE) {
        int is_short = g.now - last_fall < ns_to_time(width);
        if (is_short) report_counter_pulse(comp, SYNC_CLK, "CLK low", g.now - last_fall, width);
        unsigned next = next_sync_count(comp);
        c->count_before = c->count;
        if (!is_short || coin_flip(comp)) c->count = next;
    } else if (edge == EDGE_FALL && g.now - last_rise < ns_to_time(width)) {
        report_counter_pulse(comp, SYNC_CLK, "CLK high", g.now - last_rise, width);
        if (coin_flip(comp)) c->count = c->count_before;
    } else if (edge == EDGE_GLITCH) {
        report_counter_glitch(comp, SYNC_CLK, "CLK");
        if (coin_flip(comp)) c->count = next_sync_count(comp);
    }

    for (int i = 0; i < 4; i++) {
        drive_output(comp, k_sync_q[i] - 1, (c->count >> i) & 1 ? SIG_HIGH : SIG_LOW, changed, NONE);
    }
    /* RCO also follows ENT, without any clock edge */
    drive_output(comp, SYNC_RCO - 1, c->count == 0xF ? read_pin(comp, SYNC_ENT) : SIG_LOW, changed, NONE);
}

/* True if anything but this IC itself drives the net - DISCH is usually tied to
   TRIG and THRES through the RC network. */
static int driven_from_outside(int comp, int number) {
    const Net *n = pin_net(comp, number);
    if (n->fixed != SIG_HIZ) return 1;
    for (int i = 0; i < n->driver_count; i++) {
        int d = g.net_drivers[n->driver_first + i];
        if (d >= g.pin_total || d / MAX_PINS_PER_COMPONENT != comp) return 1;
    }
    return 0;
}

#define TIMER_TRIG 2
#define TIMER_OUT 3
#define TIMER_RESET 4
#define TIMER_THRES 6
#define TIMER_DISCH 7

/* Unless something else drives them, THRES ends the high phase after
   TIMER_HALF_PERIOD and TRIG the low phase, as if the RC network were there. */
static void eval_timer(int comp, unsigned changed, int time_is_up) {
    CompState *c = &g.comps[comp];
    unsigned before = c->count;
    int held = 1;
    if (read_pin(comp, TIMER_RESET) == SIG_LOW) c->count = 0;
    else if (driven_from_outside(comp, TIMER_TRIG) && read_pin(comp, TIMER_TRIG) == SIG_LOW) c->count = 1;
    else if (driven_from_outside(comp, TIMER_THRES) && read_pin(comp, TIMER_THRES) == SIG_HIGH) c->count = 0;
    else held = 0;
    if (time_is_up && !held) c->count = !c->count;

    if (!g.settling) {
        int runs = !held && !driven_from_outside(comp, c->count ? TIMER_THRES : TIMER_TRIG);
        if (held || c->count != before) c->phase_start = g.now;
        if (!runs) {
            c->timer_event = 0;
        } else if (c->timer_event == 0 || c->count != before) {
            c->timer_event = push_event(c->phase_start + TIMER_HALF_PERIOD, EV_TIMER, comp);
        }
    }
    drive_output(comp, TIMER_OUT - 1, c->count ? SIG_HIGH : SIG_LOW, changed, NONE);
    drive_output(comp, TIMER_DISCH - 1, c->count ? SIG_HIZ : SIG_LOW, changed, NONE);
}

/* The RAM has all of these at the same pins. */
#define EEPROM_CE 20
#define EEPROM_OE 22
#define EEPROM_WE 27
static const int k_eeprom_io[8] = { 11, 12, 13, 15, 16, 17, 18, 19 };

/* The address, with the bits that have no valid level set in *unknown. An
   unwired one counts as low. */
static int memory_address(int comp, int *unknown) {
    const IC_MemoryDef *memory = g.comps[comp].def->memory;
    int address = 0;
    *unknown = 0;
    for (int i = 0; i < memory->address_bits; i++) {
        SignalValue v = read_pin(comp, memory->address_pins[i]);
        if (v == SIG_HIGH) address |= 1 << i;
        else if (v == X && !is_floating(comp, memory->address_pins[i])) *unknown |= 1 << i;
    }
    return address;
}

/* What a finished read puts on the I/O pins. */
static void eeprom_read(int comp, SignalValue out[8]) {
    const CompState *c = &g.comps[comp];
    int unknown, address = memory_address(comp, &unknown);
    int ones = 0xFF, zeros = 0xFF, bits = 0;
    for (int u = unknown; u != 0; u &= u - 1) bits++;
    if (c->mem == NULL || bits > 6) {
        ones = zeros = 0;
    } else {
        int part = 0; /* every combination of the undefined address bits */
        do {
            ones &= c->mem[address | part];
            zeros &= ~c->mem[address | part];
            part = (part - unknown) & unknown;
        } while (part != 0);
    }
    if (g.now < c->busy_until) {
        /* data polling: I/O7 shows the inverse of the byte being written */
        ones = ~c->written & 0x80;
        zeros = c->written & 0x80;
    }
    for (int i = 0; i < 8; i++) out[i] = (ones >> i) & 1 ? SIG_HIGH : (zeros >> i) & 1 ? SIG_LOW : X;
}

static void eeprom_finish_write(int comp) {
    CompState *c = &g.comps[comp];
    SimTime width = g.now - c->write_start;
    if (width < ns_to_time(c->timing->width)) {
        report(1, comp, EEPROM_WE, "Short Pulse",
               "The write pulse of this %s lasted only %.1f ns, the datasheet asks for %.0f ns. Nothing was written "
               "here, a real chip may write a wrong byte.", c->def->name, time_to_ns(width), c->timing->width);
        return;
    }
    unsigned char byte = 0;
    for (int i = 0; i < 8; i++) {
        SimTime stable = g.now - pin_net(comp, k_eeprom_io[i])->changed;
        if (read_pin(comp, k_eeprom_io[i]) == SIG_HIGH) byte |= (unsigned char)(1 << i);
        if (stable < ns_to_time(c->timing->setup) || is_unfinished(comp, k_eeprom_io[i])) {
            report(1, comp, k_eeprom_io[i], "Setup Time",
                   "The data at this %s still changed %.1f ns before the end of the write pulse, the datasheet asks for "
                   "%.0f ns. The written byte may be wrong.", c->def->name, time_to_ns(stable), c->timing->setup);
        }
    }
    if (c->mem != NULL) c->mem[c->write_address] = byte;
    c->written = byte;
    c->busy_until = g.now + (SimTime)(c->timing->write_cycle_ms * (float)SIM_MS);
    push_event(c->busy_until, EV_BUSY_OVER, comp);
}

/* A write runs while CE and WE are low and OE is not. It takes the address at
   its start and the data at its end. */
static void eeprom_check_write(int comp, SignalValue ce, SignalValue oe, Edge we_edge, SimTime we_fall, int address_moved) {
    CompState *c = &g.comps[comp];
    int writing = ce == SIG_LOW && oe != SIG_LOW && c->control.level == SIG_LOW;
    if (writing && !c->writing) {
        int unknown;
        c->write_start = g.now;
        c->write_address = memory_address(comp, &unknown);
        c->write_ignored = g.now < c->busy_until;
        if (c->write_ignored) {
            report(1, comp, EEPROM_WE, "Write Ignored",
                   "This %s was still busy with the byte before, which can take %.0f ms, and ignored a write.",
                   c->def->name, c->timing->write_cycle_ms);
        } else if (unknown != 0 || g.now - c->address_changed < ns_to_time(c->timing->address_setup)) {
            report(1, comp, EEPROM_WE, "Address Timing",
                   "The address of this %s was not stable yet when a write began, it has to be %.0f ns before. The byte "
                   "may end up in the wrong place.", c->def->name, c->timing->address_setup);
        }
    } else if (writing && address_moved && !c->write_ignored && g.now - c->write_start < ns_to_time(c->timing->address_hold)) {
        report(1, comp, EEPROM_WE, "Address Timing",
               "The address of this %s changed %.1f ns after a write began, it has to stay for %.0f ns. The byte may end "
               "up in the wrong place.", c->def->name, time_to_ns(g.now - c->write_start), c->timing->address_hold);
    } else if (!writing && c->writing && !c->write_ignored) {
        eeprom_finish_write(comp);
    }
    c->writing = writing;

    if (ce != SIG_LOW) return;
    if (we_edge == EDGE_GLITCH && c->control.level == SIG_HIGH && oe != SIG_LOW) {
        report(0, comp, EEPROM_WE, "Glitch",
               "WE of this %s had no valid level for a moment. Nothing was written here, a real chip may write a wrong byte.",
               c->def->name);
    }
    if (we_edge == EDGE_RISE && oe == SIG_LOW && g.now - we_fall >= ns_to_time(c->timing->width)) {
        report(1, comp, EEPROM_WE, "Write Ignored", "WE of this %s was pulsed while OE was low, which prevents writing. OE has to be high.",
               c->def->name);
    }
}

/* Stores what is on the I/O pins at the end of a write. If it is not certain
   that the cells took it, each bit is left to chance. */
static void ram_store(int comp, int address, int is_certain) {
    CompState *c = &g.comps[comp];
    if (c->mem == NULL) return;
    unsigned char byte = c->mem[address];
    for (int i = 0; i < 8; i++) {
        int number = k_eeprom_io[i];
        unsigned char bit = (unsigned char)(1 << i);
        SignalValue v = read_pin(comp, number);
        SimTime stable = g.now - pin_net(comp, number)->changed;
        int is_early = stable < ns_to_time(c->timing->setup);
        if (v == X && driven_from_outside(comp, number)) {
            report(1, comp, number, "Setup Time",
                   "The data at this %s had no valid level at the end of a write. The stored bits are random.", c->def->name);
        } else if (v != X && is_early) {
            report(1, comp, number, "Setup Time",
                   "The data at this %s still changed %.1f ns before the end of a write, the datasheet asks for %.0f ns. "
                   "The stored bits are random.", c->def->name, time_to_ns(stable), c->timing->setup);
        }
        if (v == X || is_early) v = coin_flip(comp) ? SIG_HIGH : SIG_LOW;
        if (!is_certain && coin_flip(comp)) continue;
        byte = v == SIG_HIGH ? (unsigned char)(byte | bit) : (unsigned char)(byte & ~bit);
    }
    c->mem[address] = byte;
}

/* A write runs while CE and WE are both low, whatever OE does. All that time
   the addressed cells are open, so another address takes the data as well.
   Called before address_changed and ce_changed are updated: a change at the
   very end of a write is allowed (tWR = 0). */
static void ram_check_write(int comp, SignalValue ce, SignalValue we, int address_moved) {
    CompState *c = &g.comps[comp];
    const IC_Timing *t = c->timing;
    SignalValue write = ce == SIG_HIGH || we == SIG_HIGH ? SIG_HIGH : ce == SIG_LOW && we == SIG_LOW ? SIG_LOW : X;
    int unknown, address = memory_address(comp, &unknown);
    SimTime start = c->control.fall;
    Edge edge = track_control(&c->control, write);

    if (edge == EDGE_RISE) {
        SimTime width = g.now - start;
        SimTime valid = g.now - (c->address_changed > c->ce_changed ? c->address_changed : c->ce_changed);
        int is_short = width < ns_to_time(t->width), is_late = valid < ns_to_time(t->write_valid);
        if (is_short) {
            report(1, comp, EEPROM_WE, "Short Pulse",
                   "A write to this %s lasted only %.1f ns, the datasheet asks for %.0f ns. The byte may be wrong now.",
                   c->def->name, time_to_ns(width), t->width);
        } else if (is_late) {
            report(1, comp, EEPROM_WE, "Address Timing",
                   "Address and CE of this %s were only stable for the last %.1f ns of a write, the datasheet asks for "
                   "%.0f ns. The byte may be wrong now.", c->def->name, time_to_ns(valid), t->write_valid);
        }
        ram_store(comp, c->write_address, !is_short && !is_late);
    } else if (edge == EDGE_GLITCH && c->control.level == SIG_HIGH) {
        report(1, comp, EEPROM_WE, "Glitch",
               "WE or CE of this %s had no valid level for a moment. That may have been enough to write a wrong byte.",
               c->def->name);
        ram_store(comp, address, 0);
    } else if (edge == EDGE_FALL && unknown != 0) {
        report(1, comp, EEPROM_WE, "Address Timing",
               "The address of this %s had no valid level yet when a write began. Other bytes may be overwritten, too.",
               c->def->name);
    } else if (edge == EDGE_NONE && !g.settling && c->control.level == SIG_LOW && address_moved) {
        report(1, comp, EEPROM_WE, "Address Timing",
               "The address of this %s changed %.1f ns after a write began. It has to stay until the end, or other bytes "
               "are overwritten, too.", c->def->name, time_to_ns(g.now - start));
        if (address != c->write_address) ram_store(comp, c->write_address, 0);
    }
    c->write_address = address;
}

static void eval_memory(int comp, unsigned changed) {
    CompState *c = &g.comps[comp];
    const TimingArc *arcs = c->timing->arcs;
    SignalValue ce = read_pin(comp, EEPROM_CE), oe = read_pin(comp, EEPROM_OE), we = read_pin(comp, EEPROM_WE);
    const IC_MemoryDef *memory = c->def->memory;
    int is_ram = c->timing->model == TIMED_RAM;
    unsigned address_pins = 0;
    for (int i = 0; i < memory->address_bits; i++) address_pins |= PIN_BIT(memory->address_pins[i]);
    int address_moved = (changed & address_pins) != 0;
    int controls_moved = (changed & (PIN_BIT(EEPROM_CE) | PIN_BIT(EEPROM_OE) | PIN_BIT(EEPROM_WE))) != 0;
    SimTime we_fall = c->control.fall;
    Edge we_edge = is_ram ? EDGE_NONE : track_control(&c->control, we);
    if (is_ram) ram_check_write(comp, ce, we, address_moved);

    if (g.settling) {
        int unknown;
        c->writing = ce == SIG_LOW && oe != SIG_LOW && we == SIG_LOW;
        c->write_ignored = 0;
        c->write_start = LONG_AGO;
        c->write_address = memory_address(comp, &unknown);
    } else {
        if (address_moved) c->address_changed = g.now;
        if (changed & PIN_BIT(EEPROM_CE)) c->ce_changed = g.now;
        if (changed & (PIN_BIT(EEPROM_OE) | PIN_BIT(EEPROM_WE))) c->oe_changed = g.now;
        if (!is_ram) eeprom_check_write(comp, ce, oe, we_edge, we_fall, address_moved);
    }

    int off = ce == SIG_HIGH || oe == SIG_HIGH || we == SIG_LOW || is_floating(comp, EEPROM_CE) ||
              is_floating(comp, EEPROM_OE) || is_floating(comp, EEPROM_WE);
    int on = ce == SIG_LOW && oe == SIG_LOW && we == SIG_HIGH;
    SignalValue out[8];
    eeprom_read(comp, out);
    for (int i = 0; i < 8; i++) {
        int pi = k_eeprom_io[i] - 1, pin = pin_id(comp, pi);
        SignalValue v = off ? SIG_HIZ : on ? out[i] : X;
        if (off || g.settling) {
            if (g.pins[pin].target != v) schedule_pin(pin, v, g.now + pick_delay(comp, pi, arcs[2].disable), NONE, 0);
            continue;
        }
        if (!address_moved && !controls_moved) {
            /* only the contents changed: edited in Manage Data, or a write cycle ended */
            if (g.pins[pin].target != v) schedule_pin(pin, v, g.now + pick_delay(comp, pi, arcs[0].prop), NONE, 0);
            continue;
        }
        /* the old data is not guaranteed any longer than tOH, the new
           data not before all three access times are over */
        SimTime valid = c->address_changed + pick_delay(comp, pi, arcs[0].prop);
        SimTime t = c->ce_changed + pick_delay(comp, pi, arcs[1].prop);
        if (t > valid) valid = t;
        t = c->oe_changed + pick_delay(comp, pi, arcs[2].prop);
        if (t > valid) valid = t;
        schedule_pin(pin, X, g.now + (controls_moved ? 1 : ns_to_time(c->timing->output_hold)), NONE, 0);
        schedule_pin(pin, v, valid, NONE, 0);
    }
}

static void eval_component(int comp) {
    CompState *c = &g.comps[comp];
    unsigned changed = c->changed;
    c->changed = 0;
    c->queued = 0;
    switch (c->timing->model) {
        case TIMED_GATE: eval_gate(comp, changed); break;
        case TIMED_LATCH: eval_latch(comp, changed); break;
        case TIMED_COUNTER: eval_counter(comp); break;
        case TIMED_SYNC_COUNTER: eval_sync_counter(comp, changed); break;
        case TIMED_TIMER: eval_timer(comp, changed, 0); break;
        case TIMED_EEPROM:
        case TIMED_RAM: eval_memory(comp, changed); break;
    }
}

/* ---- nets ---- */

static void queue_component(int comp, unsigned changed) {
    CompState *c = &g.comps[comp];
    c->changed |= changed;
    if (c->queued) return;
    c->queued = 1;
    g.dirty_comps[g.dirty_comp_count++] = comp;
}

static void check_bus_overlap(const Net *n) {
    SimTime duration = g.now - n->changed;
    if (g.settling || duration < OVERLAP_MIN || duration > OVERLAP_MAX || n->low_driver == NONE || n->high_driver == NONE) return;
    int a = n->low_driver / MAX_PINS_PER_COMPONENT, b = n->high_driver / MAX_PINS_PER_COMPONENT;
    int a_pin = n->low_driver % MAX_PINS_PER_COMPONENT, b_pin = n->high_driver % MAX_PINS_PER_COMPONENT;
    report(0, a, a_pin + 1, "Bus Overlap",
           "%s (%s) and %s (%s) drove opposite levels onto the same net for %.0f ns before one of them let go. That is a "
           "short circuit for a moment.", g.comps[a].def->name, g.comps[a].def->pins[a_pin].name, g.comps[b].def->name,
           g.comps[b].def->pins[b_pin].name, time_to_ns(duration));
}

static void resolve_net(int index) {
    Net *n = &g.nets[index];
    n->dirty = 0;
    int low = n->fixed == SIG_LOW || n->fixed == SIG_CONFLICT, high = n->fixed == SIG_HIGH || n->fixed == SIG_CONFLICT;
    int undefined = 0, low_driver = NONE, high_driver = NONE, latch = NONE;
    for (int i = 0; i < n->driver_count; i++) {
        int d = g.net_drivers[n->driver_first + i];
        int is_pin = d < g.pin_total;
        unsigned char v = is_pin ? g.pins[d].value : g.inputs[d - g.pin_total].value;
        if (v == SIG_HIZ) continue;
        if (v == SIG_LOW) {
            low = 1;
            if (is_pin) low_driver = d;
        } else if (v == SIG_HIGH) {
            high = 1;
            if (is_pin) high_driver = d;
        } else {
            undefined = 1;
        }
        if (is_pin && g.pins[d].latch != NONE) latch = g.pins[d].latch;
    }
    n->latch = latch;
    unsigned char value = low && high ? SIG_CONFLICT : undefined ? X : high ? SIG_HIGH : low ? SIG_LOW : SIG_HIZ;
    if (value == n->value) return;

    if (n->value == SIG_CONFLICT) check_bus_overlap(n);
    if (value == SIG_CONFLICT) {
        n->low_driver = low_driver;
        n->high_driver = high_driver;
    }
    n->value = value;
    if (!g.settling) n->changed = g.now;
    for (int i = 0; i < n->load_count; i++) {
        int pin = g.net_loads[n->load_first + i];
        queue_component(pin / MAX_PINS_PER_COMPONENT, 1u << (pin % MAX_PINS_PER_COMPONENT));
    }
}

/* Carries every change made at the current time through nets and ICs. Outputs
   react later (schedule_pin), so one round is enough unless settling. */
static void propagate(void) {
    for (int i = 0; i < g.dirty_net_count; i++) resolve_net(g.dirty_nets[i]);
    g.dirty_net_count = 0;
    for (int i = 0; i < g.dirty_comp_count; i++) eval_component(g.dirty_comps[i]);
    g.dirty_comp_count = 0;
}

/* Lets the whole circuit settle at once without any delays. One that never
   does (a ring oscillator) is left wherever it is after a while. */
static void settle(void) {
    for (int phase = SETTLING_LATCHES_HELD; phase <= SETTLING; phase++) {
        g.settling = (Settling)phase;
        for (int i = 0; i < g.net_total; i++) mark_net_dirty(i);
        for (int i = 0; i < g.comp_total; i++) {
            if (g.comps[i].in_use) queue_component(i, 0);
        }
        for (int round = 0; round < 1000 && (g.dirty_net_count > 0 || g.dirty_comp_count > 0); round++) propagate();
    }
    g.settling = NOT_SETTLING;
    for (int i = 0; i < g.comp_total; i++) {
        if (g.comps[i].in_use && g.comps[i].timing->model == TIMED_TIMER) queue_component(i, 0); /* starts its period */
    }
    propagate(); /* whatever is still moving continues with real delays */
}

/* ---- running ---- */

static void handle_event(const Event *e) {
    PinState *p = &g.pins[e->target];
    switch (e->kind) {
        case EV_DRIVE:
            p->value = p->pending[0].value;
            p->latch = p->pending[0].latch;
            p->pending_count--;
            memmove(&p->pending[0], &p->pending[1], p->pending_count * sizeof(p->pending[0]));
            p->changes++;
            mark_net_dirty(p->net);
            break;
        case EV_TIMER:
            eval_timer(e->target, 0, 1);
            break;
        case EV_BUSY_OVER:
            queue_component(e->target, 0);
            break;
    }
}

/* Returns 0 if max_events was reached before the target time. */
static int run_until(SimTime target, int max_events) {
    int processed = 0;
    while (g.heap_count > 0 && g.heap[0].t <= target) {
        if (processed >= max_events) return 0;
        g.now = g.heap[0].t;
        while (g.heap_count > 0 && g.heap[0].t == g.now) {
            Event e = pop_event();
            if (!event_is_live(&e)) continue;
            handle_event(&e);
            processed++;
        }
        propagate();
    }
    g.now = target;
    return 1;
}

static void report_oscillation(void) {
    int fastest = 0;
    for (int i = 0; i < g.pin_total; i++) {
        if (g.pins[i].changes > g.pins[fastest].changes) fastest = i;
    }
    int comp = fastest / MAX_PINS_PER_COMPONENT, pin_index = fastest % MAX_PINS_PER_COMPONENT;
    report(1, comp, pin_index + 1, "Oscillation",
           "%s of this %s keeps changing by itself, every few nanoseconds. Its output leads back to its input without "
           "anything that stops it, e.g. a latch that is closed.", g.comps[comp].def->pins[pin_index].name, g.comps[comp].def->name);
}

/* ---- taking over the circuit ---- */

/* True if some via sitting exactly at (x,y) bridges to a ground or power
   plane, *out_val is the level that plane forces. Vias have no net of their
   own, they only join the wires that end on them, so a wire that reaches the
   plane through nothing but a via has to be asked for it here. A via between
   both planes counts as the first one found. */
static int via_forces_value(const Circuit *circuit, int x, int y, SignalValue *out_val) {
    for (int i = 0; i < circuit->via_high_water; i++) {
        const Via *v = &circuit->vias[i];
        if (!v->in_use || v->x != x || v->y != y) continue;
        LayerRole role_a = circuit_layer_role(circuit, v->layer_slot_a);
        LayerRole role_b = circuit_layer_role(circuit, v->layer_slot_b);
        if (role_a == LAYER_ROLE_GND || role_b == LAYER_ROLE_GND) {
            *out_val = SIG_LOW;
            return 1;
        }
        if (role_a == LAYER_ROLE_POWER || role_b == LAYER_ROLE_POWER) {
            *out_val = SIG_HIGH;
            return 1;
        }
    }
    return 0;
}

static void free_netlist(void) {
    free(g.comps);
    free(g.pins);
    free(g.inputs);
    free(g.wire_nets);
    free(g.nets);
    free(g.net_drivers);
    free(g.net_loads);
    free(g.dirty_nets);
    free(g.dirty_comps);
    free(g.heap);
    memset(&g, 0, sizeof(g));
}

/* seq_state of the ICs modelled here:
     latch    bits 1-8, as SignalValues of 4 bits each, the lower half first
     counter  bytes 0-1 count
     timer    byte 0 output, bytes 1-2 ms since it last changed
     memory   belongs to ic_memory.c */
static void load_state(CompState *c, const Component *src) {
    const unsigned char *s = src->seq_state;
    memcpy(c->seq_state, s, sizeof(c->seq_state));
    c->data_latch = NONE;
    c->busy_until = c->address_changed = c->ce_changed = c->oe_changed = LONG_AGO;
    if (c->timing->model == TIMED_LATCH) {
        for (int i = 0; i < 8; i++) {
            unsigned char v = i % 2 == 0 ? s[i / 2] & 0x0F : s[i / 2] >> 4;
            c->bits[i] = v == SIG_LOW || v == SIG_HIGH ? v : X;
        }
    } else if (c->timing->model == TIMED_COUNTER || c->timing->model == TIMED_SYNC_COUNTER) {
        c->count = (s[0] | ((unsigned)s[1] << 8)) & (c->timing->model == TIMED_COUNTER ? 0xFFF : 0xF);
    } else if (c->timing->model == TIMED_TIMER) {
        SimTime elapsed = (SimTime)(s[1] | (s[2] << 8)) * SIM_MS;
        c->count = s[0] != 0;
        c->phase_start = -(elapsed < TIMER_HALF_PERIOD ? elapsed : TIMER_HALF_PERIOD);
    }
}

static void save_state(const CompState *c, Component *dst) {
    unsigned char *s = dst->seq_state;
    SimTime elapsed = (g.now - c->phase_start) / SIM_MS;
    switch (c->timing->model) {
        case TIMED_GATE:
            memcpy(s, c->seq_state, sizeof(c->seq_state));
            break;
        case TIMED_LATCH:
            for (int i = 0; i < 4; i++) s[i] = (unsigned char)(c->bits[2 * i] | (c->bits[2 * i + 1] << 4));
            break;
        case TIMED_COUNTER:
        case TIMED_SYNC_COUNTER:
            s[0] = (unsigned char)(c->count & 0xFF);
            s[1] = (unsigned char)(c->count >> 8);
            break;
        case TIMED_TIMER:
            if (elapsed > 0xFFFF) elapsed = 0xFFFF;
            s[0] = (unsigned char)c->count;
            s[1] = (unsigned char)(elapsed & 0xFF);
            s[2] = (unsigned char)(elapsed >> 8);
            break;
        case TIMED_EEPROM:
        case TIMED_RAM:
            break;
    }
}

int sim_power_up(Component *c) {
    unsigned char *s = c->seq_state;
    switch (ic_timing_get(c->ic_def->name)->model) {
        case TIMED_LATCH:
            for (int i = 0; i < 4; i++) {
                unsigned char r = power_up_random_byte();
                s[i] = (unsigned char)((r & 1 ? SIG_HIGH : SIG_LOW) | ((r & 2 ? SIG_HIGH : SIG_LOW) << 4));
            }
            return 1;
        case TIMED_COUNTER:
        case TIMED_SYNC_COUNTER:
            s[0] = power_up_random_byte();
            s[1] = power_up_random_byte();
            return 1;
        case TIMED_RAM: return 1;
        default: return 0;
    }
}

static void add_fixed(Net *n, SignalValue v) {
    if (n->fixed == SIG_HIZ) n->fixed = (unsigned char)v;
    else if (n->fixed != v) n->fixed = SIG_CONFLICT;
}

static void *zalloc(int count, size_t size) {
    return calloc((size_t)(count > 0 ? count : 1), size);
}

/* Nets are numbered in the order they are met. root_net maps a union-find root
   to number + 1, 0 = not met yet. */
static int net_for_root(int *root_net, int root) {
    if (root_net[root] == 0) root_net[root] = ++g.net_total;
    return root_net[root] - 1;
}

/* The driver and load lists of all nets, one after the other. */
static void list_net_members(void) {
    int driver_total = 0, load_total = 0;
    for (int pass = 0; pass < 2; pass++) { /* count, then fill in */
        for (int i = 0; pass == 1 && i < g.net_total; i++) {
            Net *n = &g.nets[i];
            n->driver_first = driver_total;
            n->load_first = load_total;
            driver_total += n->driver_count;
            load_total += n->load_count;
            n->driver_count = n->load_count = 0;
        }
        for (int ci = 0; ci < g.comp_total; ci++) {
            const CompState *c = &g.comps[ci];
            for (int pi = 0; c->in_use && pi < c->pin_count; pi++) {
                const PinState *p = &g.pins[pin_id(ci, pi)];
                const IC_PinDef *def = &c->def->pins[pi];
                if (def->direction == PIN_POWER || def->decorative) continue;
                Net *n = &g.nets[p->net];
                if (pass == 0) n->capacitance += p->is_output ? c->timing->cout : c->timing->cin;
                if (p->is_output) {
                    if (pass == 1) g.net_drivers[n->driver_first + n->driver_count] = pin_id(ci, pi);
                    n->driver_count++;
                }
                if (p->is_input) {
                    if (pass == 1) g.net_loads[n->load_first + n->load_count] = pin_id(ci, pi);
                    n->load_count++;
                }
            }
        }
        for (int i = 0; i < g.input_total; i++) {
            Net *n = &g.nets[g.inputs[i].net];
            if (pass == 1) g.net_drivers[n->driver_first + n->driver_count] = g.pin_total + i;
            n->driver_count++;
        }
    }
}

/* Builds the netlist and settles it. Returns 0 if out of memory. */
static int rebuild(Circuit *circuit) {
    free_netlist();
    int input_total = 0;
    for (int i = 0; i < circuit->wire_high_water; i++) {
        if (circuit->wires[i].in_use && circuit->wires[i].kind == WIRE_KIND_INPUT) input_total++;
    }
    int comp_total = circuit->component_high_water;
    int pin_total = comp_total * MAX_PINS_PER_COMPONENT;
    int net_max = pin_total + circuit->wire_high_water;
    int *root_net = zalloc(TOTAL_POINTS, sizeof(*root_net));
    g.comps = zalloc(comp_total, sizeof(*g.comps));
    g.pins = zalloc(pin_total, sizeof(*g.pins));
    g.inputs = zalloc(input_total, sizeof(*g.inputs));
    g.wire_nets = zalloc(circuit->wire_high_water, sizeof(*g.wire_nets));
    g.nets = zalloc(net_max, sizeof(*g.nets));
    g.net_drivers = zalloc(pin_total + input_total, sizeof(*g.net_drivers));
    g.net_loads = zalloc(pin_total, sizeof(*g.net_loads));
    g.dirty_nets = zalloc(net_max, sizeof(*g.dirty_nets));
    g.dirty_comps = zalloc(comp_total, sizeof(*g.dirty_comps));
    if (!root_net || !g.comps || !g.pins || !g.inputs || !g.wire_nets || !g.nets || !g.net_drivers || !g.net_loads ||
        !g.dirty_nets || !g.dirty_comps) {
        free(root_net);
        free_netlist();
        return 0;
    }
    g.comp_total = comp_total;
    g.pin_total = pin_total;
    g.input_total = input_total;
    g.wire_total = circuit->wire_high_water;
    g.topology_version = circuit->topology_version;

    for (int ci = 0; ci < comp_total; ci++) {
        Component *src = &circuit->components[ci];
        CompState *c = &g.comps[ci];
        if (!src->in_use || src->ic_def == NULL) continue;
        c->in_use = 1;
        c->def = src->ic_def;
        c->timing = ic_timing_get(src->ic_def->name);
        c->unit = src->unit;
        c->pin_count = src->pin_count;
        c->mem = ic_memory(src);
        load_state(c, src);
        for (int pi = 0; pi < src->pin_count; pi++) {
            PinState *p = &g.pins[pin_id(ci, pi)];
            p->net = net_for_root(root_net, circuit_pin_net_root(circuit, ci, pi));
            PinDirection direction = src->pins[pi].direction;
            p->is_output = direction == PIN_OUTPUT || direction == PIN_BIDIR;
            p->is_input = direction == PIN_INPUT || direction == PIN_BIDIR;
            SignalValue v = src->pins[pi].value;
            p->value = p->target = v == SIG_CONFLICT || v == SIG_HIZ ? X : (unsigned char)v;
            p->latch = NONE;
        }
    }
    int input = 0;
    for (int wi = 0; wi < circuit->wire_high_water; wi++) {
        const Wire *w = &circuit->wires[wi];
        g.wire_nets[wi] = w->in_use ? net_for_root(root_net, circuit_wire_net_root(circuit, wi)) : NONE;
        if (!w->in_use || w->kind != WIRE_KIND_INPUT) continue;
        g.inputs[input].wire_id = wi;
        g.inputs[input].net = g.wire_nets[wi];
        g.inputs[input].value = w->input_value ? SIG_HIGH : SIG_LOW;
        input++;
    }
    free(root_net);

    for (int i = 0; i < g.net_total; i++) {
        g.nets[i].fixed = g.nets[i].value = SIG_HIZ;
        g.nets[i].latch = NONE;
        g.nets[i].changed = LONG_AGO;
    }
    for (int wi = 0; wi < circuit->wire_high_water; wi++) {
        const Wire *w = &circuit->wires[wi];
        if (!w->in_use) continue;
        Net *n = &g.nets[g.wire_nets[wi]];
        LayerRole role = circuit_layer_role(circuit, w->layer_slot);
        SignalValue v;
        if (role != LAYER_ROLE_NORMAL) add_fixed(n, role == LAYER_ROLE_GND ? SIG_LOW : SIG_HIGH);
        if (via_forces_value(circuit, w->from_x, w->from_y, &v)) add_fixed(n, v);
        if (via_forces_value(circuit, w->to_x, w->to_y, &v)) add_fixed(n, v);
    }
    list_net_members();
    settle();
    return 1;
}

/* Picks up toggled Input wires and edited memory contents. */
static void read_inputs(const Circuit *circuit) {
    for (int i = 0; i < g.input_total; i++) {
        InputState *in = &g.inputs[i];
        unsigned char v = circuit->wires[in->wire_id].input_value ? SIG_HIGH : SIG_LOW;
        if (in->value == v) continue;
        in->value = v;
        mark_net_dirty(in->net);
    }
    for (int i = 0; i < g.comp_total; i++) {
        if (g.comps[i].in_use && g.comps[i].mem != NULL) queue_component(i, 0);
    }
    propagate();
}

static SignalValue published_value(int net) {
    unsigned char v = g.nets[net].value;
    return v == SIG_HIZ ? SIG_UNKNOWN : (SignalValue)v;
}

int sim_pin_drives(int component_id, int pin_index) {
    int pin = pin_id(component_id, pin_index);
    return pin < g.pin_total && g.pins[pin].is_output && g.pins[pin].value != SIG_HIZ;
}

static void publish(Circuit *circuit) {
    for (int ci = 0; ci < g.comp_total; ci++) {
        const CompState *c = &g.comps[ci];
        if (!c->in_use) continue;
        for (int pi = 0; pi < c->pin_count; pi++) {
            circuit->components[ci].pins[pi].value = published_value(g.pins[pin_id(ci, pi)].net);
        }
        save_state(c, &circuit->components[ci]);
    }
    for (int wi = 0; wi < g.wire_total; wi++) {
        if (g.wire_nets[wi] != NONE) circuit->wire_values[wi] = published_value(g.wire_nets[wi]);
    }
}

void sim_step(Circuit *circuit) {
    if (g.topology_version != circuit->topology_version && !rebuild(circuit)) return;
    for (int i = 0; i < g.pin_total; i++) g.pins[i].changes = 0;
    read_inputs(circuit);
    if (run_until(g.now + FRAME_TIME, MAX_EVENTS_PER_FRAME)) g.busy_frames = 0;
    else if (++g.busy_frames == OSCILLATION_FRAMES) report_oscillation();
    publish(circuit);
}
