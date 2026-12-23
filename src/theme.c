#include "theme.h"

/* Green is left out on purpose, it's the HIGH signal color in every theme,
   so a green layer would be ambiguous with an active signal wire whenever
   layer preview is on. The first four are also the default
   layers' colors, see circuit_init in circuit.c - keep the two in sync. */
const SDL_Color k_layer_presets[LAYER_PRESET_COUNT] = {
    { 235, 220, 40, 255 },  /* yellow */
    { 60, 110, 235, 255 },  /* blue */
    { 235, 150, 40, 255 },  /* orange */
    { 170, 90, 235, 255 },  /* violet */
    { 220, 70, 70, 255 },   /* red */
    { 70, 200, 220, 255 },  /* cyan */
    { 230, 230, 230, 255 }, /* white */
    { 180, 120, 80, 255 },  /* brown */
};

/* What the EDA theme shows for each of the eight above, in the same order and
   the same hue, only tuned for a black canvas. All stay below full
   brightness, so the brightest red is left to the error color, the bright
   green to HIGH and full cyan to selections (cyan itself is a teal here). */
static const SDL_Color k_eda_layer_colors[LAYER_PRESET_COUNT] = {
    { 210, 200, 0, 255 },   /* yellow */
    { 45, 95, 225, 255 },   /* blue */
    { 205, 100, 0, 255 },   /* orange */
    { 155, 55, 210, 255 },  /* violet */
    { 180, 0, 0, 255 },     /* red */
    { 0, 125, 135, 255 },   /* cyan */
    { 205, 205, 205, 255 }, /* white */
    { 125, 75, 35, 255 },   /* brown */
};

static const char *k_theme_names[THEME_COUNT] = { "Isonic", "EDA" };

