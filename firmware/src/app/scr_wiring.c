/*
 * scr_wiring.c - wiring diagnostic: finds loose or bridged wires between the
 * kit and the LCD shield while the user presses and bends them
 *
 *   Runs a check pass on every tick (core/wirecheck.h: LCD data lines read back
 *   from the controller, control lines and supply, controller reset, touch plate
 *   continuity, bridged lines) and counts the passes with each fault.
 *   A cell turns red for a second after a fault and stays pink once one was
 *   seen; a fault also beeps, lights its data line on the LEDs (LED n = D(n-1),
 *   all LEDs for a control-line fault or reset) and writes the raw readings to
 *   the UART. A reset controller is initialized again and the screen redrawn.
 *   SW1: clear the counts   SW2: write the counts to the UART
 */
#include "compat.h"
#include "systick.h"
#include "lcd.h"
#include "theme.h"
#include "layout.h"
#include "sounds.h"
#include "io.h"
#include "uart.h"
#include "textutil.h"
#include "wiring.h"
#include "app.h"
#include "ui.h"

enum { B_HOME };

static const button_t buttons[] PROGMEM = {
    { HOME_BUTTON_X, HOME_BUTTON_Y, HOME_BUTTON_W, HOME_BUTTON_H, lbl_home, B_HOME, BTN_NORMAL },
};

/* cells: 0..7 data lines D0..D7, then the WIRE_ITEMS other checks */
#define CELLS (8 + WIRE_ITEMS)

static const char l_control[] PROGMEM = "제어선";
static const char l_reset[] PROGMEM = "LCD 리셋";
static const char l_plate_a[] PROGMEM = "터치 판 A";
static const char l_plate_b[] PROGMEM = "터치 판 B";
static const char l_bridge[] PROGMEM = "합선";
static const char *const item_labels[WIRE_ITEMS] PROGMEM = {
    [WIRE_CONTROL] = l_control, [WIRE_RESET] = l_reset,
    [WIRE_PLATE_A] = l_plate_a, [WIRE_PLATE_B] = l_plate_b, [WIRE_BRIDGE] = l_bridge,
};

static const char sw_hint[] PROGMEM = "SW1 초기화 · SW2 UART 출력";

#define GUIDE_LINE ((rect_t){ 10, 172, 300, 18 })

#define RECENT_MS  1000         /* a cell stays red this long after a fault */
#define REFRESH_MS 200
#define LOG_MS     250          /* raw readings of failed passes, at most this often */
#define BEEP_MS    700

enum { ST_OK, ST_SEEN, ST_NOW, ST_UNDRAWN = 0xFF };

static wire_counts_t counts;
static wire_expect_t expect;
static uint32_t started, next_refresh, last_log, last_beep, last_reinit;
static uint32_t last_bad[CELLS];
static uint16_t drawn_count[CELLS];
static uint8_t drawn_state[CELLS];
static uint8_t drawn_ok;

const wire_counts_t *wiring_counts(void) { return &counts; }      /* for the app tests */

static rect_t cell_rect(uint8_t k)
{
    if (k < 8) return (rect_t){ (int16_t)(8 + 38 * k), 56, 34, 40 };
    return (rect_t){ (int16_t)(10 + 61 * (k - 8)), 104, 56, 40 };
}

static uint16_t cell_count(uint8_t k) { return k < 8 ? counts.line[k] : counts.item[k - 8]; }

static uint8_t cell_state(uint8_t k, uint32_t now)
{
    if (!cell_count(k)) return ST_OK;
    return (uint32_t)(now - last_bad[k]) < RECENT_MS ? ST_NOW : ST_SEEN;
}

static void draw_cell(uint8_t k, uint8_t state)
{
    rect_t r = cell_rect(k);
    uint16_t fill = C_OK_BG, border = C_OK, label = C_TEXT, value = C_OK;
    if (state == ST_SEEN) { fill = C_BAD_BG; border = C_BAD; value = C_BAD; }
    if (state == ST_NOW)  { fill = C_BAD; border = C_BAD; label = C_BG; value = C_BG; }
    gfx_round_rect(r, 5, 1, border, fill, C_BG);

    rect_t top = { (int16_t)(r.x + 2), (int16_t)(r.y + 3), (int16_t)(r.w - 4), 16 };
    rect_t bottom = { top.x, (int16_t)(r.y + 21), top.w, 16 };
    if (k < 8) {
        char name[3] = { 'D', (char)('0' + k), 0 };
        gfx_text_box(top, &font_12, name, ALIGN_CENTER, label, fill);
    } else {
        gfx_text_box_P(top, &font_12, (const char *)pgm_read_ptr(&item_labels[k - 8]), ALIGN_CENTER, label, fill);
    }
    char buf[8];
    uint16_t n = cell_count(k);
    if (n > 9999) strcpy_P(buf, PSTR("9999+"));
    else          text_u16(buf, n);
    gfx_text_box(bottom, &font_12, buf, ALIGN_CENTER, value, fill);
}

static void draw_status(void)
{
    char buf[48], *p = buf;
    uint32_t s = (uint32_t)(millis() - started) / 1000;
    strcpy_P(p, PSTR("검사 "));
    p += strlen(p);
    if (counts.passes > 65535) { strcpy_P(p, PSTR("65535+")); p += strlen(p); }
    else                       p = text_u16(p, (uint16_t)counts.passes);
    strcpy_P(p, PSTR("회 · "));
    p += strlen(p);
    p = text_u16(p, (uint16_t)(s > 65535 ? 65535 : s));
    strcpy_P(p, PSTR("초"));
    gfx_text_box((rect_t){ 10, 150, 300, 18 }, &font_12, buf, ALIGN_LEFT, C_TEXT, C_BG);

    if (counts.bridged) {                           /* name the bridged lines */
        p = buf;
        strcpy_P(p, PSTR("합선된 선:"));
        p += strlen(p);
        for (uint8_t i = 0; i < 8; i++)
            if (counts.bridged & (1 << i)) { *p++ = ' '; *p++ = 'D'; *p++ = (char)('0' + i); }
        *p = 0;
        gfx_text_box(GUIDE_LINE, &font_12, buf, ALIGN_LEFT, C_BAD, C_BG);   /* in place of the first hint */
    }
}

