#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "router.h"
#include "../src/ic_memory.h"
#include "layout.h"
#include "report.h"

#define MIN(a, b) ((a) < (b) ? (a) : (b))
#define MAX(a, b) ((a) > (b) ? (a) : (b))

#define IC_BOTTOM 32     /* y of the lower edge of all ICs */
#define COLUMN_GAP 2     /* between the columns of neighboring ICs, and between two nets in one row */
#define TERMINAL_GAP 6   /* from the terminals on the left to the first column */
#define NONE (-1)

typedef enum {
    ROUTE_ROWS,   /* the usual way: columns on BOTTOM, row on TOP */
    ROUTE_TREE,   /* all on TOP next to and above the ICs */
    ROUTE_BRIDGE, /* a pin on either side of one IC, joined above it on BOTTOM */
    ROUTE_LINK    /* two pins facing each other, joined on TOP between their ICs */
} RouteStyle;

typedef struct {
    int x, y;            /* tip */
    int side;            /* 0 = left, 1 = right */
    int is_lowest, is_highest;
    int column;          /* x of the vertical wire */
} PinPlace;

typedef struct {
    int x0, y0, x1, y1, layer;
} Segment;

#define MAX_SEGMENTS 1024
#define MAX_NET_VIAS 128

typedef struct {
    Segment segments[MAX_SEGMENTS];
    int segment_count;
    GridPoint vias[MAX_NET_VIAS];
    int via_count;
} NetWires;

static struct {
    const Design *d;
    RouteStyle style[DESIGN_MAX_NETS];
    int row[DESIGN_MAX_NETS]; /* y, or of the bar above the ICs for ROUTE_TREE */
    int tree_row[DESIGN_MAX_NETS]; /* y of the control wire that leads to a ROUTE_TREE, NONE if there is none */
    int root_net[TOTAL_POINTS];
    int ic_x[DESIGN_MAX_ICS], ic_y[DESIGN_MAX_ICS];
    PinPlace pins[DESIGN_MAX_ICS][MAX_PINS_PER_COMPONENT];
    int bridge_drop[DESIGN_MAX_ICS]; /* column outside of all others on the right, NONE if unused */
    int left, right;                 /* outermost columns */
    int rail;                        /* y of +5V */
    int demote;                      /* net that has to go back to ROUTE_ROWS */
    NetWires wires;                  /* of the net being drawn */
    int failed;
} g;

static SignalKind net_kind(int net) {
    return g.d->signals[g.d->nets[net].signal].kind;
}

static int net_width(int net) {
    return g.d->signals[g.d->nets[net].signal].width;
}

static PinPlace *place_of(PinRef p) {
    return &g.pins[p.ic][p.pin];
}

/* ---- choosing a style ---- */

/* Side and height of the pins don't depend on where the ICs end up. */
static void place_pins(int ic) {
    const IC_Def *def = g.d->ics[ic].def;
    int per_side = def->pin_count / 2;
    for (int p = 0; p < def->pin_count; p++) {
        PinPlace *pp = &g.pins[ic][p];
        pp->side = p < per_side ? 0 : 1;
        int dy = pp->side == 0 ? p + 1 : def->pin_count - p;
        pp->y = g.ic_y[ic] + dy;
        pp->is_lowest = dy == per_side;
        pp->is_highest = dy == 1;
    }
}

static int is_plane(int net) {
    return net == 0 || net == 1;
}

/* A pin whose signal goes down in a column on BOTTOM. */
static int uses_column(int ic, int pin) {
    int net = g.d->ics[ic].net_of_pin[pin];
    return net != NONE && !is_plane(net) && g.style[net] == ROUTE_ROWS;
}

