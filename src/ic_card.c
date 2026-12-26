#include <stdio.h>
#include "ic_card.h"
#include "text_util.h"
#include "theme.h"

#define CARD_W 340
#define CARD_PAD 12
#define CARD_LINE_H 18
#define CARD_GAP 8
#define CARD_BULLET_W 14
#define CARD_LINK_H 30
#define CARD_WINDOW_MARGIN 4

#define CARD_OPEN_DELAY_MS 400
/* For going from one IC to the next, or for closing. */
#define CARD_SWITCH_DELAY_MS 150

static int in_rect(const SDL_Rect *r, int x, int y) {
    return x >= r->x && x < r->x + r->w && y >= r->y && y < r->y + r->h;
}

static void set_draw_color(SDL_Renderer *renderer, SDL_Color col, Uint8 alpha) {
    SDL_SetRenderDrawColor(renderer, col.r, col.g, col.b, alpha);
}

void ic_card_close(IC_Card *card) {
    *card = (IC_Card){ 0 };
}

int ic_card_covers_point(const IC_Card *card, int x, int y) {
    return card->ic != NULL && in_rect(&card->rect, x, y);
}

int ic_card_link_covers_point(const IC_Card *card, int x, int y) {
    return card->ic != NULL && in_rect(&card->link_rect, x, y);
}

void ic_card_update(IC_Card *card, const IC_Def *hovered_ic, int row_y, int mx, int my) {
    Uint32 now = SDL_GetTicks();
    if (hovered_ic != NULL && hovered_ic->info == NULL) hovered_ic = NULL;
    if (ic_card_covers_point(card, mx, my)) {
        hovered_ic = card->ic;
        row_y = card->row_y;
    }

    /* The way to the link usually crosses other rows. As long as the cursor
       keeps getting closer to the card, they don't count. */
    int approaching = 0;
    if (card->ic != NULL && card->rect.w > 0) {
        approaching = card->rect.x > card->last_mx ? mx > card->last_mx : mx < card->last_mx;
    }
    card->last_mx = mx;

    if (hovered_ic != card->next_ic || approaching) {
        card->next_ic = hovered_ic;
        card->next_since = now;
    }
    if (hovered_ic == card->ic) return;
    Uint32 delay = card->ic != NULL ? CARD_SWITCH_DELAY_MS : CARD_OPEN_DELAY_MS;
    if (now - card->next_since < delay) return;
    card->ic = hovered_ic;
    card->row_y = row_y;
    card->rect = card->link_rect = (SDL_Rect){ 0, 0, 0, 0 }; /* until it's drawn */
}

/* Draws everything above the link and returns its height. With draw = 0 it only
   measures. */
static int card_text(SDL_Renderer *renderer, TTF_Font *font, const IC_Def *ic, int x, int y, int draw) {
    const Theme *theme = theme_current();
    const IC_Info *info = ic->info;
    int w = CARD_W - CARD_PAD * 2;
    int top = y;

    y += CARD_LINE_H * text_util_draw_wrapped(renderer, font, ic->name, x, y, w, CARD_LINE_H, draw ? &theme->text : NULL);
    y += CARD_LINE_H * text_util_draw_wrapped(renderer, font, info->kind, x, y, w, CARD_LINE_H, draw ? &theme->text_dim : NULL);

    if (info->replaced_by != NULL) {
        char line[96];
        snprintf(line, sizeof(line), "Obsolete, use %s instead", info->replaced_by);
        y += CARD_GAP;
        y += CARD_LINE_H * text_util_draw_wrapped(renderer, font, line, x, y, w, CARD_LINE_H, draw ? &theme->diag_warning : NULL);
    }

    y += CARD_GAP;
    for (int i = 0; i < IC_INFO_MAX_FEATURES && info->features[i] != NULL; i++) {
        if (draw) text_util_draw(renderer, font, "-", x, y, theme->text_dim);
        y += CARD_LINE_H * text_util_draw_wrapped(renderer, font, info->features[i], x + CARD_BULLET_W, y,
                                                  w - CARD_BULLET_W, CARD_LINE_H, draw ? &theme->text : NULL);
    }

    y += CARD_GAP;
    y += CARD_LINE_H * text_util_draw_wrapped(renderer, font, info->usage, x, y, w, CARD_LINE_H, draw ? &theme->text : NULL);
    return y - top;
}

void ic_card_render(SDL_Renderer *renderer, TTF_Font *font, IC_Card *card, const SDL_Rect *menu,
                    int window_w, int window_h, int mx, int my) {
    if (card->ic == NULL || font == NULL) return;
    const Theme *theme = theme_current();

    int text_h = card_text(renderer, font, card->ic, 0, 0, 0);
    SDL_Rect r = { menu->x + menu->w, card->row_y, CARD_W, CARD_PAD + text_h + CARD_PAD + CARD_LINK_H };
    if (r.x + r.w > window_w) r.x = menu->x - r.w;
    if (r.x < 0) r.x = 0;
    if (r.y + r.h > window_h - CARD_WINDOW_MARGIN) r.y = window_h - CARD_WINDOW_MARGIN - r.h;
    if (r.y < 0) r.y = 0;
    card->rect = r;
    card->link_rect = (SDL_Rect){ r.x, r.y + r.h - CARD_LINK_H, r.w, CARD_LINK_H };

    set_draw_color(renderer, theme->panel_bg, 255);
    SDL_RenderFillRect(renderer, &r);
    card_text(renderer, font, card->ic, r.x + CARD_PAD, r.y + CARD_PAD, 1);

    int link_hovered = in_rect(&card->link_rect, mx, my);
    set_draw_color(renderer, link_hovered ? theme->button_hover : theme->button, 255);
    SDL_RenderFillRect(renderer, &card->link_rect);
    const char *label = "View on DigiKey";
    int tw, th;
    text_util_measure(font, label, &tw, &th);
    int tx = r.x + CARD_PAD, ty = card->link_rect.y + (CARD_LINK_H - th) / 2;
    text_util_draw(renderer, font, label, tx, ty, theme->focus);
    if (link_hovered) {
        set_draw_color(renderer, theme->focus, 255);
        SDL_RenderDrawLine(renderer, tx, ty + th, tx + tw - 1, ty + th);
    }

    set_draw_color(renderer, theme->bar_tooltip_border, 255);
    SDL_RenderDrawRect(renderer, &r);
}
