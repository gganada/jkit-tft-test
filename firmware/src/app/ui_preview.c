#include "compat.h"
#include "lcd.h"
#include "gfx.h"
#include "theme.h"
#include "ui_preview.h"

void ui_layout_preview(void)
{
    lcd_fill_screen(C_BG);
    gfx_text_box_P((rect_t){ 10, 6, 100, 26 }, &font_16, PSTR("3 / 10"), ALIGN_LEFT, C_MUTED, C_BG);
    gfx_round_rect((rect_t){ 252, 5, 60, 28 }, 7, 1, C_BORDER, C_BG, C_BG);
    gfx_text_box_P((rect_t){ 254, 7, 56, 24 }, &font_16b, PSTR("홈"), ALIGN_CENTER, C_TEXT, C_BG);

    gfx_text_box_P((rect_t){ 20, 40, 170, 48 }, &font_32b, PSTR("7 × 8 ="), ALIGN_RIGHT, C_TEXT, C_BG);
    gfx_round_rect((rect_t){ 202, 40, 96, 48 }, 8, 2, C_ACCENT, C_ACCENT_BG, C_BG);
    gfx_text_box_P((rect_t){ 206, 44, 88, 40 }, &font_32b, PSTR("5"), ALIGN_CENTER, C_TEXT, C_ACCENT_BG);

    gfx_dashed_rect(10, 94, 300, 116, 6, 4, C_BORDER);
    gfx_text_P(18, 99, &font_12, PSTR("여기에 한 글자씩 쓰기"), C_MUTED, C_BG);
    gfx_thick_line(150, 120, 175, 118, 2, C_INK);
    gfx_thick_line(175, 118, 160, 200, 2, C_INK);

    gfx_text_box_P((rect_t){ 10, 214, 150, 22 }, &font_12, PSTR("방금 인식된 글자: 5"), ALIGN_LEFT, C_MUTED, C_BG);
    gfx_text_box_P((rect_t){ 160, 214, 150, 22 }, &font_12, PSTR("SW1 지우기 · SW2 제출"), ALIGN_RIGHT, C_MUTED, C_BG);
}
