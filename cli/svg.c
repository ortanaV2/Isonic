#include <stdio.h>
#include "svg.h"

#define CELL 12
#define MIN(a, b) ((a) < (b) ? (a) : (b))
#define MAX(a, b) ((a) > (b) ? (a) : (b))

static void write_text(FILE *f, double x, double y, const char *extra, const char *color, const char *text) {
    fprintf(f, "<text x=\"%.1f\" y=\"%.1f\" fill=\"%s\" %s>", x * CELL, y * CELL, color, extra);
    for (; *text != '\0'; text++) {
        if (*text == '<') fputs("&lt;", f);
        else if (*text == '&') fputs("&amp;", f);
        else fputc(*text, f);
    }
    fputs("</text>\n", f);
}

int svg_write(const Circuit *c, const char *path) {
    int x0 = 1000000, y0 = 1000000, x1 = -1000000, y1 = -1000000;
#define INCLUDE(px, py) (x0 = MIN(x0, px), x1 = MAX(x1, px), y0 = MIN(y0, py), y1 = MAX(y1, py))
    for (int i = 0; i < c->wire_high_water; i++) {
        if (!c->wires[i].in_use) continue;
        INCLUDE(c->wires[i].from_x, c->wires[i].from_y);
        INCLUDE(c->wires[i].to_x, c->wires[i].to_y);
    }
    for (int i = 0; i < c->component_high_water; i++) {
        if (c->components[i].in_use) INCLUDE(c->components[i].grid_x, c->components[i].grid_y);
    }
    for (int i = 0; i < c->text_label_high_water; i++) {
        if (c->text_labels[i].in_use) INCLUDE(c->text_labels[i].x, c->text_labels[i].y);
    }
    for (int i = 0; i < c->section_high_water; i++) {
        if (!c->sections[i].in_use) continue;
        INCLUDE(c->sections[i].x0, c->sections[i].y0);
        INCLUDE(c->sections[i].x1, c->sections[i].y1);
    }
#undef INCLUDE
    if (x0 > x1) x0 = x1 = y0 = y1 = 0;
    x0 -= 2, y0 -= 3, x1 += 2, y1 += 2;
    FILE *f = fopen(path, "w");
    if (f == NULL) return 0;
    fprintf(f, "<svg xmlns=\"http://www.w3.org/2000/svg\" viewBox=\"%d %d %d %d\" width=\"%d\" height=\"%d\" font-family=\"monospace\" font-size=\"10\">\n",
            x0 * CELL, y0 * CELL, (x1 - x0) * CELL, (y1 - y0) * CELL, (x1 - x0) * CELL, (y1 - y0) * CELL);
    fprintf(f, "<rect x=\"%d\" y=\"%d\" width=\"100%%\" height=\"100%%\" fill=\"#18181c\"/>\n", x0 * CELL, y0 * CELL);
    for (int i = 0; i < c->section_high_water; i++) {
        const Section *s = &c->sections[i];
        if (!s->in_use) continue;
        fprintf(f, "<rect x=\"%d\" y=\"%d\" width=\"%d\" height=\"%d\" fill=\"none\" stroke=\"#c8c8c8\" stroke-width=\"2\"/>\n", s->x0 * CELL,
                s->y0 * CELL, (s->x1 - s->x0) * CELL, (s->y1 - s->y0) * CELL);
        write_text(f, s->x0, s->y0 - 0.5, "", "#dcdcdc", s->label);
    }
    for (int i = 0; i < c->component_high_water; i++) {
        const Component *comp = &c->components[i];
        if (!comp->in_use) continue;
        int w, h;
        component_get_size(comp, &w, &h);
        fprintf(f, "<rect x=\"%d\" y=\"%d\" width=\"%d\" height=\"%d\" fill=\"#18181c\" stroke=\"#c8c8c8\" stroke-width=\"2\"/>\n", comp->grid_x * CELL,
                comp->grid_y * CELL, w * CELL, h * CELL);
        for (int p = 0; p < comp->pin_count; p++) {
            int px, py;
            component_pin_world_pos(comp, p, &px, &py);
            int bx = MIN(MAX(px, comp->grid_x), comp->grid_x + w), by = MIN(MAX(py, comp->grid_y), comp->grid_y + h);
            fprintf(f, "<path d=\"M%d %dL%d %d\" stroke=\"#828282\" stroke-width=\"2\"/>\n", px * CELL, py * CELL, bx * CELL, by * CELL);
        }
        char turn[96];
        double cx = comp->grid_x + w / 2.0, cy = comp->grid_y + h / 2.0;
        snprintf(turn, sizeof(turn), "text-anchor=\"middle\" dominant-baseline=\"middle\" transform=\"rotate(%d %.1f %.1f)\"", w < h ? -90 : 0,
                 cx * CELL, cy * CELL);
        write_text(f, cx, cy, turn, "#a0a0a0", comp->ic_def->name);
    }
    for (int i = 0; i < c->wire_high_water; i++) {
        const Wire *w = &c->wires[i];
        if (!w->in_use) continue;
        const Layer *l = &c->layers[w->layer_slot];
        fprintf(f, "<path d=\"M%d %dL%d %d\" stroke=\"#%02x%02x%02x\" stroke-width=\"2\" stroke-linecap=\"round\"/>\n", w->from_x * CELL,
                w->from_y * CELL, w->to_x * CELL, w->to_y * CELL, l->color_r, l->color_g, l->color_b);
        if (w->kind != WIRE_KIND_NORMAL) {
            fprintf(f, "<circle cx=\"%d\" cy=\"%d\" r=\"3\" fill=\"%s\" stroke=\"#c8c8c8\"/>\n", w->from_x * CELL, w->from_y * CELL,
                    w->kind == WIRE_KIND_INPUT ? "#c8c8c8" : "#18181c");
        }
    }
    for (int i = 0; i < c->via_high_water; i++) {
        if (c->vias[i].in_use) fprintf(f, "<circle cx=\"%d\" cy=\"%d\" r=\"2.5\" fill=\"#f0f0f0\"/>\n", c->vias[i].x * CELL, c->vias[i].y * CELL);
    }
    for (int i = 0; i < c->text_label_high_water; i++) {
        const TextLabel *t = &c->text_labels[i];
        if (t->in_use) write_text(f, t->x, t->y + 0.9, "", "#dcdcdc", t->text);
    }
    fputs("</svg>\n", f);
    int ok = !ferror(f);
    return fclose(f) == 0 && ok;
}
