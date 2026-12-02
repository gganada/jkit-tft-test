/* scr_quiz.c - problem solving screen (Phase 9) */
#include "compat.h"
#include "lcd.h"
#include "theme.h"
#include "layout.h"
#include "app.h"
#include "ui.h"
#include "quiz_screen.h"

enum { B_HOME };

static const button_t buttons[] PROGMEM = {
    { HOME_BUTTON_X, HOME_BUTTON_Y, HOME_BUTTON_W, HOME_BUTTON_H, lbl_home, B_HOME, BTN_NORMAL },
};

static uint8_t level;

void quiz_screen_start(uint8_t lv) { level = lv; }

static void enter(void)
{
    lcd_fill_screen(C_BG);
    ui_title_P(PSTR("문제 풀기"));
    ui_draw_buttons();
}

static void on_button(uint8_t id)
{
    (void)id;
    ui_goto(SCR_HOME);
}

const screen_t scr_quiz PROGMEM = { enter, on_button, 0, 0, 0, buttons, ARRAY_LEN(buttons) };
