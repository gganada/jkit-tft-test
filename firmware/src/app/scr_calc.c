/*
 * scr_calc.c - calculator mode (proposal: 추가 기능)
 *
 *   write digits and + − × ÷ = one at a time; each character is recognized
 *   with the classes the expression allows at that point; '=' evaluates.
 *   SW1: erase the character being written, the result, or the last character
 *   SW2: clear everything
 */
#include <string.h>
#include "compat.h"
#include "lcd.h"
#include "theme.h"
#include "layout.h"
#include "sounds.h"
#include "io.h"
#include "calc.h"
#include "writepad.h"
#include "app.h"
#include "ui.h"
#include "calc_screen.h"

enum { B_HOME };

static const button_t buttons[] PROGMEM = {
    { HOME_BUTTON_X, HOME_BUTTON_Y, HOME_BUTTON_W, HOME_BUTTON_H, lbl_home, B_HOME, BTN_NORMAL },
};

static calc_t calc;

const calc_t *calc_screen_state(void) { return &calc; }

static void draw_line(void)
{
    rect_t box = LINE_BOX;
    if (calc.len == 0 && calc.state == CALC_EDIT) {
        gfx_text_box_P(box, &font_16b, PSTR("수식을 한 글자씩 쓰세요"), ALIGN_CENTER, C_MUTED, C_BG);
        return;
    }
    char buf[96];
    calc_display(&calc, buf);
    const font_t *f = &font_32b;
    if (font_text_width(f, buf) > (uint16_t)(box.w - 8)) f = &font_16b;      /* long expression */
    gfx_text_box(box, f, buf, ALIGN_RIGHT, calc.state == CALC_ERROR ? C_BAD : C_TEXT, C_BG);
}

static const char sw_hint[] PROGMEM = "SW1 지우기 · SW2 전체 지우기";

static void footer_msg(const char *msg_P, const char *tail_P, uint16_t color)
{
    char buf[64];
    strcpy_P(buf, msg_P);
    if (tail_P) strcat_P(buf, tail_P);
    ui_footer(buf, color, sw_hint);
}

static void footer_default(void)
{
    ui_footer_P(PSTR("방금 인식된 글자: -"), C_MUTED, sw_hint);
}

/* tells why some characters cannot come next */
static void footer_limits(void)
{
    if (calc.state != CALC_EDIT) return;
    uint16_t m = calc_mask(&calc);
    if (!(m & MASK_DIGITS) && calc.len && !(calc.len >= CALC_MAX_LEN))
        footer_msg(PSTR("숫자는 여섯 자리까지 쓸 수 있어요"), 0, C_MUTED);
    else if (calc.len >= CALC_MAX_LEN - 1)
        footer_msg(PSTR("수식이 가득 찼어요. = 를 쓰세요"), 0, C_MUTED);
}

static void take_character(void)
{
    recog_result_t r;
    wp_recognize(calc_mask(&calc), &r, 0);
    if (r.status == RECOG_UNSURE) {
        sound_play(SND_RETRY);
        footer_msg(PSTR("? 알아보기 어려워요. 다시 써 주세요"), 0, C_BAD);
        return;
    }
    if (r.status != RECOG_OK) return;

    calc_input_t res = calc_input(&calc, recog_ascii(r.cls));
    if (res == CALC_REJECTED) {
        sound_play(SND_ERROR);
        return;
    }
    draw_line();
    if (res == CALC_EVALUATED && calc.state == CALC_ERROR) {
        sound_play(SND_ERROR);
        footer_msg(calc.err == CALC_ERR_DIV0 ? PSTR("0으로 나눌 수 없어요") : PSTR("수가 너무 커요"), 0, C_BAD);
        return;
    }
    if (res == CALC_EVALUATED) sound_play(SND_CORRECT);
    footer_msg(PSTR("방금 인식된 글자: "), recog_text_P(r.cls), C_MUTED);
    footer_limits();
}

static void enter(void)
{
    calc_clear(&calc);
    lcd_fill_screen(C_BG);
    ui_title_P(PSTR("계산기"));
    ui_draw_buttons();
    draw_line();
    wp_draw();
    footer_default();
    led_set(0);
}

static void on_button(uint8_t id)
{
    (void)id;
    ui_goto(SCR_HOME);
}

static void on_pen(const touch_evt_t *e) { wp_pen(e); }

static void on_switch(uint8_t presses)
{
    if (presses & SW1) {
        if (wp_has_ink()) {
            wp_clear();
        } else if (calc_backspace(&calc)) {
            draw_line();
            footer_default();
        }
    }
    if (presses & SW2) {
        calc_clear(&calc);
        wp_clear();
        draw_line();
        footer_default();
    }
}

static void on_tick(uint32_t now)
{
    if (wp_due(now)) take_character();
}

const screen_t scr_calc PROGMEM = {
    .enter = enter,
    .on_button = on_button,
    .on_pen = on_pen,
    .on_switch = on_switch,
    .on_tick = on_tick,
    .buttons = buttons,
    .n_buttons = ARRAY_LEN(buttons),
};
