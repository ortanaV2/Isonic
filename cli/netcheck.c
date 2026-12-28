#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "netcheck.h"
#include "layout.h"
#include "report.h"

static const Circuit *g_sort_circuit;

static int compare_position(const void *pa, const void *pb) {
    const Component *a = &g_sort_circuit->components[*(const int *)pa], *b = &g_sort_circuit->components[*(const int *)pb];
    if (a->grid_x != b->grid_x) return a->grid_x < b->grid_x ? -1 : 1;
    return (a->grid_y > b->grid_y) - (a->grid_y < b->grid_y);
}

static int list_components(const Circuit *c, int *ids) {
    int count = 0;
    for (int i = 0; i < c->component_high_water; i++) {
        if (c->components[i].in_use) ids[count++] = i;
    }
    g_sort_circuit = c;
    qsort(ids, (size_t)count, sizeof(*ids), compare_position);
    return count;
}

static int find_terminal(Circuit *c, int root, WireKind kind) {
    for (int i = 0; i < c->wire_high_water; i++) {
        if (c->wires[i].in_use && c->wires[i].kind == kind && circuit_wire_net_root(c, i) == root) return i;
    }
    return -1;
}

/* The next Input terminal below *y without any pin on its net, -1 if there is none. */
static int find_unused_input(Circuit *c, int *y) {
    int found = -1;
    for (int i = 0; i < c->wire_high_water; i++) {
        const Wire *w = &c->wires[i];
        if (!w->in_use || w->kind != WIRE_KIND_INPUT || w->from_y <= *y || (found >= 0 && w->from_y >= c->wires[found].from_y)) continue;
        if (!layout_net_has_pin(c, circuit_wire_net_root(c, i))) found = i;
    }
    if (found >= 0) *y = c->wires[found].from_y;
    return found;
}

