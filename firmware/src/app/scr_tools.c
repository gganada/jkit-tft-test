/* scr_tools.c - tools menu: data collection, UART input (fallback demo), touch calibration,
 * wiring diagnostic, info */
#include "compat.h"
#include "lcd.h"
#include "theme.h"
#include "layout.h"
#include "calib.h"
#include "app.h"
#include "ui.h"

static const char lbl_collect[] PROGMEM = "데이터 수집";
static const char lbl_uart[] PROGMEM = "UART 입력";
static const char lbl_calib[] PROGMEM = "터치 보정";
static const char lbl_wiring[] PROGMEM = "배선 진단";
static const char lbl_info[] PROGMEM = "정보";

enum { B_HOME, B_COLLECT, B_UART, B_CALIB, B_WIRING, B_INFO };

static const button_t buttons[] PROGMEM = {
    { HOME_BUTTON_X, HOME_BUTTON_Y, HOME_BUTTON_W, HOME_BUTTON_H, lbl_home, B_HOME, BTN_NORMAL },
    { 20, 42, 135, 50, lbl_collect, B_COLLECT, BTN_NORMAL },
    { 165, 42, 135, 50, lbl_uart, B_UART, BTN_NORMAL },
    { 20, 100, 135, 50, lbl_calib, B_CALIB, BTN_NORMAL },
    { 165, 100, 135, 50, lbl_wiring, B_WIRING, BTN_NORMAL },
    { 20, 158, 280, 50, lbl_info, B_INFO, BTN_NORMAL },
};

static void enter(void)
{
    lcd_fill_screen(C_BG);
    ui_title_P(PSTR("도구"));
    ui_draw_buttons();
    gfx_text_box_P((rect_t){ 10, 214, 300, 22 }, &font_12, PSTR("데이터 수집·UART 입력은 UART 스위치를 AVR 쪽으로"),
                   ALIGN_LEFT, C_MUTED, C_BG);
}

static void on_button(uint8_t id)
{
    switch (id) {
    case B_COLLECT: ui_goto(SCR_COLLECT); break;
    case B_UART:    ui_goto(SCR_UART_IN); break;
    case B_CALIB:   calib_run(); ui_goto(SCR_TOOLS); break;
    case B_WIRING:  ui_goto(SCR_WIRING); break;
    case B_INFO:    ui_goto(SCR_INFO); break;
    default:        ui_goto(SCR_HOME); break;
    }
}

const screen_t scr_tools PROGMEM = {
    .enter = enter,
    .on_button = on_button,
    .buttons = buttons,
    .n_buttons = ARRAY_LEN(buttons),
};
