#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "layout.h"
#include "report.h"

#define MIN(a, b) ((a) < (b) ? (a) : (b))
#define MAX(a, b) ((a) > (b) ? (a) : (b))

static int on_wire(const Wire *w, int x, int y) {
    long cross = (long)(x - w->from_x) * (w->to_y - w->from_y) - (long)(y - w->from_y) * (w->to_x - w->from_x);
    return cross == 0 && x >= MIN(w->from_x, w->to_x) && x <= MAX(w->from_x, w->to_x) && y >= MIN(w->from_y, w->to_y) &&
           y <= MAX(w->from_y, w->to_y);
}

int layout_find_shorts(Circuit *c, ShortFound found, void *user) {
    int count = 0;
    /* wire against wire; diagonal ones are reported by layout_check */
    for (int i = 0; i < c->wire_high_water; i++) {
        const Wire *a = &c->wires[i];
        if (!a->in_use) continue;
        int root_a = circuit_wire_net_root(c, i);
        for (int j = i + 1; j < c->wire_high_water; j++) {
            const Wire *b = &c->wires[j];
            if (!b->in_use || a->layer_slot != b->layer_slot) continue;
            int x0 = MAX(MIN(a->from_x, a->to_x), MIN(b->from_x, b->to_x)), x1 = MIN(MAX(a->from_x, a->to_x), MAX(b->from_x, b->to_x));
            int y0 = MAX(MIN(a->from_y, a->to_y), MIN(b->from_y, b->to_y)), y1 = MIN(MAX(a->from_y, a->to_y), MAX(b->from_y, b->to_y));
            if (x0 > x1 || y0 > y1) continue;
            int root_b = circuit_wire_net_root(c, j);
            if (root_a == root_b) continue;
            if (found != NULL) found(user, "wires on the same layer touch", x0, y0, root_a, root_b);
            count++;
        }
    }
    /* pins go through all layers, and so do vias */
    for (int ci = 0; ci < c->component_high_water; ci++) {
        const Component *comp = &c->components[ci];
        for (int pi = 0; comp->in_use && pi < comp->pin_count; pi++) {
            int x, y, root = circuit_pin_net_root(c, ci, pi);
            component_pin_world_pos(comp, pi, &x, &y);
            for (int i = 0; i < c->wire_high_water; i++) {
                if (!c->wires[i].in_use || !on_wire(&c->wires[i], x, y) || circuit_wire_net_root(c, i) == root) continue;
                if (found != NULL) found(user, "a wire runs over a pin", x, y, root, circuit_wire_net_root(c, i));
                count++;
            }
        }
    }
    for (int v = 0; v < c->via_high_water; v++) {
        const Via *via = &c->vias[v];
        if (!via->in_use) continue;
        int root = -1;
        for (int i = 0; i < c->wire_high_water && root < 0; i++) {
            const Wire *w = &c->wires[i];
            if (!w->in_use || (w->layer_slot != via->layer_slot_a && w->layer_slot != via->layer_slot_b)) continue;
            if ((w->from_x == via->x && w->from_y == via->y) || (w->to_x == via->x && w->to_y == via->y)) root = circuit_wire_net_root(c, i);
        }
        for (int i = 0; i < c->wire_high_water && root >= 0; i++) {
            if (!c->wires[i].in_use || !on_wire(&c->wires[i], via->x, via->y) || circuit_wire_net_root(c, i) == root) continue;
            if (found != NULL) found(user, "a wire runs over a via", via->x, via->y, root, circuit_wire_net_root(c, i));
            count++;
        }
    }
    return count;
}

int layout_ic_bottom(const Circuit *c) {
    int bottom = -1000000;
    for (int i = 0; i < c->component_high_water; i++) {
        if (!c->components[i].in_use) continue;
        int w, h;
        component_get_size(&c->components[i], &w, &h);
        bottom = MAX(bottom, c->components[i].grid_y + h);
    }
    return bottom;
}

