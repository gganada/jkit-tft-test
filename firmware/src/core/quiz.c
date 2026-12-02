#include <string.h>
#include "quiz.h"
#include "textutil.h"

/* ---------------- random numbers ---------------- */
void rng_seed(rng_t *r, uint32_t seed) { r->s = seed ? seed : 0x9E3779B9UL; }

uint32_t rng_next(rng_t *r)
{
    uint32_t x = r->s;
    x ^= x << 13;
    x ^= x >> 17;
    x ^= x << 5;
    r->s = x;
    return x;
}

uint16_t rng_range(rng_t *r, uint16_t lo, uint16_t hi)
{
    uint32_t span = (uint32_t)hi - lo + 1;
    /* rejection sampling: no modulo bias */
    uint32_t limit = 0xFFFFFFFFUL - (0xFFFFFFFFUL % span);
    uint32_t v;
    do { v = rng_next(r); } while (v >= limit);
    return (uint16_t)(lo + v % span);
}

/* ---------------- problems ---------------- */
static void make_once(rng_t *r, uint8_t level, problem_t *p)
{
    if (level == 0) {
        p->op = rng_range(r, 0, 1) ? OP_SUB : OP_ADD;
        p->a = (uint8_t)rng_range(r, 0, 9);
        p->b = (uint8_t)rng_range(r, 0, 9);
        if (p->op == OP_SUB && p->a < p->b) { uint8_t t = p->a; p->a = p->b; p->b = t; }
    } else if (level == 1) {
        p->op = OP_MUL;
        p->a = (uint8_t)rng_range(r, 2, 9);
        p->b = (uint8_t)rng_range(r, 1, 9);
    } else {
        p->op = (uint8_t)rng_range(r, OP_ADD, OP_DIV);
        switch (p->op) {
        case OP_ADD:
            p->a = (uint8_t)rng_range(r, 10, 99);
            p->b = (uint8_t)rng_range(r, 10, 99);
            break;
        case OP_SUB:
            p->a = (uint8_t)rng_range(r, 10, 99);
            p->b = (uint8_t)rng_range(r, 10, 99);
            if (p->a < p->b) { uint8_t t = p->a; p->a = p->b; p->b = t; }
            break;
        case OP_MUL:
            p->a = (uint8_t)rng_range(r, 10, 99);
            p->b = (uint8_t)rng_range(r, 2, 9);
            break;
        default: {                                   /* exact two-digit / one-digit */
            p->b = (uint8_t)rng_range(r, 2, 9);
            uint8_t qmin = (uint8_t)((10 + p->b - 1) / p->b), qmax = (uint8_t)(99 / p->b);
            p->a = (uint8_t)(p->b * rng_range(r, qmin, qmax));
            break;
        }
        }
    }
    switch (p->op) {
    case OP_ADD: p->answer = (uint16_t)(p->a + p->b); break;
    case OP_SUB: p->answer = (uint16_t)(p->a - p->b); break;
    case OP_MUL: p->answer = (uint16_t)(p->a * p->b); break;
    default:     p->answer = (uint16_t)(p->a / p->b); break;
    }
}

void quiz_make(rng_t *r, uint8_t level, const problem_t *prev, problem_t *p)
{
    do {
        make_once(r, level, p);
    } while (prev && p->a == prev->a && p->b == prev->b && p->op == prev->op);
}

uint8_t quiz_format(const problem_t *p, char *buf)
{
    static const char ops[4][4] = { "+", "\xE2\x88\x92", "\xC3\x97", "\xC3\xB7" };   /* + − × ÷ */
    char *s = text_u16(buf, p->a);
    *s++ = ' ';
    for (const char *o = ops[p->op]; *o; o++) *s++ = *o;
    *s++ = ' ';
    s = text_u16(s, p->b);
    *s++ = ' ';
    *s++ = '=';
    *s = 0;
    return (uint8_t)(s - buf);
}

/* ---------------- answer ---------------- */
void answer_clear(answer_t *a) { a->len = 0; a->digits[0] = 0; }

uint8_t answer_push(answer_t *a, uint8_t digit)
{
    if (a->len >= QUIZ_ANSWER_DIGITS || digit > 9) return 0;
    a->digits[a->len++] = (char)('0' + digit);
    a->digits[a->len] = 0;
    return 1;
}

uint8_t answer_pop(answer_t *a)
{
    if (!a->len) return 0;
    a->digits[--a->len] = 0;
    return 1;
}

uint16_t answer_value(const answer_t *a)
{
    uint16_t v = 0;
    for (uint8_t i = 0; i < a->len; i++) v = (uint16_t)(v * 10 + (a->digits[i] - '0'));
    return v;
}

/* ---------------- set ---------------- */
void quiz_set_begin(quiz_set_t *q, uint8_t level, uint32_t seed, uint32_t now)
{
    memset(q, 0, sizeof(*q));
    q->level = level < QUIZ_LEVELS ? level : 0;
    rng_seed(&q->rng, seed);
    quiz_make(&q->rng, q->level, 0, &q->cur);
    q->start_ms = now;
}

uint8_t quiz_set_submit(quiz_set_t *q, uint16_t answer, uint32_t now)
{
    if (quiz_set_done(q)) return 0;
    uint8_t ok = answer == q->cur.answer;
    q->index++;
    if (ok) {
        q->correct++;
        q->streak++;
        if (q->streak > q->best_streak) q->best_streak = q->streak;
    } else {
        q->streak = 0;
    }
    if (quiz_set_done(q)) {
        q->end_ms = now;
    } else {
        problem_t prev = q->cur;
        quiz_make(&q->rng, q->level, &prev, &q->cur);
    }
    return ok;
}

uint8_t quiz_set_done(const quiz_set_t *q) { return q->index >= QUIZ_SET_SIZE; }

uint16_t quiz_set_seconds(const quiz_set_t *q)
{
    uint32_t ms = (uint32_t)(q->end_ms - q->start_ms);
    uint32_t s = (ms + 500) / 1000;
    return s > 65535UL ? 65535U : (uint16_t)s;
}

/* ---------------- records ---------------- */
uint8_t record_better(const record_t *candidate, const record_t *best)
{
    if (!candidate->valid) return 0;
    if (!best->valid) return 1;
    if (candidate->score != best->score) return candidate->score > best->score;
    return candidate->seconds < best->seconds;
}

void quiz_format_time(uint16_t seconds, char *buf)
{
    char *s = text_u16(buf, (uint16_t)(seconds / 60));
    uint8_t ss = (uint8_t)(seconds % 60);
    *s++ = ':';
    *s++ = (char)('0' + ss / 10);
    *s++ = (char)('0' + ss % 10);
    *s = 0;
}

/* ---------------- LEDs ---------------- */
uint8_t leds_progress(uint8_t answered)
{
    if (answered > QUIZ_SET_SIZE) answered = QUIZ_SET_SIZE;
    uint8_t n = (uint8_t)((answered * 8 + QUIZ_SET_SIZE / 2) / QUIZ_SET_SIZE);
    return (uint8_t)((1u << n) - 1);
}

uint8_t leds_streak(uint8_t streak)
{
    if (streak > 8) streak = 8;
    return (uint8_t)(0xFF00u >> streak);
}
