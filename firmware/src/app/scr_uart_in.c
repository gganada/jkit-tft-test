/*
 * scr_uart_in.c - UART input mode (proposal, risk plan: the UART input version is
 * kept as a fallback demo)
 *
 *   the PC (tools/uart/send_image.py) sends 28x28 images; the kit runs the same
 *   int8 network, shows image and result, and answers with a RESULT packet that
 *   carries the raw logits, so the PC can compare them with the TFLite reference.
 */
#include <string.h>
#include "compat.h"
#include "lcd.h"
#include "theme.h"
#include "layout.h"
#include "uart.h"
#include "perf.h"
#include "io.h"
#include "sounds.h"
#include "packet.h"
#include "preprocess.h"
#include "mlp.h"
#include "recog.h"
#include "textutil.h"
#include "writepad.h"
#include "app.h"
#include "ui.h"

enum { B_HOME };

static const button_t buttons[] PROGMEM = {
    { HOME_BUTTON_X, HOME_BUTTON_Y, HOME_BUTTON_W, HOME_BUTTON_H, lbl_home, B_HOME, BTN_NORMAL },
};

#define IMG_X 16
#define IMG_Y 48
#define IMG_SCALE 4

static pkt_decoder_t dec;
static uint16_t handled;

static void rx_hook(uint8_t b) { pkt_feed(&dec, b); }

static void enter(void)
{
    handled = 0;
    lcd_fill_screen(C_BG);
    ui_title_P(PSTR("UART 입력"));
    ui_draw_buttons();
    gfx_rect(IMG_X - 1, IMG_Y - 1, PP_SIZE * IMG_SCALE + 2, PP_SIZE * IMG_SCALE + 2, 1, C_BORDER);
    gfx_text_box_P((rect_t){ 140, 52, 170, 24 }, &font_16b, PSTR("PC 이미지 대기 중"), ALIGN_LEFT, C_MUTED, C_BG);
    ui_footer_P(PSTR("PC: tools/uart/send_image.py"), C_MUTED, 0);
    led_set(0);

    /* received packets go straight into the writing pad's work buffer */
    pkt_decoder_init(&dec, wp_work(), PP_WORK_BYTES);
    uart_set_rx_hook(rx_hook);

    uint8_t p[PKT_HELLO_LEN] = { HELLO_UART_INPUT };
    memcpy(p + 1, MODEL_ID, 8);
    pkt_write(uart_putc, PKT_HELLO, p, sizeof(p));
}

static void leave(void)
{
    uart_set_rx_hook(0);
}

static void on_button(uint8_t id)
{
    (void)id;
    ui_goto(SCR_HOME);
}

static void handle_image(void)
{
    const uint8_t *buf = dec.buf;
    uint8_t seq = buf[0];
    uint16_t mask = (uint16_t)(buf[1] | (buf[2] << 8));
    const uint8_t *img = buf + 3;

    int8_t logits[MODEL_CLASSES];
    recog_result_t r;
    uint32_t t0 = perf_ticks();
    mlp_run(img, logits, 0);
    recog_decide(logits, mask, &r);
    uint32_t us = (perf_ticks() - t0) * PERF_US_PER_TICK;

    uint8_t head[4] = { seq, (uint8_t)r.status, r.cls, r.prob_pct };
    pkt_write2(uart_putc, PKT_RESULT, head, 4, (const uint8_t *)logits, MODEL_CLASSES);

    gfx_gray_image(IMG_X, IMG_Y, img, PP_SIZE, PP_SIZE, IMG_SCALE);
    lcd_fill_rect(140, 52, 170, 110, C_BG);
    uint8_t ok = r.status == RECOG_OK;
    gfx_text_box_P((rect_t){ 140, 52, 60, 48 }, &font_32b, ok ? recog_text_P(r.cls) : PSTR("?"),
                   ALIGN_LEFT, ok ? C_TEXT : C_BAD, C_BG);
    char line[32];
    char *s = text_u16(line, r.prob_pct);
    strcpy_P(s, PSTR(" %  ·  "));
    s = text_u16(line + strlen(line), (uint16_t)(us / 1000));
    strcpy_P(s, PSTR(" ms"));
    gfx_text_box((rect_t){ 140, 104, 170, 22 }, &font_16b, line, ALIGN_LEFT, C_MUTED, C_BG);
    strcpy_P(line, PSTR("처리한 이미지 "));
    text_u16(line + strlen(line), ++handled);
    gfx_text_box((rect_t){ 140, 132, 170, 22 }, &font_12, line, ALIGN_LEFT, C_MUTED, C_BG);
}

static void on_tick(uint32_t now)
{
    (void)now;
    if (!dec.ready) return;
    if (dec.type == PKT_IMAGE && dec.len == PKT_IMAGE_LEN) handle_image();
    pkt_release(&dec);
}

const screen_t scr_uart_in PROGMEM = {
    .enter = enter,
    .leave = leave,
    .on_button = on_button,
    .on_tick = on_tick,
    .buttons = buttons,
    .n_buttons = ARRAY_LEN(buttons),
};