static int bridge_possible(int net) {
    const DesignNet *n = &g.d->nets[net];
    if (n->pin_count != 2 || n->pins[0].ic != n->pins[1].ic) return 0;
    if (place_of(n->pins[0])->side == place_of(n->pins[1])->side) return 0;
    int ic = n->pins[0].ic;
    for (int p = 0; p < g.d->ics[ic].def->pin_count; p++) { /* nothing on BOTTOM above it that it would cross */
        if (g.d->ics[ic].net_of_pin[p] == net || g.d->ics[ic].net_of_pin[p] < 2) continue;
        for (int i = 0; i < 2; i++) {
            const PinPlace *own = place_of(n->pins[i]), *other = &g.pins[ic][p];
            if (own->side == other->side && other->y < own->y) return 0;
        }
    }
    return 1;
}

static void choose_styles(void) {
    int bridged[DESIGN_MAX_ICS] = { 0 };
    for (int net = 0; net < g.d->net_count; net++) {
        const DesignNet *n = &g.d->nets[net];
        g.style[net] = ROUTE_ROWS;
        /* the wires of a bus should all look the same */
        if (is_plane(net) || net_width(net) > 1 || (net_kind(net) != SIGNAL_CONTROL && net_kind(net) != SIGNAL_INTERNAL)) continue;
        int ics = 0;
        for (int i = 0; i < n->pin_count; i++) {
            int seen = 0;
            for (int j = 0; j < i; j++) seen |= n->pins[j].ic == n->pins[i].ic;
            ics += !seen;
        }
        if (net_kind(net) == SIGNAL_CONTROL && bridge_possible(net) && !bridged[n->pins[0].ic]) {
            g.style[net] = ROUTE_BRIDGE;
            bridged[n->pins[0].ic] = 1;
        } else if (n->pin_count >= 2 * ics) {
            g.style[net] = ROUTE_TREE;
        } else if (net_kind(net) == SIGNAL_INTERNAL && n->pin_count == 2) {
            PinRef a = n->pins[0], b = n->pins[1];
            if (a.ic > b.ic) {
                PinRef t = a;
                a = b;
                b = t;
            }
            if (b.ic == a.ic + 1 && place_of(a)->side == 1 && place_of(b)->side == 0) g.style[net] = ROUTE_LINK;
        }
    }
}

/* ---- columns ---- */

/* Hands out the columns on one side of an IC from the inside to the outside
   and returns how many there are. PinPlace.column is the distance from the pin
   tips until place_ics turns it into x. */
static int assign_columns(int ic, int side) {
    const DesignIC *c = &g.d->ics[ic];
    int next = 1, used = 0;
    int tree_nets[MAX_PINS_PER_COMPONENT], tree_columns[MAX_PINS_PER_COMPONENT], tree_count = 0;
    for (int p = 0; p < c->def->pin_count; p++) {
        int net = c->net_of_pin[p];
        if (g.pins[ic][p].side != side || net == NONE || is_plane(net) || g.style[net] != ROUTE_TREE) continue;
        int i = 0;
        while (i < tree_count && tree_nets[i] != net) i++;
        if (i == tree_count) {
            tree_nets[tree_count] = net;
            tree_columns[tree_count++] = next++;
        }
        g.pins[ic][p].column = tree_columns[i];
    }
    for (int plane = 0; plane < 2; plane++) { /* pins tied to a level, and supply pins in unusual places */
        int column = NONE;
        for (int p = 0; p < c->def->pin_count; p++) {
            PinPlace *pp = &g.pins[ic][p];
            if (pp->side != side || c->net_of_pin[p] != plane) continue;
            if (plane == 0 ? pp->is_lowest : pp->is_highest) {
                pp->column = 0;
                continue;
            }
            if (column == NONE) column = next++;
            pp->column = column;
        }
    }
    used = next - 1;
    int first = next;
    int per_side = c->def->pin_count / 2;
    for (int i = 0; i < per_side; i++) { /* from the lowest pin up, so that the wires don't cross */
        int p = side == 0 ? per_side - 1 - i : per_side + i;
        if (!uses_column(ic, p)) continue;
        PinPlace *pp = &g.pins[ic][p];
        pp->column = pp->is_lowest ? 0 : next++;
        used = MAX(used, pp->column);
    }
    for (int p = 0; p < c->def->pin_count; p++) {
        int net = c->net_of_pin[p];
        if (g.pins[ic][p].side != side || net == NONE || is_plane(net) || g.style[net] != ROUTE_BRIDGE) continue;
        g.pins[ic][p].column = first; /* goes up from there, the column of a lower pin goes down */
        used = MAX(used, first);
        if (side == 1) {
            used = MAX(used, next - 1) + 1;
            g.bridge_drop[ic] = used;
        }
    }
    return used;
}

