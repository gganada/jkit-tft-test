/*
 * quiz.h - problem solving mode rules (proposal: 문제 출제, 채점, 기록)
 *
 * Levels
 *   0  one-digit addition and subtraction (results never negative)
 *   1  multiplication table, 2..9 x 1..9
 *   2  two-digit arithmetic: a+b and a-b with two-digit numbers (a >= b),
 *      two-digit x one-digit, two-digit / one-digit with an exact quotient
 * A set has QUIZ_SET_SIZE problems; answers have at most three digits (99 x 9 = 891).
 * The same problem never comes twice in a row.
 *
 * Records per level: higher score wins, equal score -> shorter time wins.
 * LEDs: progress bar while solving; the number of consecutive correct answers
 * is shown briefly after each correct answer.
 */
#ifndef QUIZ_H
#define QUIZ_H

#include <stdint.h>

#define QUIZ_LEVELS        3
#define QUIZ_SET_SIZE      10
#define QUIZ_ANSWER_DIGITS 3

typedef enum { OP_ADD, OP_SUB, OP_MUL, OP_DIV } quiz_op_t;

typedef struct {
    uint8_t  a, b;
    uint8_t  op;
    uint16_t answer;
} problem_t;

/* xorshift32 */
typedef struct { uint32_t s; } rng_t;
void     rng_seed(rng_t *r, uint32_t seed);
uint32_t rng_next(rng_t *r);
uint16_t rng_range(rng_t *r, uint16_t lo, uint16_t hi);      /* inclusive */

void    quiz_make(rng_t *r, uint8_t level, const problem_t *prev, problem_t *p);
/* "7 × 8 =" (UTF-8); buf needs 16 bytes */
uint8_t quiz_format(const problem_t *p, char *buf);

/* answer being written: up to QUIZ_ANSWER_DIGITS digits */
typedef struct {
    char    digits[QUIZ_ANSWER_DIGITS + 1];
    uint8_t len;
} answer_t;

void     answer_clear(answer_t *a);
uint8_t  answer_push(answer_t *a, uint8_t digit);   /* 0 if already full */
uint8_t  answer_pop(answer_t *a);                   /* 0 if empty */
uint16_t answer_value(const answer_t *a);

/* one set of problems */
typedef struct {
    uint8_t   level;
    uint8_t   index;            /* problems answered so far */
    uint8_t   correct;
    uint8_t   streak, best_streak;
    problem_t cur;
    uint32_t  start_ms, end_ms;
    rng_t     rng;
} quiz_set_t;

void    quiz_set_begin(quiz_set_t *q, uint8_t level, uint32_t seed, uint32_t now);
/* grades the current problem; returns 1 if correct. Moves to the next problem
 * unless the set is finished (then end_ms is set). */
uint8_t quiz_set_submit(quiz_set_t *q, uint16_t answer, uint32_t now);
uint8_t quiz_set_done(const quiz_set_t *q);
uint16_t quiz_set_seconds(const quiz_set_t *q);

/* records */
typedef struct {
    uint8_t  valid;
    uint8_t  score;
    uint16_t seconds;
} record_t;

uint8_t record_better(const record_t *candidate, const record_t *best);

/* "m:ss" (minutes not limited); buf needs 8 bytes */
void quiz_format_time(uint16_t seconds, char *buf);

/* LEDs (bit i = LED i+1) */
uint8_t leds_progress(uint8_t answered);            /* 0..10 -> 0..8 LEDs from LED1 */
uint8_t leds_streak(uint8_t streak);                /* 1..8 LEDs from LED8 */

#endif
