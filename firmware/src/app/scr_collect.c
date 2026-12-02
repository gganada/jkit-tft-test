/*
 * scr_collect.c - data collection mode (proposal: 키트가 전처리한 28x28 이미지를
 * UART로 PC에 보내 학습 데이터로 쓴다)
 *
 *   choose the label, write the character; 1 s after lifting the pen the
 *   preprocessed 28x28 image is sent as a SAMPLE packet (tools/uart/collect.py
 *   stores it) and shown together with what the current model reads.
 *   SW1: erase the character being written   SW2: next label
 */
#include <string.h>
#include "compat.h"
#include "lcd.h"
#include "theme.h"
#include "layout.h"
#include "sounds.h"
#include "uart.h"
#include "io.h"
#include "packet.h"
#include "preprocess.h"
#include "textutil.h"
#include "writepad.h"
#include "app.h"
#include "ui.h"

static const char lbl_prev[] PROGMEM = "이전";
static const char lbl_next[] PROGMEM = "다음";

enum { B_HOME, B_PREV, B_NEXT };

static const button_t buttons[] PROGMEM = {
    { HOME_BUTTON_X, HOME_BUTTON_Y, HOME_BUTTON_W, HOME_BUTTON_H, lbl_home, B_HOME, BTN_NORMAL },
    { 10, 42, 52, 44, lbl_prev, B_PREV, BTN_NORMAL },
    { 134, 42, 52, 44, lbl_next, B_NEXT, BTN_NORMAL },
};

#define PREVIEW_X 254
#define PREVIEW_Y 36

static uint8_t label;
static uint16_t counts[MODEL_CLASSES];

static const char sw_hint[] PROGMEM = "SW1 지우기 · SW2 다음 라벨";

static void draw_label(void)
{
    gfx_text_box_P((rect_t){ 64, 40, 68, 48 }, &font_32b, recog_text_P(label), ALIGN_CENTER, C_TEXT, C_BG);
    char buf[16];
    strcpy_P(text_u16(buf, counts[label]), PSTR("개"));
    gfx_text_box((rect_t){ 190, 52, 58, 24 }, &font_16b, buf, ALIGN_RIGHT, C_MUTED, C_BG);
}

static void send_hello(uint8_t mode)
{
    uint8_t p[PKT_HELLO_LEN] = { mode };
    memcpy(p + 1, MODEL_ID, 8);
    pkt_write(uart_putc, PKT_HELLO, p, sizeof(p));
}

static void enter(void)
{
    lcd_fill_screen(C_BG);
    ui_title_P(PSTR("데이터 수집"));
    ui_draw_buttons();
    draw_label();
    gfx_rect(PREVIEW_X - 1, PREVIEW_Y - 1, 2 * PP_SIZE + 2, 2 * PP_SIZE + 2, 1, C_BORDER);
    wp_draw();
    ui_footer_P(PSTR("UART 스위치: AVR"), C_MUTED, sw_hint);
    led_set(0);
    send_hello(HELLO_COLLECT);
}

static void next_label(int8_t step)
{
    label = (uint8_t)((label + MODEL_CLASSES + step) % MODEL_CLASSES);
    draw_label();
}

static void on_button(uint8_t id)
{
    if (id == B_PREV)      next_label(-1);
    else if (id == B_NEXT) next_label(1);
    else                   ui_goto(SCR_HOME);
}

static void on_pen(const touch_evt_t *e) { wp_pen(e); }

static void on_switch(uint8_t presses)
{
    if ((presses & SW1) && wp_has_ink()) wp_clear();
    if (presses & SW2) next_label(1);
}

static void on_tick(uint32_t now)
{
    if (!wp_due(now)) return;
    recog_result_t r;
    const uint8_t *img;
    wp_recognize(MASK_ALL, &r, &img);
    if (!img) return;
    pkt_write2(uart_putc, PKT_SAMPLE, &label, 1, img, PP_PIXELS);
    counts[label]++;
    gfx_gray_image(PREVIEW_X, PREVIEW_Y, img, PP_SIZE, PP_SIZE, 2);
    draw_label();
    char buf[48];
    strcpy_P(buf, PSTR("보냄 · 모델이 읽은 글자: "));
    strcat_P(buf, r.status == RECOG_OK ? recog_text_P(r.cls) : PSTR("?"));
    ui_footer(buf, C_MUTED, sw_hint);
    sound_play(SND_CLICK);
}

const screen_t scr_collect PROGMEM = {
    .enter = enter,
    .on_button = on_button,
    .on_pen = on_pen,
    .on_switch = on_switch,
    .on_tick = on_tick,
    .buttons = buttons,
    .n_buttons = ARRAY_LEN(buttons),
};
