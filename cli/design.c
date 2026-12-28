#include <ctype.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "design.h"
#include "report.h"

static const char *g_path;
static int g_line;

#define FAIL(...) do { \
        char message_[256]; \
        snprintf(message_, sizeof(message_), __VA_ARGS__); \
        report(REPORT_ERROR, "%s:%d: %s", g_path, g_line, message_); \
        return 0; \
    } while (0)

int design_find_signal(const Design *d, const char *name) {
    for (int i = 0; i < d->signal_count; i++) {
        if (strcmp(d->signals[i].name, name) == 0) return i;
    }
    return -1;
}

void design_net_name(const Design *d, int net, char *out, size_t cap) {
    const Signal *s = &d->signals[d->nets[net].signal];
    if (s->width == 1) snprintf(out, cap, "%s", s->name);
    else snprintf(out, cap, "%s[%d]", s->name, d->nets[net].bit);
}

static int add_signal(Design *d, const char *name, const char *label, SignalKind kind, int width) {
    if (strlen(name) >= DESIGN_NAME_LEN || strlen(label) >= DESIGN_NAME_LEN) FAIL("name is too long: %.60s", name);
    for (const char *c = name; *c != '\0'; c++) {
        if (!isalnum((unsigned char)*c) && *c != '_' && kind > SIGNAL_POWER) {
            FAIL("'%s': only letters, digits and _ are allowed in the name of a signal", name);
        }
    }
    if (isdigit((unsigned char)name[0])) FAIL("'%s' starts with a digit", name);
    if (design_find_signal(d, name) >= 0) FAIL("signal %s is declared twice", name);
    if (width < 1 || width > 32) FAIL("%s: the width has to be 1 to 32", name);
    if (d->signal_count >= DESIGN_MAX_SIGNALS || d->net_count + width > DESIGN_MAX_NETS) FAIL("too many signals");
    Signal *s = &d->signals[d->signal_count];
    snprintf(s->name, sizeof(s->name), "%s", name);
    snprintf(s->label, sizeof(s->label), "%s", label);
    s->kind = kind;
    s->width = width;
    s->first_net = d->net_count;
    for (int bit = 0; bit < width; bit++) {
        d->nets[d->net_count].signal = d->signal_count;
        d->nets[d->net_count].bit = bit;
        d->net_count++;
    }
    d->signal_count++;
    return 1;
}

static int find_ic(const Design *d, const char *name) {
    for (int i = 0; i < d->ic_count; i++) {
        if (strcmp(d->ics[i].name, name) == 0) return i;
    }
    return -1;
}

static int join_pin(Design *d, int net, int ic, int pin) {
    DesignIC *c = &d->ics[ic];
    if (c->net_of_pin[pin] == net) FAIL("%s.%s is connected twice", c->name, c->def->pins[pin].name);
    if (c->net_of_pin[pin] >= 0) {
        char other[64];
        design_net_name(d, c->net_of_pin[pin], other, sizeof(other));
        FAIL("%s.%s is already connected to %s", c->name, c->def->pins[pin].name, other);
    }
    DesignNet *n = &d->nets[net];
    if (n->pin_count >= DESIGN_MAX_NET_PINS && net > 1) FAIL("more than %d pins on one net", DESIGN_MAX_NET_PINS);
    c->net_of_pin[pin] = net;
    if (net > 1) { /* the planes are looked up through net_of_pin */
        n->pins[n->pin_count].ic = ic;
        n->pins[n->pin_count].pin = pin;
        n->pin_count++;
    }
    return 1;
}