LayerRole layout_net_role(Circuit *c, int root) {
    for (int i = 0; i < c->wire_high_water; i++) {
        const Wire *w = &c->wires[i];
        if (!w->in_use || circuit_wire_net_root(c, i) != root) continue;
        LayerRole role = circuit_layer_role(c, w->layer_slot);
        if (role != LAYER_ROLE_NORMAL) return role;
        for (int v = 0; v < c->via_high_water; v++) { /* a via alone reaches a plane, too (sim.c) */
            const Via *via = &c->vias[v];
            if (!via->in_use || !((via->x == w->from_x && via->y == w->from_y) || (via->x == w->to_x && via->y == w->to_y))) continue;
            role = circuit_layer_role(c, via->layer_slot_a);
            if (role == LAYER_ROLE_NORMAL) role = circuit_layer_role(c, via->layer_slot_b);
            if (role != LAYER_ROLE_NORMAL) return role;
        }
    }
    return LAYER_ROLE_NORMAL;
}

int layout_net_has_pin(Circuit *c, int root) {
    for (int ci = 0; ci < c->component_high_water; ci++) {
        for (int pi = 0; c->components[ci].in_use && pi < c->components[ci].pin_count; pi++) {
            if (circuit_pin_net_root(c, ci, pi) == root) return 1;
        }
    }
    return 0;
}

void layout_describe_net(Circuit *c, int root, char *out, size_t cap) {
    for (int ci = 0; ci < c->component_high_water; ci++) {
        const Component *comp = &c->components[ci];
        for (int pi = 0; comp->in_use && pi < comp->pin_count; pi++) {
            if (circuit_pin_net_root(c, ci, pi) != root) continue;
            snprintf(out, cap, "net of pin %s of the %s at %d,%d", comp->pins[pi].name, comp->ic_def->name, comp->grid_x, comp->grid_y);
            return;
        }
    }
    snprintf(out, cap, "net without any pin");
}

#define SHORTS_SHOWN 20

typedef struct {
    Circuit *circuit;
    int shown;
} ShortReport;

static void report_short(void *user, const char *what, int x, int y, int a, int b) {
    ShortReport *r = user;
    if (r->shown++ >= SHORTS_SHOWN) return;
    Circuit *c = r->circuit;
    char name_a[128], name_b[128];
    layout_describe_net(c, a, name_a, sizeof(name_a));
    layout_describe_net(c, b, name_b, sizeof(name_b));
    report(REPORT_ERROR, "short circuit at %d,%d: %s (%s / %s)", x, y, what, name_a, name_b);
}

/* What the terminals say about a net. */
typedef enum { ZONE_CONTROL, ZONE_INTERCONNECT, ZONE_MAIN, ZONE_INPUT, ZONE_COUNT } Zone;
static const char *k_zone_names[ZONE_COUNT] = { "control wires", "interconnect bus", "main bus", "input bus" };

static Zone zone_of_net(Circuit *c, int root) {
    for (int i = 0; i < c->wire_high_water; i++) {
        const Wire *w = &c->wires[i];
        if (!w->in_use || w->kind == WIRE_KIND_NORMAL || circuit_wire_net_root(c, i) != root) continue;
        if (w->kind == WIRE_KIND_OUTPUT) return ZONE_MAIN;
        return w->from_x < w->to_x ? ZONE_CONTROL : ZONE_INPUT;
    }
    return ZONE_INTERCONNECT;
}

static int ends_somewhere(const Circuit *c, int wire, int x, int y) {
    const Wire *w = &c->wires[wire];
    for (int i = 0; i < c->wire_high_water; i++) {
        const Wire *o = &c->wires[i];
        if (i != wire && o->in_use && o->layer_slot == w->layer_slot &&
            ((o->from_x == x && o->from_y == y) || (o->to_x == x && o->to_y == y))) return 1;
    }
    int ci, pi;
    return circuit_find_via_at(c, x, y) >= 0 || circuit_find_pin_at(c, x, y, &ci, &pi);
}

