#include <ctype.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "testbench.h"
#include "report.h"
#include "../src/diagnostics.h"
#include "../src/sim.h"

#define MAX_VARIABLES 32
#define POWER_UPS 5        /* a circuit that remembers something is tested this often */
#define FAILURES_SHOWN 3   /* per test */

typedef struct {
    char name[DESIGN_NAME_LEN];
    long long value;
} Variable;

static struct {
    const Design *d;
    const Binding *b;
    Circuit *c;
    Variable variables[MAX_VARIABLES];
    int variable_count;
    int driven[DESIGN_MAX_SIGNALS]; /* a bus currently driven by the test */
    int line;
    const char *expr; /* rest of the expression being read */
    int undefined;    /* it used a bit that is neither high nor low */
    int broken;       /* error in the test itself: stop */
    int failures, checks;
    int conflict_seen;
    uint32_t random;
} g;

static void broken(const char *what, const char *detail) {
    if (!g.broken) report(REPORT_ERROR, "line %d: %s%s", g.line, what, detail);
    g.broken = 1;
}

static long long random_bits(void) {
    g.random ^= g.random << 13;
    g.random ^= g.random >> 17;
    g.random ^= g.random << 5;
    return g.random;
}

/* ---- the circuit ---- */

/* Findings vanish with the next change to the wiring, so they are collected before. */
static void collect_findings(void) {
    static char seen[64][96];
    static int seen_count;
    if (g.c == NULL) return;
    for (int i = 0; i < sim_finding_count(); i++) {
        const SimFinding *f = sim_finding(i);
        const char *ic = "?";
        for (int k = 0; k < g.d->ic_count; k++) {
            if (g.b->component[k] == f->component_id) ic = g.d->ics[k].name;
        }
        char key[96];
        snprintf(key, sizeof(key), "%s at %s.%s", f->summary, ic, g.c->components[f->component_id].pins[f->pin_index].name);
        int known = 0;
        for (int k = 0; k < seen_count; k++) known |= strcmp(seen[k], key) == 0;
        if (known || seen_count >= 64) continue;
        snprintf(seen[seen_count++], sizeof(seen[0]), "%s", key);
        report(f->is_error ? REPORT_ERROR : REPORT_WARNING, "line %d: %s: %s", g.line, key, f->detail);
    }
}

static SignalValue net_value(int net) {
    if (g.d->nets[net].is_unused) return g.c->wire_values[g.b->terminal[net]];
    const PinRef p = g.d->nets[net].pins[0];
    return g.c->components[g.b->component[p.ic]].pins[p.pin].value;
}

static void step(void) {
    sim_step(g.c);
    if (g.conflict_seen) return;
    for (int n = 2; n < g.d->net_count; n++) {
        if (net_value(n) != SIG_CONFLICT) continue;
        char name[64];
        design_net_name(g.d, n, name, sizeof(name));
        report(REPORT_ERROR, "line %d: %s is driven high and low at the same time", g.line, name);
        g.conflict_seen = 1;
        return;
    }
}

static int net_is_driven(int net) {
    const DesignNet *n = &g.d->nets[net];
    if (g.b->terminal[net] >= 0 && g.c->wires[g.b->terminal[net]].kind == WIRE_KIND_INPUT) return 1;
    for (int i = 0; i < n->pin_count; i++) {
        if (sim_pin_drives(g.b->component[n->pins[i].ic], n->pins[i].pin)) return 1;
    }
    return 0;
}

/* Isonic has no terminal that can let go of a bus, so its Output terminal
   becomes an Input for as long as the test drives it. */
static void drive_bus(int signal, int on) {
    if (g.driven[signal] == on) return;
    collect_findings();
    const Signal *s = &g.d->signals[signal];
    for (int bit = 0; bit < s->width; bit++) g.c->wires[g.b->terminal[s->first_net + bit]].kind = on ? WIRE_KIND_INPUT : WIRE_KIND_OUTPUT;
    g.driven[signal] = on;
    circuit_rebuild_nets(g.c);
}

