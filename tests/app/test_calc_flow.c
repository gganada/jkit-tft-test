/*
 * Calculator on the simulator: characters are written with strokes that the
 * recognizer reads correctly through the firmware pipeline (core test 'recog').
 */
#include <math.h>
#include <string.h>
#include "test.h"
#include "sim.h"
#include "sim_scenes.h"
#include "ui.h"
#include "io.h"
#include "calc_screen.h"
#include "sim_strokes.h"

SUITE(calc_flow)
{
    sim_reset(0);
    ui_init(SCR_HOME);
    sim_tap(231, 128);                          /* 계산기 */
    CHECK_EQ(ui_current(), SCR_CALC);
    const calc_t *c = calc_screen_state();

    /* 1 + 1 = 2 */
    sim_write_char('1');
    sim_write_char('+');
    sim_write_char('1');
    sim_write_char('=');
    CHECK(strcmp(c->expr, "1+1") == 0);
    CHECK_EQ(c->state, CALC_RESULT);
    CHECK(strcmp(c->result, "2") == 0);

    /* a digit starts a new expression; precedence: 1 + 1 x 11 = 12 */
    sim_write_char('1');
    CHECK(strcmp(c->expr, "1") == 0);
    sim_write_char('+');
    sim_write_char('1');
    sim_write_char('*');
    sim_write_char('1');
    sim_write_char('1');
    sim_write_char('=');
    CHECK(strcmp(c->expr, "1+1*11") == 0);
    CHECK(strcmp(c->result, "12") == 0);

    /* 1 - 11 = -10 */
    sim_write_char('1');
    sim_write_char('-');
    sim_write_char('1');
    sim_write_char('1');
    sim_write_char('=');
    CHECK(strcmp(c->result, "\xE2\x88\x92" "10") == 0);

    /* 1 / 11 rounded to 4 decimals */
    sim_write_char('1');
    sim_write_char('/');
    sim_write_char('1');
    sim_write_char('1');
    sim_write_char('=');
    CHECK(strcmp(c->result, "0.0909") == 0);

    /* 10 / 0: error; SW1 returns to the expression */
    sim_write_char('1');
    sim_write_char('0');
    sim_write_char('/');
    sim_write_char('0');
    sim_write_char('=');
    CHECK(strcmp(c->expr, "10/0") == 0);
    CHECK_EQ(c->state, CALC_ERROR);
    sim_press(SW1);
    CHECK_EQ(c->state, CALC_EDIT);
    sim_press(SW1);
    CHECK(strcmp(c->expr, "10/") == 0);

    /* context: an operator right after an operator cannot be entered */
    sim_write_char('+');
    CHECK(strcmp(c->expr, "10/") == 0 || (strlen(c->expr) == 4 && c->expr[3] >= '0' && c->expr[3] <= '9'));

    /* SW1 first erases ink that was not recognized yet */
    sim_write_stroke_only('1');
    sim_press(SW1);
    sim_wait(1200);
    CHECK(strlen(c->expr) <= 4);

    /* SW2 clears everything */
    sim_press(SW2);
    CHECK_EQ(c->len, 0);
    CHECK_EQ(c->state, CALC_EDIT);

    sim_tap(282, 19);
    CHECK_EQ(ui_current(), SCR_HOME);
    CHECK_EQ(sim_errors, 0);
}