static void check_supply(Circuit *c) {
    for (int ci = 0; ci < c->component_high_water; ci++) {
        const Component *comp = &c->components[ci];
        for (int pi = 0; comp->in_use && pi < comp->pin_count; pi++) {
            const Pin *p = &comp->pins[pi];
            int root = circuit_pin_net_root(c, ci, pi);
            if (p->direction == PIN_POWER) {
                int is_ground = strcmp(p->name, "GND") == 0 || strcmp(p->name, "VSS") == 0;
                if (layout_net_role(c, root) != (is_ground ? LAYER_ROLE_GND : LAYER_ROLE_POWER)) {
                    report(REPORT_ERROR, "%s of the %s at %d,%d is not connected to %s", p->name, comp->ic_def->name, comp->grid_x,
                           comp->grid_y, is_ground ? "GND" : "+5V");
                }
                continue;
            }
            if (p->direction != PIN_INPUT || p->decorative || layout_net_role(c, root) != LAYER_ROLE_NORMAL) continue;
            int driven = 0;
            for (int i = 0; i < c->wire_high_water && !driven; i++) { /* an Output terminal may be a bus something else drives */
                driven = c->wires[i].in_use && c->wires[i].kind != WIRE_KIND_NORMAL && circuit_wire_net_root(c, i) == root;
            }
            for (int cj = 0; cj < c->component_high_water && !driven; cj++) {
                const Component *o = &c->components[cj];
                for (int pj = 0; o->in_use && pj < o->pin_count && !driven; pj++) {
                    driven = (o->pins[pj].direction == PIN_OUTPUT || o->pins[pj].direction == PIN_BIDIR) &&
                             circuit_pin_net_root(c, cj, pj) == root;
                }
            }
            if (!driven) {
                report(REPORT_ERROR, "nothing drives input %s of the %s at %d,%d", p->name, comp->ic_def->name, comp->grid_x, comp->grid_y);
            }
        }
    }
}

static void check_directions(Circuit *c, int ic_bottom, int control_end) {
    int exceptions = 0;
    for (int i = 0; i < c->wire_high_water; i++) {
        const Wire *w = &c->wires[i];
        if (!w->in_use) continue;
        int horizontal = w->from_y == w->to_y, vertical = w->from_x == w->to_x;
        if (!horizontal && !vertical) {
            report(REPORT_ERROR, "diagonal wire from %d,%d to %d,%d", w->from_x, w->from_y, w->to_x, w->to_y);
            continue;
        }
        if (circuit_layer_role(c, w->layer_slot) != LAYER_ROLE_NORMAL) continue;
        int ci, pi, lowest = MAX(w->from_y, w->to_y);
        if (w->layer_slot == LAYER_TOP && vertical) {
            if (lowest > control_end) {
                report(REPORT_WARNING, "vertical wire on %s at x %d, y %d..%d is in the way of the buses", c->layers[w->layer_slot].name,
                       w->from_x, MIN(w->from_y, w->to_y), lowest);
            } else exceptions++;
        } else if (w->layer_slot == LAYER_BOTTOM && horizontal) {
            if (lowest > ic_bottom) {
                report(REPORT_WARNING, "horizontal wire on %s at y %d, x %d..%d is in the way of the vertical wires",
                       c->layers[w->layer_slot].name, w->from_y, MIN(w->from_x, w->to_x), MAX(w->from_x, w->to_x));
            } else if (!circuit_find_pin_at(c, w->from_x, w->from_y, &ci, &pi) && !circuit_find_pin_at(c, w->to_x, w->to_y, &ci, &pi)) {
                exceptions++;
            }
        }
    }
    if (exceptions > 0) report(REPORT_NOTE, "%d wire pieces next to the ICs leave the usual layer and block nothing", exceptions);
}