static void place_ics(void) {
    int tip = 0; /* x of the pin tips on the left */
    g.left = 1000000;
    g.right = -1000000;
    for (int ic = 0; ic < g.d->ic_count; ic++) {
        g.bridge_drop[ic] = NONE;
        int width, height;
        ic_dip_body_size(g.d->ics[ic].def->pin_count, &width, &height);
        int left = assign_columns(ic, 0), right = assign_columns(ic, 1);
        if (ic > 0) tip = g.right + COLUMN_GAP + left;
        g.ic_x[ic] = tip + 1;
        int right_tip = tip + width + 2;
        for (int p = 0; p < g.d->ics[ic].def->pin_count; p++) {
            PinPlace *pp = &g.pins[ic][p];
            pp->x = pp->side == 0 ? tip : right_tip;
            pp->column = pp->side == 0 ? tip - pp->column : right_tip + pp->column;
        }
        if (g.bridge_drop[ic] != NONE) g.bridge_drop[ic] += right_tip;
        g.left = MIN(g.left, tip - left);
        g.right = MAX(g.right, right_tip + right);
    }
}

/* ---- rows ---- */

static void column_span(int net, int *first, int *last) {
    const DesignNet *n = &g.d->nets[net];
    *first = 1000000;
    *last = -1000000;
    for (int i = 0; i < n->pin_count; i++) {
        *first = MIN(*first, place_of(n->pins[i])->column);
        *last = MAX(*last, place_of(n->pins[i])->column);
    }
}

/* Several nets share a row if they don't come close to each other. */
static int assign_interconnect(int first_row) {
    static int order[DESIGN_MAX_NETS], row_end[DESIGN_MAX_NETS];
    int count = 0, rows = 0;
    for (int net = 2; net < g.d->net_count; net++) {
        if (net_kind(net) != SIGNAL_INTERNAL || g.style[net] != ROUTE_ROWS) continue;
        int first, last, i = count++;
        column_span(net, &first, &last);
        for (; i > 0; i--) { /* sorted by the left end, which needs the fewest rows */
            int other_first, other_last;
            column_span(order[i - 1], &other_first, &other_last);
            if (other_first <= first) break;
            order[i] = order[i - 1];
        }
        order[i] = net;
    }
    for (int i = 0; i < count; i++) {
        int first, last, row = 0;
        column_span(order[i], &first, &last);
        while (row < rows && row_end[row] + COLUMN_GAP > first) row++;
        if (row == rows) rows++;
        row_end[row] = last;
        g.row[order[i]] = first_row + row;
    }
    return rows;
}

static int assign_zone(int row, SignalKind kind, SignalKind also) {
    for (int s = 2; s < g.d->signal_count; s++) {
        const Signal *sig = &g.d->signals[s];
        if (sig->kind != kind && sig->kind != also) continue;
        for (int bit = 0; bit < sig->width; bit++) {
            if (g.style[sig->first_net + bit] != ROUTE_TREE) g.row[sig->first_net + bit] = row++;
        }
    }
    return row;
}

/* Where a tree on TOP comes down to its row. */
static int tree_drop(int net) {
    int first, last;
    column_span(net, &first, &last);
    return first;
}

