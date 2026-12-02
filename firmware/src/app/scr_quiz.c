/*
 * scr_quiz.c - problem solving mode (proposal 3, figure 2)
 *
 *   write the answer one character at a time; 1 s after lifting the pen the
 *   character is recognized (digits only) and added to the answer box.
 *   SW1: erase the character being written, or the last digit of the answer
 *   SW2: submit (a character still on the pad is recognized first)
 *   correct: short sound, green box; wrong: long warning, red box + the answer
 *   after QUIZ_SET_SIZE problems the result screen follows.
 */
#include <string.h>
#include "compat.h"
#include "board.h"
#include "lcd.h"
#include "theme.h"
#include "layout.h"
#include "systick.h"
#include "adc.h"
#include "perf.h"
#include "io.h"
#include "sounds.h"
#include "quiz.h"
#include "textutil.h"
#include "writepad.h"
#include "app.h"
#include "ui.h"
#include "quiz_screen.h"

#define FEEDBACK_OK_MS     800
#define FEEDBACK_WRONG_MS  1800
#define STREAK_LED_MS      1000

enum { B_HOME };

static const button_t buttons[] PROGMEM = {
    { HOME_BUTTON_X, HOME_BUTTON_Y, HOME_BUTTON_W, HOME_BUTTON_H, lbl_home, B_HOME, BTN_NORMAL },
};

static quiz_set_t set;
static answer_t ans;
static uint8_t level_req, start_pending;
static uint8_t feedback;                /* showing the grade of the last answer */
static uint32_t feedback_until, streak_led_until;

void quiz_screen_start(uint8_t level)
{
    level_req = level;
    start_pending = 1;
}

const quiz_set_t *quiz_screen_set(void) { return &set; }

/* ---------------- drawing ---------------- */
static void draw_progress(void)
{
    char buf[12];
    uint8_t n = (uint8_t)(set.index + 1), i = 0;
    if (n >= 10) buf[i++] = (char)('0' + n / 10);
    buf[i++] = (char)('0' + n % 10);
    strcpy_P(buf + i, PSTR(" / 10"));
    gfx_text_box(TOP_LABEL, &font_16b, buf, ALIGN_LEFT, C_MUTED, C_BG);
}

static void draw_problem(void)
{
    char buf[16];
    quiz_format(&set.cur, buf);
    gfx_text_box(PROBLEM_TEXT, &font_32b, buf, ALIGN_RIGHT, C_TEXT, C_BG);
}

static void draw_answer(uint16_t border, uint16_t fill)
{
    rect_t b = ANSWER_BOX;
    gfx_round_rect(b, 8, 2, border, fill, C_BG);
    rect_t in = { (int16_t)(b.x + 4), (int16_t)(b.y + 4), (int16_t)(b.w - 8), (int16_t)(b.h - 8) };
    gfx_text_box(in, &font_32b, ans.digits, ALIGN_CENTER, C_TEXT, fill);
}

static const char sw_hint[] PROGMEM = "SW1 지우기 · SW2 제출";

static void footer_left(const char *msg_P, const char *tail, uint16_t color)
{
    char buf[64];
    strcpy_P(buf, msg_P);
    if (tail) strcat(buf, tail);
    ui_footer(buf, color, sw_hint);
}

static void footer_default(void)
{
    ui_footer_P(PSTR("방금 인식된 글자: -"), C_MUTED, sw_hint);
}

static void show_problem(void)
{
    answer_clear(&ans);
    draw_progress();
    draw_problem();
    draw_answer(C_ACCENT, C_ACCENT_BG);
    footer_default();
}

/* ---------------- input ---------------- */
/* recognizes what is on the pad; returns 1 if a digit was added */
static uint8_t take_character(void)
{
    recog_result_t r;
    wp_recognize(MASK_DIGITS, &r, 0);
    if (r.status == RECOG_OK) {
        char d[2] = { (char)('0' + r.cls), 0 };
        if (answer_push(&ans, r.cls)) {
            draw_answer(C_ACCENT, C_ACCENT_BG);
            footer_left(PSTR("방금 인식된 글자: "), d, C_MUTED);
            return 1;
        }
        sound_play(SND_ERROR);
        footer_left(PSTR("답은 세 자리까지 쓸 수 있어요"), 0, C_BAD);
    } else if (r.status == RECOG_UNSURE) {
        sound_play(SND_RETRY);
        footer_left(PSTR("? 알아보기 어려워요. 다시 써 주세요"), 0, C_BAD);
    }
    return 0;
}

static void submit(void)
{
    if (wp_has_ink()) {
        take_character();
        if (wp_has_ink()) return;
    }
    if (ans.len == 0) {
        sound_play(SND_ERROR);
        footer_left(PSTR("답을 먼저 써 주세요"), 0, C_BAD);
        return;
    }
    uint32_t now = millis();
    uint16_t right = set.cur.answer;
    if (quiz_set_submit(&set, answer_value(&ans), now)) {
        sound_play(SND_CORRECT);
        draw_answer(C_OK, C_OK_BG);
        footer_left(PSTR("정답!"), 0, C_OK);
        led_set(leds_streak(set.streak));
        streak_led_until = now + STREAK_LED_MS;
        feedback_until = now + FEEDBACK_OK_MS;
    } else {
        char num[6];
        text_u16(num, right);
        sound_play(SND_WRONG);
        draw_answer(C_BAD, C_BAD_BG);
        footer_left(PSTR("틀렸어요. 정답은 "), num, C_BAD);
        led_set(leds_progress(set.index));
        streak_led_until = 0;
        feedback_until = now + FEEDBACK_WRONG_MS;
    }
    feedback = 1;
}

/* ---------------- screen ---------------- */
static uint32_t make_seed(void)
{
    /* light sensor noise + time of the button press */
    uint32_t s = adc_read(CDS_ADC_CH);
    s = (s << 16) ^ perf_ticks() ^ (millis() << 5);
    return s;
}

static void enter(void)
{
    if (start_pending) {
        start_pending = 0;
        quiz_set_begin(&set, level_req, make_seed(), millis());
    }
    feedback = 0;
    streak_led_until = 0;
    lcd_fill_screen(C_BG);
    ui_draw_buttons();
    wp_draw();
    show_problem();
    led_set(leds_progress(set.index));
}

static void on_button(uint8_t id)
{
    (void)id;
    ui_goto(SCR_HOME);              /* leaving abandons the set */
}

static void on_pen(const touch_evt_t *e)
{
    if (!feedback) wp_pen(e);
}

static void on_switch(uint8_t presses)
{
    if (feedback) return;
    if (presses & SW1) {
        if (wp_has_ink()) {
            wp_clear();
        } else if (answer_pop(&ans)) {
            draw_answer(C_ACCENT, C_ACCENT_BG);
            footer_default();
        }
    }
    if (presses & SW2) submit();
}

static void on_tick(uint32_t now)
{
    if (streak_led_until && (int32_t)(now - streak_led_until) >= 0) {
        streak_led_until = 0;
        led_set(leds_progress(set.index));
    }
    if (feedback) {
        if ((int32_t)(now - feedback_until) < 0) return;
        feedback = 0;
        if (quiz_set_done(&set)) {
            ui_goto(SCR_RESULT);
            return;
        }
        wp_clear();
        show_problem();
        return;
    }
    if (wp_due(now)) take_character();
}

const screen_t scr_quiz PROGMEM = {
    .enter = enter,
    .on_button = on_button,
    .on_pen = on_pen,
    .on_switch = on_switch,
    .on_tick = on_tick,
    .buttons = buttons,
    .n_buttons = ARRAY_LEN(buttons),
};