static int is_settable(int signal) {
    SignalKind kind = g.d->signals[signal].kind;
    return kind == SIGNAL_CONTROL || kind == SIGNAL_INPUT || kind == SIGNAL_BUS;
}

static void set_signal(int signal, int bit, long long value) {
    const Signal *s = &g.d->signals[signal];
    if (!is_settable(signal)) {
        broken("only control, input and bus signals can be set, not ", s->name);
        return;
    }
    if (s->kind == SIGNAL_BUS) drive_bus(signal, 1);
    for (int i = 0; i < s->width; i++) {
        if (bit >= 0 && i != bit) continue;
        g.c->wires[g.b->terminal[s->first_net + i]].input_value = (int)(value >> (bit >= 0 ? 0 : i) & 1);
    }
}

/* ---- expressions ---- */

static void skip_space(void) {
    while (isspace((unsigned char)*g.expr)) g.expr++;
}

static int accept(const char *op) {
    skip_space();
    size_t len = strlen(op);
    if (strncmp(g.expr, op, len) != 0) return 0;
    g.expr += len;
    return 1;
}

static int read_name(char *name) {
    skip_space();
    int len = 0;
    while (isalnum((unsigned char)*g.expr) || *g.expr == '_') {
        if (len < DESIGN_NAME_LEN - 1) name[len++] = *g.expr;
        g.expr++;
    }
    name[len] = '\0';
    return len > 0;
}

static Variable *find_variable(const char *name) {
    for (int i = 0; i < g.variable_count; i++) {
        if (strcmp(g.variables[i].name, name) == 0) return &g.variables[i];
    }
    return NULL;
}

static void set_variable(const char *name, long long value) {
    Variable *v = find_variable(name);
    if (v == NULL) {
        if (g.variable_count >= MAX_VARIABLES) {
            broken("too many variables", "");
            return;
        }
        v = &g.variables[g.variable_count++];
        snprintf(v->name, sizeof(v->name), "%s", name);
    }
    v->value = value;
}

static long long read_expression(void);

static long long read_primary(void) {
    if (accept("(")) {
        long long v = read_expression();
        if (!accept(")")) broken("missing ) before ", g.expr);
        return v;
    }
    if (accept("~")) return ~read_primary();
    if (accept("-")) return -read_primary();
    if (accept("!")) return !read_primary();
    skip_space();
    if (isdigit((unsigned char)*g.expr)) {
        char *end;
        long long v = g.expr[0] == '0' && (g.expr[1] == 'b' || g.expr[1] == 'B') ? strtoll(g.expr + 2, &end, 2) : strtoll(g.expr, &end, 0);
        g.expr = end;
        return v;
    }
    char name[DESIGN_NAME_LEN];
    if (!read_name(name)) {
        broken("cannot read the expression at ", *g.expr != '\0' ? g.expr : "its end");
        return 0;
    }
    if (strcmp(name, "random") == 0) return random_bits();
    long long value = 0;
    const Variable *v = find_variable(name);
    int signal = design_find_signal(g.d, name);
    if (v != NULL) {
        value = v->value;
    } else if (signal >= 2) {
        const Signal *s = &g.d->signals[signal];
        int first = 0, last = s->width - 1;
        if (accept("[")) {
            first = last = (int)read_expression();
            if (!accept("]") || first < 0 || first >= s->width) {
                broken("wrong bit of ", name);
                return 0;
            }
        }
        for (int bit = first; bit <= last; bit++) {
            SignalValue level = net_value(s->first_net + bit);
            if (level == SIG_HIGH) value |= 1LL << (bit - first);
            else if (level != SIG_LOW) g.undefined = 1;
        }
    } else {
        broken("unknown name ", name);
    }
    return value;
}

/* From binding loosely to tightly. Unlike in C, comparisons come first:
   Y == A & B is Y == (A & B). */
static const char *k_operators[][7] = {
    { "&&", "||", NULL },
    { "==", "!=", "<=", ">=", "<", ">", NULL },
    { "|", NULL },
    { "^", NULL },
    { "&", NULL },
    { "<<", ">>", NULL },
    { "+", "-", NULL },
    { "*", "/", "%", NULL },
};
#define LEVELS ((int)(sizeof(k_operators) / sizeof(k_operators[0])))

