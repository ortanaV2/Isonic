#include "scroll_area.h"
#include "theme.h"

#define BAR_W 3
#define BAR_MARGIN 2
#define BAR_MIN_H 20

int scroll_area_clamp(int scroll, int content_h, int view_h) {
    int max = content_h - view_h;
    if (scroll > max) scroll = max;
    return scroll < 0 ? 0 : scroll;
}

void scroll_area_draw_bar(SDL_Renderer *renderer, const SDL_Rect *view, int content_h, int scroll) {
    int max = content_h - view->h;
    int track_h = view->h - BAR_MARGIN * 2;
    if (max <= 0 || track_h <= BAR_MIN_H) return;
    int bar_h = track_h * view->h / content_h;
    if (bar_h < BAR_MIN_H) bar_h = BAR_MIN_H;
    SDL_Rect bar = { view->x + view->w - BAR_W - BAR_MARGIN,
                     view->y + BAR_MARGIN + (track_h - bar_h) * scroll / max, BAR_W, bar_h };
    SDL_Color col = theme_current()->scroll_thumb_hover;
    SDL_SetRenderDrawColor(renderer, col.r, col.g, col.b, 255);
    SDL_RenderFillRect(renderer, &bar);
}
