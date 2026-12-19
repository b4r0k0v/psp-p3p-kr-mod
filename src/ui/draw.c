#include "ui/draw.h"

void p3p_ui_draw_panel(uint32_t bg, uint32_t border, int x, int y, int width, int height)
{
    p3p_ui_draw_rect(bg, x, y, width, height);
    p3p_ui_draw_rect(border, x, y, width, 1);
    p3p_ui_draw_rect(border, x, y + height - 1, width, 1);
    p3p_ui_draw_rect(border, x, y + 1, 1, height - 2);
    p3p_ui_draw_rect(border, x + width - 1, y + 1, 1, height - 2);
}

void p3p_ui_draw_accent_row(uint32_t fill, uint32_t accent, int x, int y, int width, int height)
{
    p3p_ui_draw_rect(fill, x, y, width, height);
    p3p_ui_draw_rect(accent, x, y, 3, height);
}