static long long apply(const char *op, long long a, long long b) {
    if (strcmp(op, "&&") == 0) return a && b;
    if (strcmp(op, "||") == 0) return a || b;
    if (strcmp(op, "==") == 0) return a == b;
    if (strcmp(op, "!=") == 0) return a != b;
    if (strcmp(op, "<=") == 0) return a <= b;
    if (strcmp(op, ">=") == 0) return a >= b;
    if (strcmp(op, "<<") == 0) return b >= 0 && b < 63 ? (long long)((unsigned long long)a << b) : 0;
    if (strcmp(op, ">>") == 0) return b >= 0 && b < 63 ? a >> b : 0;
    switch (op[0]) {
        case '<': return a < b;
        case '>': return a > b;
        case '|': return a | b;
        case '^': return a ^ b;
        case '&': return a & b;
        case '+': return a + b;
        case '-': return a - b;
        case '*': return a * b;
        default: break;
    }
    if (b == 0) {
        broken("division by zero", "");
        return 0;
    }
    return op[0] == '/' ? a / b : a % b;
}

static const char *accept_operator(int level) {
    skip_space();
    for (int i = 0; k_operators[level][i] != NULL; i++) {
        const char *op = k_operators[level][i];
        size_t len = strlen(op);
        if (strncmp(g.expr, op, len) != 0) continue;
        if (len == 1 && (g.expr[1] == op[0] && strchr("&|<>", op[0]) != NULL)) continue; /* it's && or << */
        g.expr += len;
        return op;
    }
    return NULL;
}

static long long read_level(int level) {
    if (level == LEVELS) return read_primary();
    long long a = read_level(level + 1);
    const char *op;
    while (!g.broken && (op = accept_operator(level)) != NULL) {
        long long b = read_level(level + 1);
        a = apply(op, a, b);
    }
    return a;
}

static long long read_expression(void) {
    long long condition = read_level(0);
    if (!accept("?")) return condition;
    long long yes = read_expression();
    if (!accept(":")) broken("missing : after ?", "");
    long long no = read_expression();
    return condition ? yes : no;
}

static void expect_end(void) {
    skip_space();
    if (*g.expr != '\0') broken("unexpected text: ", g.expr);
}

/* ---- statements ---- */

static void print_state(char *out, size_t cap) {
    size_t len = 0;
    out[0] = '\0';
    for (int s = 2; s < g.d->signal_count && len + 48 < cap; s++) {
        const Signal *sig = &g.d->signals[s];
        if (sig->kind == SIGNAL_INTERNAL) continue;
        long long value = 0;
        int undefined = 0, driven = 0;
        for (int bit = 0; bit < sig->width; bit++) {
            SignalValue level = net_value(sig->first_net + bit);
            if (level == SIG_HIGH) value |= 1LL << bit;
            else if (level != SIG_LOW) undefined = 1;
            driven |= net_is_driven(sig->first_net + bit);
        }
        int n = undefined ? snprintf(out + len, cap - len, " %.24s=%s", sig->name, driven ? "undefined" : "Z")
                          : snprintf(out + len, cap - len, " %.24s=0x%llX", sig->name, (unsigned long long)value);
        if (n > 0) len += (size_t)n;
    }
}

static void fail(const char *text) {
    if (g.failures++ >= FAILURES_SHOWN) return;
    char state[512];
    print_state(state, sizeof(state));
    report(REPORT_ERROR, "line %d: failed: %s |%s", g.line, text, state);
}

