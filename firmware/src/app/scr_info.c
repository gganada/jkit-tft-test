/* scr_info.c - information and measurements (Phase 12) */
#include "compat.h"
#include "lcd.h"
#include "theme.h"
#include "layout.h"
#include "app.h"
#include "ui.h"

enum { B_HOME };

static const button_t buttons[] PROGMEM = {
    { HOME_BUTTON_X, HOME_BUTTON_Y, HOME_BUTTON_W, HOME_BUTTON_H, lbl_home, B_HOME, BTN_NORMAL },
};

static void enter(void)
{
    lcd_fill_screen(C_BG);
    ui_title_P(PSTR("정보"));
    ui_draw_buttons();
}

static void on_button(uint8_t id)
{
    (void)id;
    ui_goto(SCR_HOME);
}

const screen_t scr_info PROGMEM = {
    .enter = enter,
    .on_button = on_button,
    .buttons = buttons,
    .n_buttons = ARRAY_LEN(buttons),
};