static void draw_footer(uint8_t ok)
{
    ui_footer_P(ok ? PSTR("이상 없음") : PSTR("오류 있음"), ok ? C_OK : C_BAD, sw_hint);
    drawn_ok = ok;
}

static void draw_all(void)
{
    lcd_fill_screen(C_BG);
    ui_title_P(PSTR("배선 진단"));
    ui_draw_buttons();
    gfx_text_box_P((rect_t){ 10, 36, 300, 18 }, &font_12, PSTR("LCD 데이터 선 (숫자: 오류 횟수)"),
                   ALIGN_LEFT, C_MUTED, C_BG);
    gfx_text_box_P(GUIDE_LINE, &font_12, PSTR("쉴드와 배선을 누르거나 흔들면서 지켜보세요."),
                   ALIGN_LEFT, C_MUTED, C_BG);
    gfx_text_box_P((rect_t){ 10, 190, 300, 18 }, &font_12, PSTR("오류가 나면 소리가 나고 그 선의 LED가 켜집니다."),
                   ALIGN_LEFT, C_MUTED, C_BG);
    for (uint8_t k = 0; k < CELLS; k++) drawn_state[k] = ST_UNDRAWN;
    draw_footer(wire_counts_ok(&counts));
    next_refresh = 0;
}

static void refresh(uint32_t now)
{
    uint8_t leds = 0;
    for (uint8_t k = 0; k < CELLS; k++) {
        uint8_t st = cell_state(k, now);
        if (st != drawn_state[k] || cell_count(k) != drawn_count[k]) {
            draw_cell(k, st);
            drawn_state[k] = st;
            drawn_count[k] = cell_count(k);
        }
        if (st != ST_NOW) continue;
        if (k < 8)                          leds |= (uint8_t)(1 << k);
        else if (k == 8 + WIRE_PLATE_A)     leds |= 0x80;   /* plate A: WR - D7 */
        else if (k == 8 + WIRE_PLATE_B)     leds |= 0x40;   /* plate B: RS - D6 */
        else if (k == 8 + WIRE_BRIDGE)      leds |= counts.bridged;
        else                                leds = 0xFF;    /* control lines, reset */
    }
    led_set(leds);
    draw_status();
    uint8_t ok = wire_counts_ok(&counts);
    if (ok != drawn_ok) draw_footer(ok);
}

static void restart(void)
{
    wire_clear(&counts);
    started = millis();
    for (uint8_t k = 0; k < CELLS; k++) last_bad[k] = 0;
}

static void enter(void)
{
    restart();
    uint8_t wr = wiring_init();
    wiring_expect(&expect);
    LOG("wire check started, write test %u\n", wr);
    draw_all();
}

static void leave(void)
{
    wiring_done();
    led_set(0);
    wiring_log_counts("summary", &counts, millis() - started);
}

static void on_button(uint8_t id)
{
    (void)id;
    ui_goto(SCR_HOME);
}

static void on_switch(uint8_t presses)
{
    if (presses & SW1) {
        restart();
        draw_all();
    }
    if (presses & SW2) wiring_log_counts("summary", &counts, millis() - started);
}

static void mark(uint8_t k, uint32_t now) { last_bad[k] = now; }

static void on_tick(uint32_t now)
{
    wire_sample_t s;
    wire_pass_t p;
    wiring_sample(&s);
    wire_evaluate(&s, &expect, &p);
    wire_count(&counts, &p);

    if (!wire_pass_ok(&p)) {
        for (uint8_t i = 0; i < 8; i++)
            if (p.lines & (1 << i)) mark(i, now);
        if (p.control)     mark(8 + WIRE_CONTROL, now);
        if (p.reset)       mark(8 + WIRE_RESET, now);
        if (p.plates & 1)  mark(8 + WIRE_PLATE_A, now);
        if (p.plates & 2)  mark(8 + WIRE_PLATE_B, now);
        if (p.bridged)     mark(8 + WIRE_BRIDGE, now);
        if ((uint32_t)(now - last_log) >= LOG_MS) {
            wiring_log_pass("fault", &s, &p);
            last_log = now;
        }
        if ((uint32_t)(now - last_beep) >= BEEP_MS) {
            sound_play(SND_ERROR);
            last_beep = now;
        }
        /* the controller came back from a reset (or the supply): set it up
           again and redraw; not more often than every 2 s */
        if (p.reset && (uint32_t)(now - last_reinit) >= 2000) {
            last_reinit = now;
            lcd_status_t st = lcd_init();
            LOG("wire: LCD reset seen, init again: status %u, tries %u\n", st, lcd_init_tries());
            wiring_init();
            draw_all();
        }
    }

    if ((int32_t)(now - next_refresh) >= 0) {
        next_refresh = now + REFRESH_MS;
        refresh(now);
    }
}

const screen_t scr_wiring PROGMEM = {
    .enter = enter,
    .leave = leave,
    .on_button = on_button,
    .on_switch = on_switch,
    .on_tick = on_tick,
    .buttons = buttons,
    .n_buttons = ARRAY_LEN(buttons),
};