/* set A = expr, B = expr: all at the same time */
static void run_set(void) {
    struct { int signal, bit; long long value; } changes[32];
    int count = 0;
    do {
        char name[DESIGN_NAME_LEN];
        if (count >= 32 || !read_name(name)) {
            broken("expected: set NAME = VALUE, ...", "");
            return;
        }
        int signal = design_find_signal(g.d, name), bit = -1;
        if (signal < 2) {
            broken("unknown signal ", name);
            return;
        }
        if (accept("[")) {
            bit = (int)read_expression();
            if (!accept("]") || bit < 0 || bit >= g.d->signals[signal].width) broken("wrong bit of ", name);
        }
        if (!accept("=")) broken("missing = after ", name);
        changes[count].signal = signal;
        changes[count].bit = bit;
        changes[count++].value = read_expression();
    } while (!g.broken && accept(","));
    expect_end();
    for (int i = 0; i < count && !g.broken; i++) set_signal(changes[i].signal, changes[i].bit, changes[i].value);
    if (!g.broken) step();
}

static void run_pulse(void) {
    char name[DESIGN_NAME_LEN];
    int signal = read_name(name) ? design_find_signal(g.d, name) : -1;
    if (signal < 2 || g.d->signals[signal].width != 1 || !is_settable(signal)) {
        broken("pulse needs a control or input signal of one bit", "");
        return;
    }
    expect_end();
    int level = g.c->wires[g.b->terminal[g.d->signals[signal].first_net]].input_value;
    for (int i = 0; i < 2 && !g.broken; i++) {
        level = !level;
        set_signal(signal, -1, level);
        step();
    }
}

static void run_expect(const char *text) {
    char name[DESIGN_NAME_LEN];
    const char *start = g.expr;
    g.checks++;
    if (read_name(name) && design_find_signal(g.d, name) >= 2) { /* expect NAME is Z */
        char word[DESIGN_NAME_LEN];
        if (read_name(word) && strcmp(word, "is") == 0) {
            if (!read_name(word) || strcmp(word, "Z") != 0) broken("expected: is Z", "");
            expect_end();
            const Signal *s = &g.d->signals[design_find_signal(g.d, name)];
            for (int bit = 0; bit < s->width; bit++) {
                if (!net_is_driven(s->first_net + bit)) continue;
                fail(text);
                return;
            }
            return;
        }
    }
    g.expr = start;
    g.undefined = 0;
    long long ok = read_expression();
    expect_end();
    if (!g.broken && (!ok || g.undefined)) fail(text);
}

static int is_keyword(const char *text, const char *keyword) {
    while (isspace((unsigned char)*text)) text++;
    size_t len = strlen(keyword);
    return strncmp(text, keyword, len) == 0 && (text[len] == '\0' || isspace((unsigned char)text[len]));
}

/* Index of the "end" that belongs to the loop at first. */
static int find_end(int first) {
    int depth = 0;
    for (int i = first; i < g.d->test_line_count && !is_keyword(g.d->test_lines[i].text, "test"); i++) {
        if (is_keyword(g.d->test_lines[i].text, "loop")) depth++;
        else if (is_keyword(g.d->test_lines[i].text, "end") && --depth == 0) return i;
    }
    broken("loop without end", "");
    return first;
}

static void run_lines(int first, int last) {
    for (int i = first; i < last && !g.broken; i++) {
        const char *text = g.d->test_lines[i].text;
        while (isspace((unsigned char)*text)) text++;
        g.line = g.d->test_lines[i].number;
        g.expr = text;
        char keyword[DESIGN_NAME_LEN], name[DESIGN_NAME_LEN];
        read_name(keyword);
        if (strcmp(keyword, "set") == 0) {
            run_set();
        } else if (strcmp(keyword, "pulse") == 0) {
            run_pulse();
        } else if (strcmp(keyword, "expect") == 0) {
            run_expect(text);
        } else if (strcmp(keyword, "release") == 0) {
            int signal = read_name(name) ? design_find_signal(g.d, name) : -1;
            expect_end();
            if (signal < 2 || g.d->signals[signal].kind != SIGNAL_BUS) broken("release needs a bus", "");
            else drive_bus(signal, 0);
            if (!g.broken) step();
        } else if (strcmp(keyword, "let") == 0) {
            if (!read_name(name) || design_find_signal(g.d, name) >= 0 || !accept("=")) {
                broken("expected: let NAME = VALUE, with a name that isn't a signal", "");
                break;
            }
            g.undefined = 0;
            long long value = read_expression();
            expect_end();
            if (g.undefined) fail(text);
            set_variable(name, value);
        } else if (strcmp(keyword, "wait") == 0) { /* frames of 1/60 s */
            long long frames = read_expression();
            expect_end();
            for (long long k = 0; k < frames && !g.broken; k++) step();
        } else if (strcmp(keyword, "loop") == 0) { /* loop NAME FROM TO, a signal is set to each value */
            int end = find_end(i);
            if (!read_name(name)) broken("expected: loop NAME FROM TO", "");
            long long from = read_primary(), to = read_primary();
            expect_end();
            int signal = design_find_signal(g.d, name), line = g.line;
            for (long long v = from; v <= to && !g.broken; v++) {
                g.line = line;
                if (signal >= 2) {
                    set_signal(signal, -1, v);
                    if (!g.broken) step();
                } else {
                    set_variable(name, v);
                }
                run_lines(i + 1, end);
            }
            i = end;
        } else {
            broken("unknown statement ", keyword);
        }
    }
}