int netcheck(const Design *d, Circuit *c, Binding *b) {
    static int ids[MAX_COMPONENTS], net_of_root[TOTAL_POINTS];
    int errors = report_count(REPORT_ERROR), unused_y = -1000000;
    int count = list_components(c, ids);
    if (count != d->ic_count) {
        report(REPORT_ERROR, "the schematic has %d ICs, the design %d", count, d->ic_count);
        return 0;
    }
    for (int i = 0; i < count; i++) {
        b->component[i] = ids[i];
        const IC_Def *def = c->components[ids[i]].ic_def;
        if (def != d->ics[i].def) {
            report(REPORT_ERROR, "IC %d from the left is a %s, but %s is a %s", i + 1, def->name, d->ics[i].name, d->ics[i].def->name);
            return 0;
        }
    }
    for (int i = 0; i < TOTAL_POINTS; i++) net_of_root[i] = -1;
    for (int n = 2; n < d->net_count; n++) {
        const DesignNet *net = &d->nets[n];
        char name[64], other[64];
        design_net_name(d, n, name, sizeof(name));
        if (net->is_unused) { /* has no pin to find it by, only its order in the bus */
            b->terminal[n] = find_unused_input(c, &unused_y);
            if (b->terminal[n] < 0) report(REPORT_ERROR, "%s has no Input terminal", name);
            else b->root[n] = circuit_wire_net_root(c, b->terminal[n]);
            continue;
        }
        b->root[n] = circuit_pin_net_root(c, b->component[net->pins[0].ic], net->pins[0].pin);
        for (int i = 1; i < net->pin_count; i++) {
            if (circuit_pin_net_root(c, b->component[net->pins[i].ic], net->pins[i].pin) == b->root[n]) continue;
            const DesignIC *p = &d->ics[net->pins[0].ic], *q = &d->ics[net->pins[i].ic];
            report(REPORT_ERROR, "%s: %s.%s and %s.%s are not connected", name, p->name, p->def->pins[net->pins[0].pin].name, q->name,
                   q->def->pins[net->pins[i].pin].name);
        }
        if (net_of_root[b->root[n]] >= 0) {
            design_net_name(d, net_of_root[b->root[n]], other, sizeof(other));
            report(REPORT_ERROR, "%s and %s are connected", other, name);
        }
        net_of_root[b->root[n]] = n;
        if (layout_net_role(c, b->root[n]) != LAYER_ROLE_NORMAL) report(REPORT_ERROR, "%s is connected to GND or +5V", name);

        SignalKind kind = d->signals[net->signal].kind;
        int has_input = find_terminal(c, b->root[n], WIRE_KIND_INPUT), has_output = find_terminal(c, b->root[n], WIRE_KIND_OUTPUT);
        int is_input = kind == SIGNAL_CONTROL || kind == SIGNAL_INPUT;
        b->terminal[n] = is_input ? has_input : has_output;
        if (kind != SIGNAL_INTERNAL && b->terminal[n] < 0) report(REPORT_ERROR, "%s has no %s terminal", name, is_input ? "Input" : "Output");
        if (is_input ? has_output >= 0 : has_input >= 0 || (kind == SIGNAL_INTERNAL && has_output >= 0)) {
            report(REPORT_ERROR, "%s has a terminal of the wrong kind", name);
        }
    }
    for (int i = 0; i < count; i++) {
        const DesignIC *ic = &d->ics[i];
        for (int p = 0; p < ic->def->pin_count; p++) {
            int net = ic->net_of_pin[p], root = circuit_pin_net_root(c, ids[i], p);
            if (net >= 2) continue;
            LayerRole role = layout_net_role(c, root);
            if (net >= 0) {
                if (role != (net == 0 ? LAYER_ROLE_GND : LAYER_ROLE_POWER)) {
                    report(REPORT_ERROR, "%s.%s is not connected to %s", ic->name, ic->def->pins[p].name, net == 0 ? "GND" : "+5V");
                }
                continue;
            }
            int is_wired = role != LAYER_ROLE_NORMAL || net_of_root[root] >= 0;
            for (int j = 0; j < count && !is_wired; j++) {
                for (int q = 0; q < d->ics[j].def->pin_count; q++) {
                    if ((i != j || p != q) && circuit_pin_net_root(c, ids[j], q) == root) is_wired = 1;
                }
            }
            if (is_wired) report(REPORT_ERROR, "%s.%s is connected to something, but not in the design", ic->name, ic->def->pins[p].name);
        }
    }
    return report_count(REPORT_ERROR) == errors;
}

void netcheck_print(Circuit *c) {
    static int ids[MAX_COMPONENTS], seen[TOTAL_POINTS];
    memset(seen, 0, sizeof(seen));
    int count = list_components(c, ids);
    for (int i = 0; i < count; i++) printf("ic U%d %s\n", i + 1, c->components[ids[i]].ic_def->name);
    for (int i = 0; i < count; i++) {
        const Component *comp = &c->components[ids[i]];
        for (int p = 0; p < comp->pin_count; p++) {
            int root = circuit_pin_net_root(c, ids[i], p);
            if (seen[root]) continue;
            seen[root] = 1;
            LayerRole role = layout_net_role(c, root);
            int input = find_terminal(c, root, WIRE_KIND_INPUT), output = find_terminal(c, root, WIRE_KIND_OUTPUT);
            if (role != LAYER_ROLE_NORMAL) printf("%s", role == LAYER_ROLE_GND ? "GND" : "+5V");
            else if (input >= 0) printf("input at %d,%d", c->wires[input].from_x, c->wires[input].from_y);
            else if (output >= 0) printf("output at %d,%d", c->wires[output].from_x, c->wires[output].from_y);
            else printf("net");
            printf(":");
            for (int j = i; j < count; j++) {
                for (int q = 0; q < c->components[ids[j]].pin_count; q++) {
                    if (circuit_pin_net_root(c, ids[j], q) == root) printf(" U%d.%s", j + 1, c->components[ids[j]].pins[q].name);
                }
            }
            printf("\n");
        }
    }
}
