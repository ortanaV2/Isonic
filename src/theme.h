#ifndef ISONIC_THEME_H
#define ISONIC_THEME_H

#include <SDL2/SDL.h>

/* The app's color themes. Every color drawn anywhere comes from the current
   Theme below; the drawing files each map their own color names onto its
   fields (see the #define block at the top of render.c, taskbar.c, ...).
   The numeric values are what settings.ini stores - append only. */
typedef enum {
    THEME_ISONIC, /* the original dark gray look, and the default */
    THEME_EDA,    /* black canvas, the same hues tuned to look like a PCB editor */
    THEME_COUNT
} ThemeId;

typedef struct {
    /* canvas */
    SDL_Color canvas_bg;
    SDL_Color grid;
    SDL_Color selection;       /* selected/hovered items, ghosts, the marquee */
    SDL_Color selection_dot;   /* endpoint dots of a selected/hovered wire */
    SDL_Color label;
    SDL_Color label_dim;       /* Output terminals, the IC body name */
    SDL_Color connection;
    SDL_Color ic_border;
    SDL_Color section;
    SDL_Color via_ring;
    SDL_Color signal_high;
    SDL_Color signal_low;      /* also unknown/conflict */
    SDL_Color diag_error;
    SDL_Color diag_warning;
    SDL_Color chip_error;      /* the bottom-left diagnostics chips */
    SDL_Color chip_warning;
    SDL_Color chip_border;
    SDL_Color chip_text;
    SDL_Color tooltip_bg;
    SDL_Color tooltip_text;

    /* panels: Layers, Manage Data, Settings, dropdown menus */
    SDL_Color panel_bg;
    SDL_Color panel_border;
    SDL_Color header_text;
    SDL_Color text;
    SDL_Color text_dim;
    SDL_Color field_bg;        /* a text field being typed into */
    SDL_Color focus;           /* outline of that field */
    SDL_Color button;
    SDL_Color button_hover;
    SDL_Color button_disabled;
    SDL_Color icon_disabled;
    SDL_Color row_active;      /* the active layer's row */
    SDL_Color accent;          /* selected/active buttons */
    SDL_Color accent_hover;
    SDL_Color capturing;       /* a keybind box waiting for its key */
    SDL_Color scroll_track;
    SDL_Color scroll_thumb;
    SDL_Color scroll_thumb_hover;

    /* taskbar and its dropdown rows */
    SDL_Color bar_bg;
    SDL_Color bar_button;      /* also the dividers between button groups */
    SDL_Color bar_button_hover;
    SDL_Color bar_tooltip_border;
    SDL_Color menu_row;
    SDL_Color menu_row_hover;
    SDL_Color menu_row_active_hover;
} Theme;

/* The colors offered for layers. These exact values are what a layer stores
   and what is written to .isonic files, no matter which theme is active -
   see theme_layer_color for how they look on screen. */
#define LAYER_PRESET_COUNT 8
extern const SDL_Color k_layer_presets[LAYER_PRESET_COUNT];

void theme_set(ThemeId id);
const Theme *theme_current(void);
/* Button label in the Settings popup, e.g. "EDA". */
const char *theme_name(ThemeId id);

/* The on-screen color for a layer's stored color: each preset has its own
   version per theme, anything else (a hand-edited file) is shown as it is.
   Only ever used for drawing, so switching themes never changes a schematic. */
SDL_Color theme_layer_color(Uint8 r, Uint8 g, Uint8 b);

#endif
