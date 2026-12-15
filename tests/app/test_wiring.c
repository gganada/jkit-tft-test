/* Wiring diagnostic screen on the simulated HAL, with faults injected into the
 * simulated controller, touch plates and data lines. */
#include <string.h>
#include "test.h"
#include "sim.h"
#include "sim_scenes.h"
#include "theme.h"
#include "sounds.h"
#include "ui.h"
#include "io.h"
#include "touch.h"
#include "wirecheck.h"

extern uint8_t sim_lcd_open, sim_lcd_silent, sim_lcd_pwr, sim_lcd_bridge, sim_lcd_no_dbv;
extern int sim_lcd_inits;
extern touch_probe_t sim_probe;
extern char sim_log[];
extern int sim_log_len;
extern int sim_last_sound;
const wire_counts_t *wiring_counts(void);

static void faults_off(void)
{
    sim_lcd_open = sim_lcd_silent = sim_lcd_bridge = sim_lcd_no_dbv = 0;
    sim_lcd_pwr = 0x9C;
    sim_probe = (touch_probe_t){ 1000, 880, 30, 880, 30 };
}

static int logged(const char *s)
{
    sim_log[sim_log_len] = 0;
    return strstr(sim_log, s) != 0;
}

static int lines_clean(const wire_counts_t *c)
{
    for (int i = 0; i < 8; i++)
        if (c->line[i]) return 0;
    return 1;
}

/* fill color of a cell: data line i, or item WIRE_* (between its two text boxes) */
static uint16_t line_cell(int i) { return sim_pixel(8 + 38 * i + 3, 76); }
static uint16_t item_cell(int k) { return sim_pixel(10 + 61 * k + 3, 124); }

SUITE(wiring)
{
    sim_reset(0);
    faults_off();
    sim_log_len = 0;
    ui_init(SCR_HOME);
    sim_tap(42, 219);                                       /* tools */
    sim_tap(232, 125);                                      /* wiring diagnostic */
    CHECK_EQ(ui_current(), SCR_WIRING);
    CHECK(logged("wire check started, write test 1"));
    const wire_counts_t *c = wiring_counts();

    /* healthy kit: passes counted, nothing wrong, LEDs off, green cells */
    sim_wait(500);
    CHECK(c->passes >= 40);
    CHECK(wire_counts_ok(c));
    CHECK_EQ(led_get(), 0);
    CHECK_EQ(line_cell(0), C_OK_BG);
    CHECK_EQ(item_cell(WIRE_BRIDGE), C_OK_BG);

    /* D5 does not reach the controller: only D5 is named, beep, LED 6, raw log */
    sim_lcd_open = 0x20;
    sim_wait(300);
    CHECK(c->line[5] > 0);
    for (int i = 0; i < 8; i++)
        if (i != 5) CHECK_EQ(c->line[i], 0);
    CHECK_EQ(c->item[WIRE_CONTROL], 0);
    CHECK_EQ(led_get(), 0x20);
    CHECK_EQ(sim_last_sound, SND_ERROR);
    CHECK(logged("wire fault: lines 20"));
    CHECK_EQ(line_cell(5), C_BAD);
    CHECK_EQ(line_cell(4), C_OK_BG);

    /* the fault goes away: the count stays, the cell turns pink, the LED off */
    sim_lcd_open = 0;
    uint16_t n5 = c->line[5];
    sim_wait(1300);
    CHECK_EQ(c->line[5], n5);
    CHECK_EQ(led_get(), 0);
    CHECK_EQ(line_cell(5), C_BAD_BG);

    /* SW1 clears, SW2 writes the summary */
    sim_press(SW1);
    CHECK_EQ(c->passes, 0);
    CHECK(wire_counts_ok(c));
    sim_wait(300);                                          /* cells are redrawn on the next refresh */
    CHECK_EQ(line_cell(5), C_OK_BG);
    sim_log_len = 0;
    sim_press(SW2);
    CHECK(logged("wire summary:"));
    CHECK(logged("| ok"));

    /* controller does not answer: control lines, no data line blamed, all LEDs */
    sim_lcd_silent = 1;
    sim_wait(300);
    CHECK(c->item[WIRE_CONTROL] > 0);
    CHECK(lines_clean(c));
    CHECK_EQ(led_get(), 0xFF);
    CHECK_EQ(item_cell(WIRE_CONTROL), C_BAD);
    sim_lcd_silent = 0;

    /* controller reset (sleep in, display off): counted once, initialized again */
    sim_press(SW1);
    sim_log_len = 0;
    int inits = sim_lcd_inits;
    sim_lcd_pwr = 0x08;
    sim_wait(300);
    CHECK_EQ(c->item[WIRE_RESET], 1);
    CHECK_EQ(sim_lcd_inits, inits + 1);
    CHECK(logged("LCD reset seen"));
    CHECK(lines_clean(c));
    CHECK_EQ(c->item[WIRE_CONTROL], 0);

    /* touch plate A open */
    sim_press(SW1);
    sim_probe.a_hi = 3;
    sim_probe.a_lo = 1012;
    sim_wait(300);
    CHECK(c->item[WIRE_PLATE_A] > 0);
    CHECK_EQ(c->item[WIRE_PLATE_B], 0);
    CHECK_EQ(led_get(), 0x80);

    /* ... not judged while the panel is pressed */
    sim_press(SW1);
    sim_probe.z_idle = 100;
    sim_wait(300);
    CHECK(wire_counts_ok(c));
    faults_off();

    /* D3 and D4 bridged */
    sim_press(SW1);
    sim_lcd_bridge = 0x18;
    sim_wait(300);
    CHECK_EQ(c->bridged, 0x18);
    CHECK(c->item[WIRE_BRIDGE] > 0);
    CHECK(lines_clean(c));
    CHECK_EQ(led_get(), 0x18);
    faults_off();

    /* a controller that does not read WRDISBV back: no write test, no false faults */
    sim_lcd_no_dbv = 1;
    sim_log_len = 0;
    ui_goto(SCR_WIRING);
    CHECK(logged("write test 0"));
    sim_wait(300);
    CHECK(wire_counts_ok(c));
    faults_off();

    /* home: LEDs off, summary in the log */
    sim_log_len = 0;
    sim_tap(282, 19);
    CHECK_EQ(ui_current(), SCR_HOME);
    CHECK_EQ(led_get(), 0);
    CHECK(logged("wire summary"));
    CHECK_EQ(sim_errors, 0);
}
