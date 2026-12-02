/*
 * Problem mode on the simulator: answers are written with a stroke the recognizer
 * reads as '1' (verified in the core tests), so grading follows the problem's answer.
 */
#include <string.h>
#include "test.h"
#include "sim.h"
#include "sim_scenes.h"
#include "ui.h"
#include "io.h"
#include "records.h"
#include "quiz_screen.h"

extern uint32_t sim_now;
extern int sim_last_sound;
void sim_eeprom_erase(void);

static const int one[] = { 160, 100, 161, 150, 160, 200 };

SUITE(quiz_flow)
{
    sim_reset(0);
    sim_eeprom_erase();
    records_load();
    CHECK_EQ(records_get(0)->valid, 0);

    ui_init(SCR_HOME);
    sim_tap(89, 128);                   /* 문제 풀기 */
    sim_tap(160, 71);                   /* level 1 */
    CHECK_EQ(ui_current(), SCR_QUIZ);
    const quiz_set_t *q = quiz_screen_set();
    CHECK_EQ(q->index, 0);
    CHECK_EQ(q->level, 0);

    /* SW2 with nothing written: refused */
    sim_press(SW2);
    CHECK_EQ(q->index, 0);

    /* write '1', wait for the 1 s pause: the answer box gets "1" */
    sim_write(one, 3);
    sim_wait(1100);
    /* SW1 deletes it, SW2 is refused again */
    sim_press(SW1);
    sim_press(SW2);
    CHECK_EQ(q->index, 0);

    /* four digits: the fourth is refused, three remain; delete them all */
    for (int i = 0; i < 4; i++) { sim_write(one, 3); sim_wait(1100); }
    CHECK_EQ(sim_last_sound, 6);        /* SND_ERROR */
    sim_press(SW1); sim_press(SW1); sim_press(SW1);

    /* ten problems answered with "1" */
    int expected_correct = 0;
    for (int i = 0; i < 10; i++) {
        CHECK_EQ(ui_current(), SCR_QUIZ);
        CHECK_EQ(q->index, i);
        uint16_t answer = q->cur.answer;
        sim_write(one, 3);
        sim_press(SW2);                 /* within the pause: recognized first, then submitted */
        CHECK_EQ(q->index, i + 1);
        if (answer == 1) expected_correct++;
        CHECK_EQ(q->correct, expected_correct);
        sim_wait(2000);                 /* feedback, then the next problem or the result */
    }
    CHECK_EQ(ui_current(), SCR_RESULT);

    /* the result became the level's record (EEPROM) */
    const record_t *rec = records_get(0);
    CHECK_EQ(rec->valid, 1);
    CHECK_EQ(rec->score, expected_correct);
    records_load();                     /* survives a reload */
    CHECK_EQ(records_get(0)->score, expected_correct);

    /* again: a fresh set of the same level */
    sim_tap(160, 208);
    CHECK_EQ(ui_current(), SCR_QUIZ);
    CHECK_EQ(quiz_screen_set()->index, 0);
    CHECK_EQ(quiz_screen_set()->level, 0);

    /* home abandons it */
    sim_tap(282, 19);
    CHECK_EQ(ui_current(), SCR_HOME);
    CHECK_EQ(led_get(), 0);
    CHECK_EQ(sim_errors, 0);
}