static void assign_rows(void) {
    int row = IC_BOTTOM + 2, start = row;
    /* trees first and from left to right: then no row is in the way of a drop */
    for (;;) {
        int best = NONE;
        for (int net = 2; net < g.d->net_count; net++) {
            if (net_kind(net) != SIGNAL_CONTROL || g.style[net] != ROUTE_TREE) continue;
            if (g.tree_row[net] == NONE && (best == NONE || tree_drop(net) < tree_drop(best))) best = net;
        }
        if (best == NONE) break;
        g.tree_row[best] = row++;
    }
    row = assign_zone(row, SIGNAL_CONTROL, SIGNAL_STATUS);
    if (row > start) row++;
    start = row;
    row += assign_interconnect(row);
    if (row > start) row++;
    static const SignalKind buses[] = { SIGNAL_BUS, SIGNAL_INPUT };
    for (int k = 0; k < 2; k++) {
        for (int s = 2; s < g.d->signal_count; s++) { /* a free row after every bus */
            const Signal *sig = &g.d->signals[s];
            if (sig->kind != buses[k]) continue;
            for (int bit = 0; bit < sig->width; bit++) g.row[sig->first_net + bit] = row++;
            int next = s + 1;
            while (next < g.d->signal_count && g.d->signals[next].kind != buses[k]) next++;
            if (sig->width > 1 || next == g.d->signal_count || g.d->signals[next].width > 1) row++;
        }
    }

    /* the bars of the trees, above the ICs they pass */
    int above_rail = g.rail - 1;
    for (int ic = 0; ic < g.d->ic_count; ic++) {
        if (g.bridge_drop[ic] != NONE) above_rail = g.rail - 2;
    }
    for (int net = 2; net < g.d->net_count; net++) {
        if (g.style[net] != ROUTE_TREE) continue;
        int first, last, top = 1000000;
        column_span(net, &first, &last);
        for (int ic = 0; ic < g.d->ic_count; ic++) {
            if (g.ic_x[ic] < last && g.ic_x[ic] + 4 > first) top = MIN(top, g.ic_y[ic]);
        }
        g.row[net] = top - 2 > g.rail ? top - 2 : above_rail--;
    }
}

/* ---- drawing ---- */

static void add_segment(int x0, int y0, int x1, int y1, int layer) {
    if (x0 == x1 && y0 == y1) return;
    if (g.wires.segment_count >= MAX_SEGMENTS) {
        g.failed = 1;
        return;
    }
    Segment *s = &g.wires.segments[g.wires.segment_count++];
    s->x0 = MIN(x0, x1);
    s->x1 = MAX(x0, x1);
    s->y0 = MIN(y0, y1);
    s->y1 = MAX(y0, y1);
    s->layer = layer;
}

static void add_via(int x, int y) {
    if (g.wires.via_count >= MAX_NET_VIAS) {
        g.failed = 1;
        return;
    }
    g.wires.vias[g.wires.via_count].x = x;
    g.wires.vias[g.wires.via_count++].y = y;
}

static void add_point(GridPoint *points, int *count, int x, int y) {
    for (int i = 0; i < *count; i++) {
        if (points[i].x == x && points[i].y == y) return;
    }
    points[*count].x = x;
    points[(*count)++].y = y;
}

static int compare_points(const void *pa, const void *pb) {
    const GridPoint *a = pa, *b = pb;
    return a->x != b->x ? (a->x > b->x) - (a->x < b->x) : (a->y > b->y) - (a->y < b->y);
}

/* Overlapping segments of a net become one, and every one is divided where
   another one of the same layer ends on it or at a via, since wires are only
   connected at their ends (see circuit_rebuild_nets). */