/* The control wires end there if no interconnect bus follows. */
static int first_free_row(const Circuit *c, int row) {
    for (;; row++) {
        int used = 0;
        for (int i = 0; i < c->wire_high_water && !used; i++) {
            const Wire *w = &c->wires[i];
            used = w->in_use && w->layer_slot == LAYER_TOP && w->from_y == row && w->to_y == row;
        }
        if (!used) return row;
    }
}

/* Returns the last row of the control wires. */
static int check_zones(Circuit *c, int ic_bottom) {
    int first[ZONE_COUNT], last[ZONE_COUNT];
    for (int z = 0; z < ZONE_COUNT; z++) {
        first[z] = 1000000;
        last[z] = -1000000;
    }
    int interconnect_start = 1000000, control_limit = 1000000;
    for (int pass = 0; pass < 2; pass++) {
        if (pass == 1) control_limit = interconnect_start < 1000000 ? interconnect_start : first_free_row(c, ic_bottom + 2);
        for (int i = 0; i < c->wire_high_water; i++) {
            const Wire *w = &c->wires[i];
            if (!w->in_use || w->layer_slot != LAYER_TOP || w->from_y != w->to_y || w->from_y <= ic_bottom) continue;
            Zone z = zone_of_net(c, circuit_wire_net_root(c, i));
            if (pass == 0) {
                if (z == ZONE_INTERCONNECT) interconnect_start = MIN(interconnect_start, w->from_y);
                continue;
            }
            /* an Output between the control wires is a status signal */
            if (z == ZONE_MAIN && w->from_y < control_limit) z = ZONE_CONTROL;
            first[z] = MIN(first[z], w->from_y);
            last[z] = MAX(last[z], w->from_y);
        }
    }
    int previous = -1;
    for (int z = 0; z < ZONE_COUNT; z++) {
        if (first[z] > last[z]) continue;
        if (previous >= 0 && first[z] <= last[previous]) {
            report(REPORT_ERROR, "the %s (rows %d..%d) should be below the %s (rows %d..%d)", k_zone_names[z], first[z], last[z],
                   k_zone_names[previous], first[previous], last[previous]);
        }
        previous = z;
    }
    return MAX(last[ZONE_CONTROL], ic_bottom + 1);
}

static void check_planes(Circuit *c, int ic_bottom) {
    int ic_top = 1000000;
    for (int i = 0; i < c->component_high_water; i++) {
        const Component *comp = &c->components[i];
        if (!comp->in_use) continue;
        int w, h;
        component_get_size(comp, &w, &h);
        ic_top = MIN(ic_top, comp->grid_y);
        if (comp->grid_y + h != ic_bottom) {
            report(REPORT_WARNING, "the %s at %d,%d is not aligned with the lower edge of the other ICs", comp->ic_def->name, comp->grid_x, comp->grid_y);
        }
        for (int k = 0; k < c->wire_high_water; k++) {
            const Wire *o = &c->wires[k];
            if (!o->in_use || MAX(o->from_x, o->to_x) <= comp->grid_x || MIN(o->from_x, o->to_x) >= comp->grid_x + w ||
                MAX(o->from_y, o->to_y) <= comp->grid_y || MIN(o->from_y, o->to_y) >= comp->grid_y + h) continue;
            report(REPORT_ERROR, "a wire from %d,%d to %d,%d runs across the %s", o->from_x, o->from_y, o->to_x, o->to_y, comp->ic_def->name);
        }
    }
    for (int i = 0; i < c->wire_high_water; i++) { /* the rails, i.e. everything horizontal that isn't a pin's stub */
        const Wire *w = &c->wires[i];
        int ci, pi;
        if (!w->in_use || w->from_y != w->to_y) continue;
        LayerRole role = circuit_layer_role(c, w->layer_slot);
        if (role == LAYER_ROLE_NORMAL || circuit_find_pin_at(c, w->from_x, w->from_y, &ci, &pi) ||
            circuit_find_pin_at(c, w->to_x, w->to_y, &ci, &pi)) continue;
        if (role == LAYER_ROLE_GND && w->from_y <= ic_bottom) report(REPORT_WARNING, "GND at y %d should run below the ICs", w->from_y);
        if (role == LAYER_ROLE_POWER && w->from_y >= ic_top) report(REPORT_WARNING, "+5V at y %d should run above the ICs", w->from_y);
    }
}

