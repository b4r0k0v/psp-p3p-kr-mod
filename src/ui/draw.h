#ifndef P3P_UI_DRAW_H
#define P3P_UI_DRAW_H

#include <stdint.h>

enum {
    P3P_KEY_ICON_CIRCLE = 178,
    P3P_KEY_ICON_CROSS = 179,
    P3P_KEY_ICON_TRIANGLE = 181,
    P3P_KEY_ICON_DPAD_LR = 454,
};

typedef struct {
    uint32_t background;
    uint32_t highlight;
    uint32_t heading;
    uint32_t controls;
    uint32_t desc_bg;
    uint32_t border;
} P3pUiPalette;

_Static_assert(sizeof(P3pUiPalette) == 24, "UI palette layout mismatch");

extern const P3pUiPalette p3p_ui_palettes[2];
extern const char p3p_ui_label_decide[], p3p_ui_label_cancel[];

void p3p_ui_draw_text(uint32_t color, int x, int y, const char *text);
void p3p_ui_draw_bmd_text(uint32_t color, int x, int y, int handle, int message_index);
void p3p_ui_draw_rect(uint32_t color, int x, int y, int width, int height);
void p3p_ui_draw_key_icon(int sprite_id, int x, int y, int scale);
void p3p_ui_draw_panel(uint32_t bg, uint32_t border, int x, int y, int width, int height);
void p3p_ui_draw_accent_row(uint32_t fill, uint32_t accent, int x, int y, int width, int height);

#endif /* P3P_UI_DRAW_H */