static void emit_net(Circuit *c) {
    NetWires *w = &g.wires;
    for (int i = 0; i < w->segment_count; i++) {
        for (int j = 0; j < w->segment_count; j++) {
            Segment *a = &w->segments[i], *b = &w->segments[j];
            if (i == j || a->layer != b->layer) continue;
            int same_line = (a->x0 == a->x1 && b->x0 == b->x1 && a->x0 == b->x0 && a->y0 <= b->y1 && b->y0 <= a->y1) ||
                            (a->y0 == a->y1 && b->y0 == b->y1 && a->y0 == b->y0 && a->x0 <= b->x1 && b->x0 <= a->x1);
            if (!same_line) continue;
            a->x0 = MIN(a->x0, b->x0);
            a->x1 = MAX(a->x1, b->x1);
            a->y0 = MIN(a->y0, b->y0);
            a->y1 = MAX(a->y1, b->y1);
            *b = w->segments[--w->segment_count];
            i = -1; /* start over */
            break;
        }
    }
    static GridPoint points[MAX_SEGMENTS * 2 + MAX_NET_VIAS];
    for (int i = 0; i < w->segment_count; i++) {
        const Segment *s = &w->segments[i];
        int count = 0;
        add_point(points, &count, s->x0, s->y0);
        add_point(points, &count, s->x1, s->y1);
#define ADD_IF_ON(px, py) if ((px) >= s->x0 && (px) <= s->x1 && (py) >= s->y0 && (py) <= s->y1) add_point(points, &count, px, py)
        for (int j = 0; j < w->segment_count; j++) {
            const Segment *o = &w->segments[j];
            if (o->layer != s->layer) continue;
            ADD_IF_ON(o->x0, o->y0);
            ADD_IF_ON(o->x1, o->y1);
        }
        for (int j = 0; j < w->via_count; j++) ADD_IF_ON(w->vias[j].x, w->vias[j].y);
#undef ADD_IF_ON
        qsort(points, (size_t)count, sizeof(points[0]), compare_points);
        for (int k = 0; k + 1 < count; k++) {
            if (circuit_add_wire_raw(c, points[k].x, points[k].y, points[k + 1].x, points[k + 1].y, WIRE_KIND_NORMAL, s->layer) < 0) g.failed = 1;
        }
    }
    for (int i = 0; i < w->via_count; i++) {
        if (circuit_add_via_raw(c, w->vias[i].x, w->vias[i].y, LAYER_BOTTOM, LAYER_TOP) < 0) g.failed = 1;
    }
    w->segment_count = w->via_count = 0;
}

static void draw_planes(Circuit *c) {
    for (int plane = 0; plane < 2; plane++) {
        int layer = plane == 0 ? LAYER_GND : LAYER_POWER, rail = plane == 0 ? IC_BOTTOM + 1 : g.rail;
        int first = 1000000, last = -1000000;
        for (int ic = 0; ic < g.d->ic_count; ic++) {
            for (int p = 0; p < g.d->ics[ic].def->pin_count; p++) {
                if (g.d->ics[ic].net_of_pin[p] != plane) continue;
                const PinPlace *pp = &g.pins[ic][p];
                add_segment(pp->x, pp->y, pp->column, pp->y, layer);
                add_segment(pp->column, pp->y, pp->column, rail, layer);
                first = MIN(first, pp->column);
                last = MAX(last, pp->column);
            }
        }
        if (first <= last) add_segment(first, rail, last, rail, layer);
        emit_net(c);
    }
}

/* A terminal is a wire of its own, one cell long. */
static void add_terminal(Circuit *c, int outer_x, int inner_x, int y, WireKind kind) {
    if (circuit_add_wire_raw(c, outer_x, y, inner_x, y, kind, LAYER_TOP) < 0) g.failed = 1;
}

