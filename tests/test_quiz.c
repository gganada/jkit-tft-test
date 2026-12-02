#include <string.h>
#include "test.h"
#include "quiz.h"
#include "textutil.h"

static void check_level(uint8_t level)
{
    rng_t r;
    rng_seed(&r, 12345u + level);
    problem_t prev = { 0, 0, 0, 0 }, p;
    int bad = 0, repeats = 0, ops[4] = { 0, 0, 0, 0 };
    uint16_t max_answer = 0;
    for (int i = 0; i < 20000; i++) {
        quiz_make(&r, level, i ? &prev : 0, &p);
        ops[p.op]++;
        if (i && p.a == prev.a && p.b == prev.b && p.op == prev.op) repeats++;
        uint16_t want = p.op == OP_ADD ? p.a + p.b : p.op == OP_SUB ? p.a - p.b
                      : p.op == OP_MUL ? p.a * p.b : p.a / p.b;
        if (p.answer != want) bad++;
        if (p.answer > max_answer) max_answer = p.answer;
        switch (level) {
        case 0:
            if (p.a > 9 || p.b > 9 || (p.op != OP_ADD && p.op != OP_SUB)) bad++;
            if (p.op == OP_SUB && p.a < p.b) bad++;
            break;
        case 1:
            if (p.op != OP_MUL || p.a < 2 || p.a > 9 || p.b < 1 || p.b > 9) bad++;
            break;
        default:
            if (p.op == OP_ADD || p.op == OP_SUB) {
                if (p.a < 10 || p.a > 99 || p.b < 10 || p.b > 99) bad++;
                if (p.op == OP_SUB && p.a < p.b) bad++;
            } else if (p.op == OP_MUL) {
                if (p.a < 10 || p.a > 99 || p.b < 2 || p.b > 9) bad++;
            } else {
                if (p.a < 10 || p.a > 99 || p.b < 2 || p.b > 9 || p.a % p.b) bad++;
            }
        }
        prev = p;
    }
    CHECK_EQ(bad, 0);
    CHECK_EQ(repeats, 0);
    CHECK(max_answer < 1000);                       /* fits the three-digit answer box */
    if (level == 0) CHECK(ops[OP_ADD] > 8000 && ops[OP_SUB] > 8000);
    if (level == 2) for (int k = 0; k < 4; k++) CHECK(ops[k] > 4000);
}

SUITE(quiz)
{
    /* generator */
    for (uint8_t lv = 0; lv < QUIZ_LEVELS; lv++) check_level(lv);
    rng_t r;
    rng_seed(&r, 7);
    int hist[10] = { 0 };
    for (int i = 0; i < 100000; i++) hist[rng_range(&r, 0, 9)]++;
    for (int k = 0; k < 10; k++) CHECK(hist[k] > 9500 && hist[k] < 10500);

    /* formatting */
    char buf[16];
    problem_t p = { 7, 8, OP_MUL, 56 };
    quiz_format(&p, buf);
    CHECK(strcmp(buf, "7 \xC3\x97 8 =") == 0);
    p = (problem_t){ 84, 7, OP_DIV, 12 };
    quiz_format(&p, buf);
    CHECK(strcmp(buf, "84 \xC3\xB7 7 =") == 0);
    p = (problem_t){ 9, 3, OP_SUB, 6 };
    quiz_format(&p, buf);
    CHECK(strcmp(buf, "9 \xE2\x88\x92 3 =") == 0);
    quiz_format_time(83, buf);
    CHECK(strcmp(buf, "1:23") == 0);
    quiz_format_time(5, buf);
    CHECK(strcmp(buf, "0:05") == 0);
    text_u16(buf, 0);
    CHECK(strcmp(buf, "0") == 0);
    text_u16(buf, 65535);
    CHECK(strcmp(buf, "65535") == 0);

    /* answer entry */
    answer_t a;
    answer_clear(&a);
    CHECK_EQ(answer_value(&a), 0);
    CHECK_EQ(answer_pop(&a), 0);
    CHECK_EQ(answer_push(&a, 5), 1);
    CHECK_EQ(answer_push(&a, 6), 1);
    CHECK_EQ(answer_value(&a), 56);
    CHECK_EQ(answer_push(&a, 1), 1);
    CHECK_EQ(answer_push(&a, 2), 0);              /* fourth digit refused */
    CHECK(strcmp(a.digits, "561") == 0);
    CHECK_EQ(answer_pop(&a), 1);
    CHECK_EQ(answer_value(&a), 56);
    CHECK_EQ(answer_push(&a, 10), 0);             /* not a digit */

    /* a set: grading, streaks, time, end */
    quiz_set_t q;
    quiz_set_begin(&q, 1, 99, 1000);
    CHECK_EQ(q.index, 0);
    uint32_t t = 1000;
    for (int i = 0; i < QUIZ_SET_SIZE; i++) {
        uint16_t ans = (i == 3 || i == 4) ? (uint16_t)(q.cur.answer + 1) : q.cur.answer;
        t += 4000;
        CHECK_EQ(quiz_set_submit(&q, ans, t), (i == 3 || i == 4) ? 0 : 1);
    }
    CHECK(quiz_set_done(&q));
    CHECK_EQ(q.correct, 8);
    CHECK_EQ(q.best_streak, 5);
    CHECK_EQ(q.streak, 5);
    CHECK_EQ(quiz_set_seconds(&q), 40);
    CHECK_EQ(quiz_set_submit(&q, 0, t + 1), 0);   /* nothing after the end */
    CHECK_EQ(q.index, QUIZ_SET_SIZE);

    /* records */
    record_t none = { 0, 0, 0 }, r8 = { 1, 8, 60 }, r8fast = { 1, 8, 45 }, r9slow = { 1, 9, 300 };
    CHECK(record_better(&r8, &none));
    CHECK(record_better(&r8fast, &r8));
    CHECK(!record_better(&r8, &r8fast));
    CHECK(record_better(&r9slow, &r8fast));
    CHECK(!record_better(&r8, &r8));
    CHECK(!record_better(&none, &r8));

    /* LEDs */
    CHECK_EQ(leds_progress(0), 0x00);
    CHECK_EQ(leds_progress(5), 0x0F);
    CHECK_EQ(leds_progress(10), 0xFF);
    CHECK_EQ(leds_progress(1), 0x01);
    CHECK_EQ(leds_streak(1), 0x80);
    CHECK_EQ(leds_streak(3), 0xE0);
    CHECK_EQ(leds_streak(12), 0xFF);
    CHECK_EQ(leds_streak(0), 0x00);
}
