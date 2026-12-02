/* scr_home.c - start screen: mode selection (proposal: [문제 풀기] [계산기]) */
#include "compat.h"
#include "lcd.h"
#include "theme.h"
#include "io.h"
#include "app.h"
#include "ui.h"

app_status_t app_status;
const char lbl_home[] PROGMEM = "홈";

static const char lbl_quiz[] PROGMEM = "문제 풀기";
static const char lbl_calc[] PROGMEM = "계산기";
static const char lbl_tools[] PROGMEM = "도구";

enum { B_QUIZ, B_CALC, B_TOOLS };

static const button_t buttons[] PROGMEM = {
    { 24, 86, 130, 84, lbl_quiz, B_QUIZ, BTN_PRIMARY },
    { 166, 86, 130, 84, lbl_calc, B_CALC, BTN_PRIMARY },
    { 10, 204, 64, 30, lbl_tools, B_TOOLS, BTN_NORMAL },
};

static void enter(void)
{
    led_set(0);
    lcd_fill_screen(C_BG);
    gfx_text_box_P((rect_t){ 0, 22, 320, 26 }, &font_16b, PSTR("손글씨 인식 산수 학습기"), ALIGN_CENTER, C_TEXT, C_BG);
    gfx_text_box_P((rect_t){ 0, 50, 320, 18 }, &font_12, PSTR("답을 손으로 쓰면 바로 채점합니다"), ALIGN_CENTER, C_MUTED, C_BG);
    ui_draw_buttons();
    if (app_status.selftest_bad)
        gfx_text_box_P((rect_t){ 84, 204, 226, 30 }, &font_12, PSTR("모델 자가 진단 실패: 도구 > 정보"),
                       ALIGN_RIGHT, C_BAD, C_BG);
}

static void on_button(uint8_t id)
{
    if (id == B_QUIZ)      ui_goto(SCR_LEVEL);
    else if (id == B_CALC) ui_goto(SCR_CALC);
    else                   ui_goto(SCR_TOOLS);
}

const screen_t scr_home PROGMEM = {
    .enter = enter,
    .on_button = on_button,
    .buttons = buttons,
    .n_buttons = ARRAY_LEN(buttons),
};