static void draw_net(Circuit *c, int net) {
    const DesignNet *n = &g.d->nets[net];
    SignalKind kind = net_kind(net);
    int first, last, row = g.row[net];
    int left_terminal = g.left - TERMINAL_GAP;
    if (n->is_unused) { /* keeps its place in the bus, but leads nowhere */
        add_terminal(c, g.right + 1, g.right, row, WIRE_KIND_INPUT);
        return;
    }
    column_span(net, &first, &last);
    switch (g.style[net]) {
        case ROUTE_ROWS:
            for (int i = 0; i < n->pin_count; i++) {
                const PinPlace *pp = place_of(n->pins[i]);
                add_segment(pp->x, pp->y, pp->column, pp->y, LAYER_BOTTOM);
                add_segment(pp->column, pp->y, pp->column, row, LAYER_BOTTOM);
                add_via(pp->column, row);
            }
            if (kind == SIGNAL_INPUT) last = g.right;
            else if (kind != SIGNAL_INTERNAL) first = left_terminal;
            add_segment(first, row, last, row, LAYER_TOP);
            break;
        case ROUTE_TREE: {
            /* no bar needed if all pins are on one side of one IC */
            int low = 1000000, high = -1000000;
            for (int i = 0; i < n->pin_count; i++) {
                const PinPlace *pp = place_of(n->pins[i]);
                add_segment(pp->x, pp->y, pp->column, pp->y, LAYER_TOP);
                if (first != last) add_segment(pp->column, pp->y, pp->column, row, LAYER_TOP);
                low = MIN(low, pp->y);
                high = MAX(high, pp->y);
            }
            if (first != last) add_segment(first, row, last, row, LAYER_TOP);
            else add_segment(first, low, first, high, LAYER_TOP);
            if (kind == SIGNAL_CONTROL) {
                row = g.tree_row[net];
                add_segment(first, first != last ? g.row[net] : low, first, row, LAYER_TOP);
                add_segment(left_terminal, row, first, row, LAYER_TOP);
            }
            break;
        }
        case ROUTE_BRIDGE: {
            int top = g.rail - 1, drop = g.bridge_drop[n->pins[0].ic];
            for (int i = 0; i < 2; i++) {
                const PinPlace *pp = place_of(n->pins[i]);
                add_segment(pp->x, pp->y, pp->column, pp->y, LAYER_BOTTOM);
                add_segment(pp->column, pp->y, pp->column, top, LAYER_BOTTOM);
            }
            add_segment(first, top, drop, top, LAYER_BOTTOM);
            add_segment(drop, top, drop, row, LAYER_BOTTOM);
            add_via(drop, row);
            add_segment(left_terminal, row, drop, row, LAYER_TOP);
            break;
        }
        case ROUTE_LINK: {
            const PinPlace *a = place_of(n->pins[0]), *b = place_of(n->pins[1]);
            if (a->x > b->x) {
                const PinPlace *t = a;
                a = b;
                b = t;
            }
            int x = a->x + 1; /* right behind the last column of the IC on the left */
            for (int ic = 0; ic < g.d->ic_count; ic++) {
                for (int p = 0; p < g.d->ics[ic].def->pin_count; p++) {
                    int column = g.pins[ic][p].column;
                    if (g.pins[ic][p].side == 1 && g.pins[ic][p].x == a->x && g.d->ics[ic].net_of_pin[p] != NONE && uses_column(ic, p)) x = MAX(x, column + 1);
                }
            }
            add_segment(a->x, a->y, x, a->y, LAYER_TOP);
            add_segment(x, a->y, x, b->y, LAYER_TOP);
            add_segment(x, b->y, b->x, b->y, LAYER_TOP);
            break;
        }
    }
    emit_net(c);
    if (kind == SIGNAL_INPUT) add_terminal(c, g.right + 1, g.right, row, WIRE_KIND_INPUT);
    else if (kind == SIGNAL_CONTROL) add_terminal(c, left_terminal - 1, left_terminal, row, WIRE_KIND_INPUT);
    else if (kind != SIGNAL_INTERNAL) add_terminal(c, left_terminal - 1, left_terminal, row, WIRE_KIND_OUTPUT);
}

static int text_width(const char *text) { /* in grid cells, a little generous */
    return ((int)strlen(text) * 11 + 19) / 20;
}