static const Theme k_themes[THEME_COUNT] = {
    [THEME_ISONIC] = {
        .canvas_bg = { 24, 24, 28, 255 },
        .grid = { 48, 48, 54, 255 },
        .selection = { 90, 170, 255, 255 },
        .selection_dot = { 165, 210, 255, 255 },
        .label = { 225, 225, 230, 255 },
        .label_dim = { 140, 140, 146, 255 },
        .connection = { 235, 235, 240, 255 },
        .ic_border = { 190, 190, 196, 255 },
        .section = { 190, 190, 196, 255 },
        .via_ring = { 220, 220, 225, 255 },
        .signal_high = { 55, 205, 85, 255 },
        .signal_low = { 140, 140, 145, 255 },
        .diag_error = { 220, 70, 70, 255 },
        .diag_warning = { 235, 190, 40, 255 },
        .chip_error = { 220, 65, 60, 255 },
        .chip_warning = { 235, 175, 45, 255 },
        .chip_border = { 20, 20, 22, 255 },
        .chip_text = { 25, 25, 28, 255 },
        .tooltip_bg = { 25, 25, 28, 255 },
        .tooltip_text = { 230, 230, 235, 255 },

        .panel_bg = { 32, 32, 36, 255 },
        .panel_border = { 20, 20, 22, 255 },
        .header_text = { 190, 190, 196, 255 },
        .text = { 225, 225, 230, 255 },
        .text_dim = { 140, 140, 146, 255 },
        .field_bg = { 20, 20, 22, 255 },
        .focus = { 90, 170, 255, 255 },
        .button = { 50, 50, 56, 255 },
        .button_hover = { 64, 64, 72, 255 },
        .button_disabled = { 38, 38, 42, 255 },
        .icon_disabled = { 90, 90, 96, 255 },
        .row_active = { 76, 76, 82, 255 },
        .accent = { 70, 130, 200, 255 },
        .accent_hover = { 82, 145, 215, 255 },
        .capturing = { 230, 90, 60, 255 },
        .scroll_track = { 26, 26, 30, 255 },
        .scroll_thumb = { 90, 90, 98, 255 },
        .scroll_thumb_hover = { 110, 110, 120, 255 },

        .bar_bg = { 40, 40, 44, 255 },
        .bar_button = { 60, 60, 66, 255 },
        .bar_button_hover = { 76, 76, 84, 255 },
        .bar_tooltip_border = { 70, 70, 78, 255 },
        .menu_row = { 40, 40, 44, 255 },
        .menu_row_hover = { 56, 56, 62, 255 },
        .menu_row_active_hover = { 85, 145, 215, 255 },
    },
    /* Panel borders are lighter than the panels here, not darker as above:
       against a black canvas a dark border would be invisible. */
    [THEME_EDA] = {
        .canvas_bg = { 0, 0, 0, 255 },
        .grid = { 72, 72, 72, 255 },
        .selection = { 0, 255, 255, 255 },
        .selection_dot = { 190, 255, 255, 255 },
        .label = { 225, 225, 225, 255 },
        .label_dim = { 160, 160, 160, 255 },
        .connection = { 230, 230, 230, 255 },
        .ic_border = { 195, 195, 195, 255 },
        .section = { 150, 150, 150, 255 },
        .via_ring = { 225, 225, 225, 255 },
        .signal_high = { 0, 210, 60, 255 },
        .signal_low = { 120, 120, 120, 255 },
        .diag_error = { 255, 0, 0, 255 },
        .diag_warning = { 240, 160, 0, 255 },
        .chip_error = { 255, 0, 0, 255 },
        .chip_warning = { 240, 160, 0, 255 },
        .chip_border = { 0, 0, 0, 255 },
        .chip_text = { 0, 0, 0, 255 },
        .tooltip_bg = { 12, 12, 12, 255 },
        .tooltip_text = { 240, 240, 240, 255 },

        .panel_bg = { 14, 14, 14, 255 },
        .panel_border = { 74, 74, 74, 255 },
        .header_text = { 200, 200, 200, 255 },
        .text = { 240, 240, 240, 255 },
        .text_dim = { 150, 150, 150, 255 },
        .field_bg = { 0, 0, 0, 255 },
        .focus = { 0, 255, 255, 255 },
        .button = { 34, 34, 34, 255 },
        .button_hover = { 58, 58, 58, 255 },
        .button_disabled = { 20, 20, 20, 255 },
        .icon_disabled = { 84, 84, 84, 255 },
        .row_active = { 62, 62, 62, 255 },
        .accent = { 0, 90, 210, 255 },
        .accent_hover = { 0, 110, 240, 255 },
        .capturing = { 225, 60, 0, 255 },
        .scroll_track = { 0, 0, 0, 255 },
        .scroll_thumb = { 90, 90, 90, 255 },
        .scroll_thumb_hover = { 125, 125, 125, 255 },

        .bar_bg = { 20, 20, 20, 255 },
        .bar_button = { 42, 42, 42, 255 },
        .bar_button_hover = { 66, 66, 66, 255 },
        .bar_tooltip_border = { 90, 90, 90, 255 },
        .menu_row = { 20, 20, 20, 255 },
        .menu_row_hover = { 50, 50, 50, 255 },
        .menu_row_active_hover = { 0, 110, 240, 255 },
    },
};

static ThemeId g_current = THEME_ISONIC;

void theme_set(ThemeId id) {
    g_current = ((int)id >= 0 && id < THEME_COUNT) ? id : THEME_ISONIC;
}

const Theme *theme_current(void) {
    return &k_themes[g_current];
}

const char *theme_name(ThemeId id) {
    return ((int)id >= 0 && id < THEME_COUNT) ? k_theme_names[id] : "";
}

SDL_Color theme_layer_color(Uint8 r, Uint8 g, Uint8 b) {
    if (g_current == THEME_EDA) {
        for (int i = 0; i < LAYER_PRESET_COUNT; i++) {
            const SDL_Color *p = &k_layer_presets[i];
            if (p->r == r && p->g == g && p->b == b) return k_eda_layer_colors[i];
        }
    }
    return (SDL_Color){ r, g, b, 255 };
}
