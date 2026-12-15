#include "sim.h"
#include "sim_scenes.h"
#include "calib.h"
#include "ui.h"
#include "io.h"
#include "records.h"
#include "quiz_screen.h"
#include "sim_strokes.h"

extern uint32_t sim_now;

void sim_tap(int x, int y)
{
    touch_evt_t e = { TOUCH_DOWN, (int16_t)x, (int16_t)y };
    ui_pen_event(&e);
    e.type = TOUCH_UP;
    ui_pen_event(&e);
}

void sim_write(const int *xy, int n)
{
    for (int i = 0; i < n; i++) {
        touch_evt_t e = { i == 0 ? TOUCH_DOWN : TOUCH_MOVE, (int16_t)xy[2 * i], (int16_t)xy[2 * i + 1] };
        sim_now += 10;
        ui_pen_event(&e);
        ui_tick(sim_now);
    }
    touch_evt_t up = { TOUCH_UP, (int16_t)xy[2 * n - 2], (int16_t)xy[2 * n - 1] };
    ui_pen_event(&up);
}

void sim_wait(unsigned ms)
{
    for (unsigned i = 0; i < ms; i += 10) {
        sim_now += 10;
        ui_tick(sim_now);
    }
}

void sim_press(unsigned char switches)
{
    ui_switches(switches);
}

static void calib_first(void) { calib_draw(0); }
static void home(void)  { ui_init(SCR_HOME); }
static void level(void) { ui_init(SCR_LEVEL); }
static void tools(void) { ui_init(SCR_TOOLS); }

void sim_eeprom_erase(void);

/* problem screen after writing "5" for 7 x 8 (as in the proposal's figure) */
static void quiz(void)
{
    sim_eeprom_erase();
    records_load();
    ui_init(SCR_HOME);
    quiz_screen_start(1);
    ui_goto(SCR_QUIZ);
    static const int one[] = { 160, 100, 161, 150, 160, 200 };
    sim_write(one, 3);
    sim_wait(1100);
    static const int six[] = { 175, 110, 150, 140, 145, 175, 160, 195, 180, 180, 175, 160, 150, 165 };
    sim_write(six, 7);
}

static void result(void)
{
    static const int one[] = { 160, 100, 161, 150, 160, 200 };
    sim_eeprom_erase();
    records_load();
    ui_init(SCR_HOME);
    quiz_screen_start(1);
    ui_goto(SCR_QUIZ);
    for (int i = 0; i < 10; i++) {
        sim_write(one, 3);
        ui_switches(SW2);
        sim_wait(2000);
    }
}

static void level_with_records(void)
{
    result();
    ui_goto(SCR_LEVEL);
}

/* data collection after sending a '7' for label 7 */
static void collect(void)
{
    ui_init(SCR_COLLECT);
    for (int i = 0; i < 7; i++) ui_switches(SW2);
    sim_write_char('7');
}

/* UART input after one image from the PC */
#include "packet.h"
#include "model_selftest.h"
void sim_uart_rx(const uint8_t *p, int n);
static uint8_t pk[1024];
static int pk_len;
static void pk_put(uint8_t b) { pk[pk_len++] = b; }
static void uart_in(void)
{
    ui_init(SCR_UART_IN);
    uint8_t head[3] = { 1, 0xFF, 0x7F };
    pk_len = 0;
    pkt_write2(pk_put, PKT_IMAGE, head, 3, model_selftest_pixels[0], 784);
    sim_uart_rx(pk, pk_len);
    sim_wait(20);
    ui_goto(SCR_HOME);              /* unhook */
    ui_init(SCR_UART_IN);
    sim_uart_rx(pk, pk_len);
    sim_wait(20);
}

/* information screen after two recognized characters, pen on the panel */
#include "touch.h"
extern touch_raw_t sim_touch;
extern uint8_t sim_touch_pressed;
static void info(void)
{
    ui_init(SCR_CALC);
    sim_write_char('1');
    sim_write_char('7');
    sim_touch = (touch_raw_t){ 512, 430, 120 };
    sim_touch_pressed = 1;
    ui_goto(SCR_INFO);
    sim_wait(300);
    sim_touch_pressed = 0;
}

/* wiring diagnostic: plate B failed a while ago, D5 is failing right now */
extern uint8_t sim_lcd_open;
extern touch_probe_t sim_probe;
static void wiring(void)
{
    ui_init(SCR_WIRING);
    sim_probe.b_hi = 5;
    sim_wait(60);
    sim_probe.b_hi = 880;
    sim_wait(1500);
    sim_lcd_open = 0x20;
    sim_wait(400);
    sim_lcd_open = 0;
}

/* 11 + 1 × 10 = 21 written on the calculator */
static void calc(void)
{
    ui_init(SCR_CALC);
    const char *s = "11+1*10=";
    while (*s) sim_write_char(*s++);
}

const sim_scene_t sim_scenes[] = {
    { "calib", calib_first },
    { "home", home },
    { "level", level },
    { "tools", tools },
    { "quiz", quiz },
    { "result", result },
    { "level_records", level_with_records },
    { "calc", calc },
    { "collect", collect },
    { "uart_in", uart_in },
    { "info", info },
    { "wiring", wiring },
};
const size_t sim_scene_count = sizeof(sim_scenes) / sizeof(sim_scenes[0]);