/* "U1.1A", or "U1.#3" for pin number 3. */
static int parse_pin(const Design *d, const char *text, PinRef *out) {
    char ic_name[DESIGN_NAME_LEN];
    const char *dot = strchr(text, '.');
    if (dot == NULL || (size_t)(dot - text) >= sizeof(ic_name)) FAIL("'%s' is not a pin, expected e.g. U1.1A", text);
    memcpy(ic_name, text, (size_t)(dot - text));
    ic_name[dot - text] = '\0';
    out->ic = find_ic(d, ic_name);
    if (out->ic < 0) FAIL("there is no IC called %s", ic_name);
    const IC_Def *def = d->ics[out->ic].def;
    out->pin = -1;
    for (int i = 0; i < def->pin_count; i++) {
        if (dot[1] == '#' ? def->pins[i].pin_number == atoi(dot + 2) : strcmp(def->pins[i].name, dot + 1) == 0) {
            if (out->pin >= 0) FAIL("%s has several pins called %s, use its number instead (%s.#%d)", def->name, dot + 1, ic_name, i + 1);
            out->pin = i;
        }
    }
    if (out->pin < 0) FAIL("%s (%s) has no pin %s", ic_name, def->name, dot + 1);
    return 1;
}

/* connect NAME pins..., NAME[bit] pins... or NAME[from..to] pins... */
static int parse_connect(Design *d, char *args) {
    char *target = strtok(args, " \t");
    if (target == NULL) FAIL("connect needs a signal and pins");
    int from = -1, to = -1;
    char *bracket = strchr(target, '[');
    if (bracket != NULL) {
        int n = sscanf(bracket, "[%d..%d]", &from, &to);
        if (n < 1) FAIL("cannot read the bits in '%s'", target);
        if (n == 1) to = from;
        *bracket = '\0';
    }
    int si = design_find_signal(d, target);
    if (si < 0) FAIL("signal %s is not declared", target);
    const Signal *s = &d->signals[si];
    if (from < 0) {
        from = 0;
        to = s->width - 1;
    }
    if (from >= s->width || to >= s->width || to < 0) FAIL("%s only has bits 0 to %d", s->name, s->width - 1);
    int step = from <= to ? 1 : -1, bits = abs(to - from) + 1, count = 0;
    for (char *t = strtok(NULL, " \t"); t != NULL; t = strtok(NULL, " \t")) {
        PinRef p;
        if (!parse_pin(d, t, &p)) return 0;
        if (d->ics[p.ic].def->pins[p.pin].direction == PIN_POWER) FAIL("%s: supply pins are connected automatically", t);
        if (bits > 1 && count >= bits) FAIL("%d bits, but more pins than that", bits);
        if (!join_pin(d, s->first_net + from + (bits > 1 ? count * step : 0), p.ic, p.pin)) return 0;
        count++;
    }
    if (count == 0 || (bits > 1 && count != bits)) FAIL("%d bit%s need%s %d pins, found %d", bits, bits > 1 ? "s" : "", bits > 1 ? "" : "s", bits, count);
    return 1;
}

/* unused NAME[bit] */
static int parse_unused(Design *d, const char *args) {
    char name[DESIGN_NAME_LEN];
    int bit;
    if (sscanf(args, "%47[^[ ][%d]", name, &bit) != 2) FAIL("expected: unused NAME[BIT]");
    int signal = design_find_signal(d, name);
    if (signal < 0 || d->signals[signal].kind != SIGNAL_INPUT) FAIL("%s is not an input", name);
    if (bit < 0 || bit >= d->signals[signal].width) FAIL("%s only has bits 0 to %d", name, d->signals[signal].width - 1);
    d->nets[d->signals[signal].first_net + bit].is_unused = 1;
    return 1;
}