/* ---- */

static void report_diagnostics(void) {
    static DiagnosticSet set;
    diagnostics_compute(g.c, &set);
    for (int i = 0; i < set.count; i++) {
        const Diagnostic *diag = &set.items[i];
        if (diag->category == DIAG_TIMING || diag->category == DIAG_BUS_CONFLICT || diag->category == DIAG_OVERWRITE) continue; /* see step */
        const char *ic = "?", *pin = "?";
        for (int k = 0; diag->pin_count > 0 && k < g.d->ic_count; k++) {
            if (g.b->component[k] != diag->pins[0].component_id) continue;
            ic = g.d->ics[k].name;
            pin = g.d->ics[k].def->pins[diag->pins[0].pin_index].name;
        }
        report(diag->severity == DIAG_ERROR ? REPORT_ERROR : REPORT_WARNING, "%s at %s.%s: %s", diag->summary, ic, pin, diag->detail);
    }
}

static int has_memory(const Design *d) {
    for (int i = 0; i < d->ic_count; i++) {
        Component probe;
        component_init_ic(&probe, 0, 0, d->ics[i].def);
        if (sim_power_up(&probe)) return 1;
    }
    return 0;
}

void testbench_run(const Design *d, const Binding *b, PowerUp power_up, void *user) {
    memset(&g, 0, sizeof(g));
    g.d = d;
    g.b = b;
    g.random = 0x2545F491;
    int rounds = has_memory(d) ? POWER_UPS : 1, diagnosed = 0;
    if (d->test_line_count == 0) report(REPORT_WARNING, "the design has no tests, so whether it does the right thing is unknown");
    for (int first = 0; first < d->test_line_count && !g.broken;) {
        int last = first + 1;
        while (last < d->test_line_count && !is_keyword(d->test_lines[last].text, "test")) last++;
        g.failures = g.checks = 0;
        for (int round = 0; round < rounds && !g.broken; round++) {
            g.c = power_up(user);
            if (g.c == NULL) {
                report(REPORT_ERROR, "cannot load the schematic again");
                return;
            }
            memset(g.driven, 0, sizeof(g.driven));
            g.variable_count = 0;
            g.line = d->test_lines[first].number;
            step();
            if (!diagnosed) report_diagnostics();
            diagnosed = 1;
            run_lines(first + 1, last);
            collect_findings();
        }
        if (g.broken) return;
        const char *name = strstr(d->test_lines[first].text, "test") + 4;
        while (isspace((unsigned char)*name)) name++;
        if (g.checks == 0) report(REPORT_WARNING, "test %s doesn't check anything", name);
        if (g.failures > FAILURES_SHOWN) report(REPORT_ERROR, "%d more failures in test %s", g.failures - FAILURES_SHOWN, name);
        printf("test %s: %s, %d checks", name, g.failures > 0 ? "FAILED" : "ok", g.checks);
        if (rounds > 1) printf(" in %d power-ups", rounds);
        printf("\n");
        first = last;
    }
}
