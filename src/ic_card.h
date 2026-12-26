#ifndef ISONIC_IC_CARD_H
#define ISONIC_IC_CARD_H

#include <SDL2/SDL.h>
#include <SDL2/SDL_ttf.h>
#include "ic_registry.h"

/* The info card next to the Components dropdown: what the hovered IC is, what
   it's good for (its IC_Info, see ic_registry.h), and a link to its product
   page. It opens after a short hover and stays open while the cursor is on it,
   so the link can be reached. */
typedef struct {
    const IC_Def *ic;      /* the IC on the card, NULL while it's closed */
    int row_y;             /* top of that IC's menu row, the card lines up with it */
    SDL_Rect rect;         /* as last drawn */
    SDL_Rect link_rect;
    const IC_Def *next_ic; /* what the cursor is on, NULL if nothing with a card */
    Uint32 next_since;     /* SDL_GetTicks() when next_ic last started to count */
    int last_mx;
} IC_Card;

void ic_card_close(IC_Card *card);

/* Call every frame while the dropdown is open, before ic_card_render.
   hovered_ic is the IC of the row under the cursor (NULL if there is none) and
   row_y the top of that row. */
void ic_card_update(IC_Card *card, const IC_Def *hovered_ic, int row_y, int mx, int my);

/* Draws the card to the right of the dropdown menu, or to its left if there
   isn't enough room. No-op while it's closed. */
void ic_card_render(SDL_Renderer *renderer, TTF_Font *font, IC_Card *card, const SDL_Rect *menu,
                    int window_w, int window_h, int mx, int my);

int ic_card_covers_point(const IC_Card *card, int x, int y);
int ic_card_link_covers_point(const IC_Card *card, int x, int y);

#endif
