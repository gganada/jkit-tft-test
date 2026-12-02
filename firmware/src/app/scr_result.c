/* scr_result.c - end of a set: score, time, best record (stored in the EEPROM) */
#include <string.h>
#include "compat.h"
#include "lcd.h"
#include "theme.h"
#include "layout.h"
#include "io.h"
#include "sounds.h"
#include "records.h"
#include "textutil.h"
#include "quiz_screen.h"
#include "app.h"
#include "ui.h"

static const char lbl_again[] PROGMEM = "다시 풀기";

enum { B_HOME, B_AGAIN };

static const button_t buttons[] PROGMEM = {
    { HOME_BUTTON_X, HOME_BUTTON_Y, HOME_BUTTON_W, HOME_BUTTON_H, lbl_home, B_HOME, BTN_NORMAL },
    { 90, 186, 140, 44, lbl_again, B_AGAIN, BTN_PRIMARY },
};

static void enter(void)
{
    const quiz_set_t *q = quiz_screen_set();
    record_t mine = { 1, q->correct, quiz_set_seconds(q) };
    uint8_t is_best = records_offer(q->level, &mine);
    const record_t *best = records_get(q->level);
    char buf[64], t[8];

    lcd_fill_screen(C_BG);
    ui_draw_buttons();
    strcpy_P(buf, PSTR("결과 · "));
    text_u16(buf + strlen(buf), (uint16_t)(q->level + 1));
    strcat_P(buf, PSTR("단계"));
    gfx_text_box(TOP_LABEL, &font_16b, buf, ALIGN_LEFT, C_TEXT, C_BG);

    char *s = text_u16(buf, q->correct);
    strcpy_P(s, PSTR(" / 10"));
    gfx_text_box((rect_t){ 0, 44, 320, 44 }, &font_32b, buf, ALIGN_CENTER, C_TEXT, C_BG);

    quiz_format_time(mine.seconds, t);
    strcpy_P(buf, PSTR("걸린 시간 "));
    strcat(buf, t);
    strcat_P(buf, PSTR("   최고 연속 정답 "));
    text_u16(buf + strlen(buf), q->best_streak);
    gfx_text_box((rect_t){ 0, 96, 320, 24 }, &font_16b, buf, ALIGN_CENTER, C_TEXT, C_BG);

    if (is_best) {
        gfx_text_box_P((rect_t){ 0, 130, 320, 24 }, &font_16b, PSTR("새 최고 기록!"), ALIGN_CENTER, C_OK, C_BG);
        sound_play(SND_RECORD);
    } else {
        quiz_format_time(best->seconds, t);
        strcpy_P(buf, PSTR("최고 기록 "));
        s = text_u16(buf + strlen(buf), best->score);
        strcpy_P(s, PSTR(" / 10 · "));
        strcat(buf, t);
        gfx_text_box((rect_t){ 0, 130, 320, 24 }, &font_16b, buf, ALIGN_CENTER, C_MUTED, C_BG);
    }
    led_set(leds_progress(q->correct));
}

static void on_button(uint8_t id)
{
    if (id == B_AGAIN) {
        quiz_screen_start(quiz_screen_set()->level);
        ui_goto(SCR_QUIZ);
    } else {
        ui_goto(SCR_HOME);
    }
}

const screen_t scr_result PROGMEM = {
    .enter = enter,
    .on_button = on_button,
    .buttons = buttons,
    .n_buttons = ARRAY_LEN(buttons),
};