void layout_check(Circuit *c) {
    if (layout_ic_bottom(c) < -999999) {
        report(REPORT_ERROR, "there are no ICs");
        return;
    }
    for (int i = 0; i < 4; i++) {
        LayerRole want = i == LAYER_GND ? LAYER_ROLE_GND : i == LAYER_POWER ? LAYER_ROLE_POWER : LAYER_ROLE_NORMAL;
        if (!c->layers[i].in_use || circuit_layer_role(c, i) != want || c->layer_order_count != 4) {
            report(REPORT_ERROR, "only schematics with the four default layers can be checked");
            return;
        }
    }
    ShortReport shown = { c, 0 };
    int shorts = layout_find_shorts(c, report_short, &shown);
    if (shorts > SHORTS_SHOWN) report(REPORT_ERROR, "%d more short circuits", shorts - SHORTS_SHOWN);

    int ic_bottom = layout_ic_bottom(c);
    check_supply(c);
    check_planes(c, ic_bottom);
    int control_end = check_zones(c, ic_bottom);
    check_directions(c, ic_bottom, control_end);
    for (int i = 0; i < c->wire_high_water; i++) {
        const Wire *w = &c->wires[i];
        if (!w->in_use || circuit_layer_role(c, w->layer_slot) != LAYER_ROLE_NORMAL) continue; /* a plane is everywhere */
        if (w->kind == WIRE_KIND_INPUT && !layout_net_has_pin(c, circuit_wire_net_root(c, i))) {
            report(REPORT_NOTE, "the Input at %d,%d is not used", w->from_x, w->from_y);
            continue;
        }
        if (w->kind == WIRE_KIND_NORMAL && !ends_somewhere(c, i, w->from_x, w->from_y)) report(REPORT_WARNING, "dead end at %d,%d", w->from_x, w->from_y);
        if (!ends_somewhere(c, i, w->to_x, w->to_y)) report(REPORT_WARNING, "dead end at %d,%d", w->to_x, w->to_y);
    }
}

int layout_keep_section(Circuit *c, const char *label) {
    const Section *s = NULL;
    for (int i = 0; i < c->section_high_water; i++) {
        if (c->sections[i].in_use && strcmp(c->sections[i].label, label) == 0) s = &c->sections[i];
    }
    if (s == NULL) return 0;
#define OUTSIDE(px, py) ((px) < s->x0 || (px) > s->x1 || (py) < s->y0 || (py) > s->y1)
    for (int i = 0; i < c->component_high_water; i++) {
        if (OUTSIDE(c->components[i].grid_x, c->components[i].grid_y)) c->components[i].in_use = 0;
    }
    for (int i = 0; i < c->wire_high_water; i++) {
        const Wire *w = &c->wires[i];
        if (OUTSIDE(w->from_x, w->from_y) && OUTSIDE(w->to_x, w->to_y)) c->wires[i].in_use = 0;
    }
    for (int i = 0; i < c->via_high_water; i++) {
        if (OUTSIDE(c->vias[i].x, c->vias[i].y)) c->vias[i].in_use = 0;
    }
    for (int i = 0; i < c->text_label_high_water; i++) {
        if (OUTSIDE(c->text_labels[i].x, c->text_labels[i].y)) c->text_labels[i].in_use = 0;
    }
    for (int i = 0; i < c->section_high_water; i++) {
        if (&c->sections[i] != s) c->sections[i].in_use = 0;
    }
#undef OUTSIDE
    circuit_rebuild_nets(c);
    return 1;
}