static void draw_labels(Circuit *c) {
    int left = g.left - TERMINAL_GAP - 1, right = g.right + 1, top = g.rail, bottom = IC_BOTTOM + 1;
    int left_text = 2, right_text = 2;
    for (int s = 2; s < g.d->signal_count; s++) {
        const Signal *sig = &g.d->signals[s];
        if (sig->kind == SIGNAL_INTERNAL) continue;
        int row = g.style[sig->first_net] == ROUTE_TREE ? g.tree_row[sig->first_net] : g.row[sig->first_net];
        int width = text_width(sig->label);
        if (sig->kind == SIGNAL_INPUT) {
            circuit_add_text_label(c, right + 1, row - 1, sig->label);
            right_text = MAX(right_text, width);
        } else {
            circuit_add_text_label(c, left - 1 - width, row - 1, sig->label);
            left_text = MAX(left_text, width);
        }
    }
    for (int i = 0; i < c->wire_high_water; i++) {
        if (!c->wires[i].in_use) continue;
        top = MIN(top, MIN(c->wires[i].from_y, c->wires[i].to_y));
        bottom = MAX(bottom, MAX(c->wires[i].from_y, c->wires[i].to_y));
    }
    circuit_add_section(c, left - left_text - 2, top - 2, right + right_text + 2, bottom + 2, g.d->title);
}

/* ---- putting it together ---- */

static void blame(void *user, const char *what, int x, int y, int a, int b) {
    (void)user, (void)what, (void)x, (void)y;
    int nets[2] = { g.root_net[a], g.root_net[b] };
    for (int i = 0; i < 2; i++) {
        if (nets[i] >= 2 && g.style[nets[i]] != ROUTE_ROWS) g.demote = MAX(g.demote, nets[i]);
    }
}

static void draw(Circuit *c) {
    circuit_init(c);
    for (int ic = 0; ic < g.d->ic_count; ic++) {
        int id = circuit_add_ic(c, g.ic_x[ic], g.ic_y[ic], g.d->ics[ic].def);
        if (id != ic) {
            g.failed = 1;
            return;
        }
        if (g.d->ics[ic].data != NULL) {
            unsigned char *memory = ic_memory(&c->components[id]);
            if (memory != NULL) memcpy(memory, g.d->ics[ic].data, (size_t)ic_memory_size(&c->components[id]));
        }
    }
    draw_planes(c);
    for (int net = 2; net < g.d->net_count; net++) draw_net(c, net);
    draw_labels(c);
    circuit_rebuild_nets(c);
}

int router_build(const Design *d, Circuit *out) {
    memset(&g, 0, sizeof(g));
    g.d = d;
    g.rail = IC_BOTTOM;
    for (int ic = 0; ic < d->ic_count; ic++) {
        int width, height;
        ic_dip_body_size(d->ics[ic].def->pin_count, &width, &height);
        g.ic_y[ic] = IC_BOTTOM - height;
        g.rail = MIN(g.rail, g.ic_y[ic] - 1);
        place_pins(ic);
    }
    choose_styles();
    for (;;) {
        for (int i = 0; i < DESIGN_MAX_NETS; i++) g.tree_row[i] = NONE;
        place_ics();
        assign_rows();
        draw(out);
        if (g.failed) {
            report(REPORT_ERROR, "the circuit is too large for one schematic (%d wires, %d vias at most)", MAX_WIRES, MAX_VIAS);
            return 0;
        }
        for (int i = 0; i < TOTAL_POINTS; i++) g.root_net[i] = NONE;
        for (int ic = 0; ic < d->ic_count; ic++) {
            for (int p = 0; p < d->ics[ic].def->pin_count; p++) g.root_net[circuit_pin_net_root(out, ic, p)] = d->ics[ic].net_of_pin[p];
        }
        g.demote = NONE;
        int shorts = layout_find_shorts(out, blame, NULL);
        if (shorts == 0) return 1;
        if (g.demote == NONE) {
            report(REPORT_ERROR, "internal error: the usual routing has %d short circuits", shorts);
            return 1; /* layout_check shows where */
        }
        g.style[g.demote] = ROUTE_ROWS;
        char name[64];
        design_net_name(d, g.demote, name, sizeof(name));
        report(REPORT_NOTE, "%s gets a row of its own, the short way would touch other wires", name);
        for (int ic = 0; ic < d->ic_count; ic++) ic_memory_release(&out->components[ic]);
    }
}
