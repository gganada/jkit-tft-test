/* scr_level.c - difficulty selection (proposal: 한 자리 덧셈·뺄셈 -> 구구단 -> 두 자리 수) */
#include <string.h>
#include "compat.h"
#include "lcd.h"
#include "theme.h"
#include "layout.h"
#include "records.h"
#include "textutil.h"
#include "app.h"
#include "quiz_screen.h"
#include "ui.h"

static const char lbl_l1[] PROGMEM = "1단계  한 자리 덧셈·뺄셈";
static const char lbl_l2[] PROGMEM = "2단계  구구단";
static const char lbl_l3[] PROGMEM = "3단계  두 자리 수 사칙연산";

enum { B_HOME, B_L1, B_L2, B_L3 };

#define CHOICE_X 16
#define CHOICE_Y 44
#define CHOICE_W 288
#define CHOICE_H 54
#define CHOICE_STEP 62

static const button_t buttons[] PROGMEM = {
    { HOME_BUTTON_X, HOME_BUTTON_Y, HOME_BUTTON_W, HOME_BUTTON_H, lbl_home, B_HOME, BTN_NORMAL },
    { CHOICE_X, CHOICE_Y + 0 * CHOICE_STEP, CHOICE_W, CHOICE_H, lbl_l1, B_L1, BTN_CHOICE },
    { CHOICE_X, CHOICE_Y + 1 * CHOICE_STEP, CHOICE_W, CHOICE_H, lbl_l2, B_L2, BTN_CHOICE },
    { CHOICE_X, CHOICE_Y + 2 * CHOICE_STEP, CHOICE_W, CHOICE_H, lbl_l3, B_L3, BTN_CHOICE },
};

/* best record at the right end of each choice, redrawn with the button */
static void button_drawn(uint8_t id, uint16_t fill)
{
    if (id < B_L1) return;
    uint8_t lv = (uint8_t)(id - B_L1);
    const record_t *r = records_get(lv);
    if (!r->valid) return;
    char buf[32], t[8];
    strcpy_P(buf, PSTR("최고 "));
    char *s = text_u16(buf + strlen(buf), r->score);
    strcpy_P(s, PSTR("/10 · "));
    quiz_format_time(r->seconds, t);
    strcat(buf, t);
    rect_t box = { CHOICE_X + CHOICE_W - 112, (int16_t)(CHOICE_Y + lv * CHOICE_STEP + CHOICE_H - 20), 104, 16 };
    gfx_text_box(box, &font_12, buf, ALIGN_RIGHT, C_MUTED, fill);
}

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

const screen_t scr_level PROGMEM = {
    .enter = enter,
    .on_button = on_button,
    .on_button_drawn = button_drawn,
    .buttons = buttons,
    .n_buttons = ARRAY_LEN(buttons),
};