static int parse_ic(Design *d, const char *args) {
    char name[DESIGN_NAME_LEN], type[DESIGN_NAME_LEN];
    if (sscanf(args, "%47s %47s", name, type) != 2) FAIL("expected: ic NAME TYPE");
    if (find_ic(d, name) >= 0) FAIL("IC %s is declared twice", name);
    if (strchr(name, '.') != NULL) FAIL("'%s': no dots in the name of an IC", name);
    const IC_Def *def = ic_registry_get(type);
    if (def == NULL) FAIL("unknown IC type %s, see isonic-cli ics", type);
    if (d->ic_count >= DESIGN_MAX_ICS) FAIL("more than %d ICs", DESIGN_MAX_ICS);
    DesignIC *c = &d->ics[d->ic_count];
    snprintf(c->name, sizeof(c->name), "%s", name);
    c->def = def;
    for (int i = 0; i < MAX_PINS_PER_COMPONENT; i++) c->net_of_pin[i] = -1;
    d->ic_count++;
    for (int i = 0; i < def->pin_count; i++) {
        if (def->pins[i].direction != PIN_POWER) continue;
        const char *pin = def->pins[i].name;
        int is_ground = strcmp(pin, "GND") == 0 || strcmp(pin, "VSS") == 0;
        if (!join_pin(d, is_ground ? 0 : 1, d->ic_count - 1, i)) return 0;
    }
    return 1;
}

/* data IC ADDRESS = BYTE BYTE ... */
static int parse_data(Design *d, char *args) {
    char name[DESIGN_NAME_LEN];
    long address;
    char *equals = strchr(args, '=');
    if (equals == NULL || sscanf(args, "%47s %li", name, &address) != 2) FAIL("expected: data IC ADDRESS = BYTE BYTE ...");
    int ic = find_ic(d, name);
    if (ic < 0) FAIL("there is no IC called %s", name);
    DesignIC *c = &d->ics[ic];
    if (c->def->memory == NULL || c->def->memory->is_ram) FAIL("%s is not an EEPROM", name);
    if (c->data == NULL) {
        c->data = malloc((size_t)c->def->memory->size);
        if (c->data == NULL) FAIL("out of memory");
        memset(c->data, 0xFF, (size_t)c->def->memory->size);
    }
    for (char *t = strtok(equals + 1, " \t"); t != NULL; t = strtok(NULL, " \t"), address++) {
        char *end;
        long v = strtol(t, &end, 0);
        if (*end != '\0' || v < 0 || v > 255) FAIL("'%s' is not a byte", t);
        if (address < 0 || address >= c->def->memory->size) FAIL("address %ld is outside of %s", address, name);
        c->data[address] = (unsigned char)v;
    }
    return 1;
}

static int parse_signal(Design *d, const char *args, SignalKind kind) {
    char name[DESIGN_NAME_LEN], label[DESIGN_NAME_LEN];
    int width = 1, used = 0;
    if (sscanf(args, "%47s%n", name, &used) != 1) FAIL("a signal needs a name");
    args += used;
    if (sscanf(args, " %d%n", &width, &used) == 1) args += used;
    else width = 1;
    while (isspace((unsigned char)*args)) args++;
    snprintf(label, sizeof(label), "%s", *args == '"' ? args + 1 : args);
    if (*args == '"') label[strcspn(label, "\"")] = '\0';
    return add_signal(d, name, label[0] != '\0' ? label : name, kind, width);
}

