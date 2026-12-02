/*
 * scr_info.c - information and measurements (proposal: 예상 자원 사용량을 Timer1로
 * 실측해 최종 보고서에 싣는다)
 *
 *   firmware and model version, LCD controller, model self-test, recognition
 *   time per character (Timer1), SRAM use and deepest stack, live touch values.
 *   SW2 writes the same report to the UART.
 */
#include <stdio.h>
#include <string.h>
#include "compat.h"
#include "board.h"
#include "lcd.h"
#include "theme.h"
#include "layout.h"
#include "io.h"
#include "uart.h"
#include "touch.h"
#include "stackmon.h"
#include "model_weights.h"
#include "stats.h"
#include "app.h"
#include "ui.h"

enum { B_HOME };

static const button_t buttons[] PROGMEM = {
    { HOME_BUTTON_X, HOME_BUTTON_Y, HOME_BUTTON_W, HOME_BUTTON_H, lbl_home, B_HOME, BTN_NORMAL },
};

#define ROW(n) ((int16_t)(40 + 19 * (n)))

static uint32_t next_touch;

static void line(uint8_t row, const char *label_P, const char *value)
{
    gfx_text_box_P((rect_t){ 12, ROW(row), 110, 18 }, &font_12, label_P, ALIGN_LEFT, C_MUTED, C_BG);
    gfx_text_box((rect_t){ 122, ROW(row), 188, 18 }, &font_12, value, ALIGN_LEFT, C_TEXT, C_BG);
}

static void report(uint8_t to_uart)
{
    char v[40];
    const recog_stats_t *st = stats_get();
    uint16_t free_region = ram_free_region(), unused = ram_never_used();

    snprintf_P(v, sizeof(v), PSTR("%s / %s"), FW_VERSION, MODEL_ID);
    if (to_uart) LOG("firmware %s\n", v); else line(0, PSTR("펌웨어 / 모델"), v);

    snprintf_P(v, sizeof(v), PSTR("0x%04X (%u)"), lcd_id(), lcd_init_tries());
    if (to_uart) LOG("lcd id %s\n", v); else line(1, PSTR("LCD ID (시도)"), v);

    if (app_status.selftest_bad)
        snprintf_P(v, sizeof(v), PSTR("fail (%u)"), app_status.selftest_bad);
    else
        snprintf_P(v, sizeof(v), PSTR("ok, 6 vectors %lu ms"), (unsigned long)(app_status.selftest_us / 1000));
    if (to_uart) LOG("model self-test %s\n", v); else line(2, PSTR("모델 자가 진단"), v);

    if (st->count) {
        snprintf_P(v, sizeof(v), PSTR("%lu + %lu us"), (unsigned long)st->last_pre_us, (unsigned long)st->last_mlp_us);
        if (to_uart) LOG("last character: preprocess + mlp = %s\n", v); else line(3, PSTR("마지막 글자"), v);
        snprintf_P(v, sizeof(v), PSTR("avg %lu, max %lu us (%u)"),
                   (unsigned long)(st->sum_total_us / st->count), (unsigned long)st->max_total_us, st->count);
        if (to_uart) LOG("per character: %s\n", v); else line(4, PSTR("글자당 인식"), v);
    } else if (!to_uart) {
        line(3, PSTR("마지막 글자"), "-");
        line(4, PSTR("글자당 인식"), "-");
    }

    snprintf_P(v, sizeof(v), PSTR("static %u B, stack max %u B"), ram_static_bytes(), (uint16_t)(free_region - unused));
    if (to_uart) LOG("sram %s\n", v); else line(5, PSTR("SRAM 사용"), v);
    snprintf_P(v, sizeof(v), PSTR("%u B of 4096"), unused);
    if (to_uart) LOG("sram never used %s\n", v); else line(6, PSTR("SRAM 여유(최소)"), v);
}

static void touch_line(void)
{
    touch_raw_t r;
    char v[40];
    if (touch_sample(&r)) snprintf_P(v, sizeof(v), PSTR("a %u  b %u  z %u"), r.a, r.b, r.z);
    else                  snprintf_P(v, sizeof(v), PSTR("- (z %u)"), r.z);
    line(7, PSTR("터치 원시값"), v);
}

static void enter(void)
{
    lcd_fill_screen(C_BG);
    ui_title_P(PSTR("정보"));
    ui_draw_buttons();
    report(0);
    touch_line();
    ui_footer_P(PSTR("SW2: 같은 내용을 UART로 출력"), C_MUTED, 0);
    next_touch = 0;
}

static void on_button(uint8_t id)
{
    (void)id;
    ui_goto(SCR_HOME);
}

static void on_switch(uint8_t presses)
{
    if (presses & SW2) report(1);
}

static void on_tick(uint32_t now)
{
    if ((int32_t)(now - next_touch) < 0) return;
    next_touch = now + 200;
    touch_line();
}

const screen_t scr_info PROGMEM = {
    .enter = enter,
    .on_button = on_button,
    .on_switch = on_switch,
    .on_tick = on_tick,
    .buttons = buttons,
    .n_buttons = ARRAY_LEN(buttons),
};
