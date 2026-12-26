#ifndef ISONIC_SCROLL_AREA_H
#define ISONIC_SCROLL_AREA_H

#include <SDL2/SDL.h>

/* Mouse-wheel scrolling for content that may be taller than the area it's
   shown in (Components dropdown, Settings popup). Scroll offsets are in pixels,
   0 = top. */
#define SCROLL_AREA_WHEEL_STEP 56 /* per wheel notch, about two rows */

/* The offset closest to scroll that doesn't leave the content. 0 if all of it
   fits. */
int scroll_area_clamp(int scroll, int content_h, int view_h);

/* A thin bar at the right edge of view that shows which part of the content is
   visible. Not clickable. Draws nothing if everything fits. */
void scroll_area_draw_bar(SDL_Renderer *renderer, const SDL_Rect *view, int content_h, int scroll);

#endif