/* What can be told from the description alone. */
static int check_design(const Design *d) {
    int ok = 1;
    for (int n = 2; n < d->net_count; n++) {
        const DesignNet *net = &d->nets[n];
        SignalKind kind = d->signals[net->signal].kind;
        int drivers = kind == SIGNAL_CONTROL || kind == SIGNAL_INPUT || kind == SIGNAL_BUS, readers = 0;
        for (int i = 0; i < net->pin_count; i++) {
            const DesignIC *c = &d->ics[net->pins[i].ic];
            PinDirection direction = c->def->pins[net->pins[i].pin].direction;
            if (direction != PIN_INPUT) drivers++;
            else readers++;
        }
        char name[64];
        design_net_name(d, n, name, sizeof(name));
        if (net->is_unused) {
            if (net->pin_count == 0) continue;
            report(REPORT_ERROR, "%s: %s is declared unused, but connected", g_path, name);
            ok = 0;
        } else if (net->pin_count == 0 || (kind == SIGNAL_INTERNAL && net->pin_count < 2)) {
            report(REPORT_ERROR, "%s: %s has %s", g_path, name, net->pin_count == 0 ? "no connection" : "only one connection");
            ok = 0;
        } else if (drivers == 0) {
            report(REPORT_ERROR, "%s: nothing drives %s", g_path, name);
            ok = 0;
        }
    }
    for (int i = 0; i < d->ic_count; i++) {
        const DesignIC *c = &d->ics[i];
        for (int p = 0; p < c->def->pin_count; p++) {
            const IC_PinDef *pin = &c->def->pins[p];
            if (pin->direction == PIN_INPUT && !pin->decorative && c->net_of_pin[p] < 0) {
                report(REPORT_ERROR, "%s: input %s.%s is not connected, tie unused inputs to GND or +5V", g_path, c->name, pin->name);
                ok = 0;
            }
        }
    }
    if (d->ic_count == 0) {
        report(REPORT_ERROR, "%s: no ICs", g_path);
        ok = 0;
    }
    return ok;
}

static int parse_line(Design *d, char *line) {
    char keyword[32];
    int used = 0;
    if (sscanf(line, "%31s%n", keyword, &used) != 1) return 1;
    char *args = line + used;
    while (isspace((unsigned char)*args)) args++;
    if (d->test_line_count > 0 || strcmp(keyword, "test") == 0) {
        if (d->test_line_count >= DESIGN_MAX_LINES) FAIL("the tests are too long");
        DesignLine *t = &d->test_lines[d->test_line_count++];
        t->number = g_line;
        t->text = malloc(strlen(line) + 1);
        if (t->text == NULL) FAIL("out of memory");
        strcpy(t->text, line);
        return 1;
    }
    if (strcmp(keyword, "title") == 0) {
        snprintf(d->title, sizeof(d->title), "%.47s", args);
        return 1;
    }
    if (strcmp(keyword, "ic") == 0) return parse_ic(d, args);
    if (strcmp(keyword, "control") == 0) return parse_signal(d, args, SIGNAL_CONTROL);
    if (strcmp(keyword, "status") == 0) return parse_signal(d, args, SIGNAL_STATUS);
    if (strcmp(keyword, "wire") == 0) return parse_signal(d, args, SIGNAL_INTERNAL);
    if (strcmp(keyword, "bus") == 0) return parse_signal(d, args, SIGNAL_BUS);
    if (strcmp(keyword, "input") == 0) return parse_signal(d, args, SIGNAL_INPUT);
    if (strcmp(keyword, "connect") == 0) return parse_connect(d, args);
    if (strcmp(keyword, "unused") == 0) return parse_unused(d, args);
    if (strcmp(keyword, "data") == 0) return parse_data(d, args);
    FAIL("unknown keyword '%s'", keyword);
}

int design_load(Design *d, const char *path) {
    memset(d, 0, sizeof(*d));
    g_path = path;
    g_line = 0;
    FILE *f = fopen(path, "r");
    if (f == NULL) {
        report(REPORT_ERROR, "cannot open %s", path);
        return 0;
    }
    add_signal(d, "GND", "GND", SIGNAL_GND, 1);
    add_signal(d, "+5V", "+5V", SIGNAL_POWER, 1);
    snprintf(d->title, sizeof(d->title), "Module");
    int ok = 1;
    char line[2048];
    while (fgets(line, sizeof(line), f) != NULL) {
        g_line++;
        /* '#' starts a comment, but U1.#3 is a pin */
        for (char *c = line; *c != '\0'; c++) {
            if (*c == '#' && (c == line || isspace((unsigned char)c[-1]))) {
                *c = '\0';
                break;
            }
        }
        size_t len = strlen(line);
        while (len > 0 && isspace((unsigned char)line[len - 1])) line[--len] = '\0';
        if (!parse_line(d, line)) ok = 0;
    }
    fclose(f);
    return ok && check_design(d);
}
