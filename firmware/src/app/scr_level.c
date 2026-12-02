/* scr_level.c - difficulty selection (proposal: 한 자리 덧셈·뺄셈 -> 구구단 -> 두 자리 수) */
#include "compat.h"
#include "lcd.h"
#include "theme.h"
#include "layout.h"
#include "app.h"
#include "quiz_screen.h"
#include "ui.h"

static const char lbl_l1[] PROGMEM = "1단계  한 자리 덧셈·뺄셈";
static const char lbl_l2[] PROGMEM = "2단계  구구단";
static const char lbl_l3[] PROGMEM = "3단계  두 자리 수 사칙연산";

enum { B_HOME, B_L1, B_L2, B_L3 };

static const button_t buttons[] PROGMEM = {
    { HOME_BUTTON_X, HOME_BUTTON_Y, HOME_BUTTON_W, HOME_BUTTON_H, lbl_home, B_HOME, BTN_NORMAL },
    { 16, 44, 288, 54, lbl_l1, B_L1, BTN_CHOICE },
    { 16, 106, 288, 54, lbl_l2, B_L2, BTN_CHOICE },
    { 16, 168, 288, 54, lbl_l3, B_L3, BTN_CHOICE },
};

static void enter(void)
{
    lcd_fill_screen(C_BG);
    ui_title_P(PSTR("난이도 선택"));
    ui_draw_buttons();
}

static void on_button(uint8_t id)
{
    if (id == B_HOME) {
        ui_goto(SCR_HOME);
        return;
    }
    quiz_screen_start((uint8_t)(id - B_L1));
    ui_goto(SCR_QUIZ);
}

const screen_t scr_level PROGMEM = { enter, on_button, 0, 0, 0, buttons, ARRAY_LEN(buttons) };
