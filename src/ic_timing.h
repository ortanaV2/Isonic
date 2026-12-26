#ifndef ISONIC_IC_TIMING_H
#define ISONIC_IC_TIMING_H

/* Datasheet timing of every IC for the simulation (sim.c). What a gate computes
   stays in src/ics/, its numbers live in ic_timing.c, looked up by the same name
   the IC registry uses. */

/* Bit for a pin in the masks below: PIN_BIT(1) is pin 1. */
#define PIN_BIT(n) (1u << ((n) - 1))
#define ANY_PIN 0xFFFFFFFFu

/* Datasheets give a typical value (25 degC) and a maximum (whole temperature
   range), but no minimum. */
typedef struct {
    float typ, max; /* ns; typ 0 = the datasheet has none */
} DelayRange;

/* The delay of one particular part, speed goes from 0 (fast) to 1 (slow). How
   far parts are apart is an assumption: 30 % around typ, but never above max.
   Without a typ it is 67..100 % of max. */
float timing_pick_ns(DelayRange d, float speed);

/* Delay from any of the pins in `from` to any of the pins in `to`. */
typedef struct {
    unsigned from, to;
    DelayRange prop;    /* level change at the output */
    DelayRange enable;  /* high impedance -> driving, 0/0 if not tri-state */
    DelayRange disable; /* driving -> high impedance */
} TimingArc;

#define TIMING_MAX_ARCS 6

/* How sim.c evaluates the part. TIMED_GATE calls IC_Def.eval, the others have
   a model of their own in sim.c. */
typedef enum {
    TIMED_GATE,
    TIMED_LATCH,
    TIMED_COUNTER,      /* asynchronous, counts on the falling edge */
    TIMED_SYNC_COUNTER, /* loadable, everything happens on the rising edge */
    TIMED_TIMER,
    TIMED_EEPROM,
    TIMED_RAM
} TimedModel;

typedef struct {
    const char *ic_name;
    TimedModel model;
    TimingArc arcs[TIMING_MAX_ARCS]; /* ends at the first one with to == 0 */

    /* TIMED_GATE: inputs that select or enable something. While one of them is
       undefined, every possible level is tried and only outputs that come out
       the same each time stay defined. */
    unsigned select_pins;

    /* Requirements, ns. 0 = none. */
    float setup, hold;                 /* latch: D around the falling LE edge; EEPROM, RAM: data before the end of a write; sync. counter: A..D before CLK */
    float width;                       /* shortest pulse: LE, CLK (high and low), WE */
    float clear_width;                 /* counter: CLR */
    float clear_recovery;              /* counter: CLR low before the next CLK edge */
    float address_setup, address_hold; /* EEPROM: around the start of a write */
    float write_cycle_ms;              /* EEPROM: busy after a write */
    float write_valid;                 /* RAM: address and CE before the end of a write */
    float output_hold;                 /* RAM: old data stays this long after an address change */
    float clear_setup, load_setup, enable_setup; /* sync. counter: CLR, LOAD, ENP/ENT before CLK */

    float cin, cout; /* pF per input / per tri-state output */
} IC_Timing;

/* Never NULL: an IC without an entry gets generic HC values. */
const IC_Timing *ic_timing_get(const char *ic_name);

#endif
