#include <string.h>
#include "calc.h"
#include "recog.h"

#define MINUS_UTF8 "\xE2\x88\x92"
#define TIMES_UTF8 "\xC3\x97"
#define DIV_UTF8   "\xC3\xB7"

static uint8_t is_op(char ch) { return ch == '+' || ch == '-' || ch == '*' || ch == '/'; }
static uint8_t is_digit(char ch) { return ch >= '0' && ch <= '9'; }

/* ---------------- rational arithmetic ---------------- */
static int64_t gcd64(int64_t a, int64_t b)
{
    if (a < 0) a = -a;
    if (b < 0) b = -b;
    while (b) { int64_t t = a % b; a = b; b = t; }
    return a ? a : 1;
}

static calc_err_t make(int64_t n, int64_t d, rat_t *out)
{
    if (d == 0) return CALC_ERR_DIV0;
    if (d < 0) { n = -n; d = -d; }
    int64_t g = gcd64(n, d);
    n /= g;
    d /= g;
    if (n > INT32_MAX || n < -INT32_MAX || d > INT32_MAX) return CALC_ERR_RANGE;
    out->num = (int32_t)n;
    out->den = (int32_t)d;
    return CALC_OK;
}

static calc_err_t apply(rat_t a, char op, rat_t b, rat_t *out)
{
    switch (op) {
    case '+': return make((int64_t)a.num * b.den + (int64_t)b.num * a.den, (int64_t)a.den * b.den, out);
    case '-': return make((int64_t)a.num * b.den - (int64_t)b.num * a.den, (int64_t)a.den * b.den, out);
    case '*': return make((int64_t)a.num * b.num, (int64_t)a.den * b.den, out);
    default:
        if (b.num == 0) return CALC_ERR_DIV0;
        return make((int64_t)a.num * b.den, (int64_t)a.den * b.num, out);
    }
}

/* reads an unsigned number at *p */
static uint8_t number(const char **p, rat_t *v)
{
    int32_t n = 0;
    uint8_t digits = 0;
    while (is_digit(**p)) {
        if (++digits > 9) return 0;
        n = n * 10 + (**p - '0');
        (*p)++;
    }
    if (!digits) return 0;
    v->num = n;
    v->den = 1;
    return 1;
}

calc_err_t calc_eval(const char *expr, rat_t *out)
{
    const char *p = expr;
    rat_t sum = { 0, 1 }, term, v;
    char add_op = '+';
    calc_err_t e;

    if (!number(&p, &term)) return CALC_ERR_SYNTAX;
    for (;;) {
        char op = *p;
        if (op == '*' || op == '/') {            /* x and / bind to the current term */
            p++;
            if (!number(&p, &v)) return CALC_ERR_SYNTAX;
            if ((e = apply(term, op, v, &term)) != CALC_OK) return e;
            continue;
        }
        if ((e = apply(sum, add_op, term, &sum)) != CALC_OK) return e;
        if (op == 0) break;
        if (op != '+' && op != '-') return CALC_ERR_SYNTAX;
        add_op = op;
        p++;
        if (!number(&p, &term)) return CALC_ERR_SYNTAX;
    }
    *out = sum;
    return CALC_OK;
}

static char *put_u32(char *s, uint32_t v)
{
    char t[11];
    uint8_t n = 0;
    do { t[n++] = (char)('0' + v % 10); v /= 10; } while (v);
    while (n) *s++ = t[--n];
    *s = 0;
    return s;
}

void calc_format(rat_t v, char *buf)
{
    char *s = buf;
    int64_t n = v.num, d = v.den;
    uint8_t neg = n < 0;
    if (neg) n = -n;
    /* round to 4 decimals, half away from zero */
    int64_t scaled = (n * 10000 * 2 + d) / (2 * d);
    if (scaled == 0) neg = 0;
    if (neg) { memcpy(s, MINUS_UTF8, 3); s += 3; }
    s = put_u32(s, (uint32_t)(scaled / 10000));
    uint16_t frac = (uint16_t)(scaled % 10000);
    if (frac) {
        char f[5] = { (char)('0' + frac / 1000), (char)('0' + frac / 100 % 10),
                      (char)('0' + frac / 10 % 10), (char)('0' + frac % 10), 0 };
        int8_t k = 3;
        while (k >= 0 && f[k] == '0') f[k--] = 0;
        *s++ = '.';
        strcpy(s, f);
    }
}

/* ---------------- editing ---------------- */
void calc_clear(calc_t *c)
{
    memset(c, 0, sizeof(*c));
    c->state = CALC_EDIT;
}

static uint8_t current_number_digits(const calc_t *c)
{
    uint8_t n = 0;
    for (int8_t i = (int8_t)(c->len - 1); i >= 0 && is_digit(c->expr[i]); i--) n++;
    return n;
}

uint16_t calc_mask(const calc_t *c)
{
    if (c->state != CALC_EDIT || c->len == 0) return MASK_DIGITS;
    char last = c->expr[c->len - 1];
    if (is_op(last)) return c->len < CALC_MAX_LEN ? MASK_DIGITS : 0;
    uint16_t m = MASK_EQUALS;
    if (c->len < CALC_MAX_LEN - 1) m |= MASK_OPERATORS;        /* room for a digit after it */
    if (c->len < CALC_MAX_LEN && current_number_digits(c) < CALC_MAX_DIGITS) m |= MASK_DIGITS;
    return m;
}

static uint8_t allowed(const calc_t *c, char ch)
{
    uint16_t m = calc_mask(c);
    if (is_digit(ch)) return (m & MASK_DIGITS) != 0;
    if (is_op(ch)) return (m & MASK_OPERATORS) != 0;
    if (ch == '=') return (m & MASK_EQUALS) != 0;
    return 0;
}

calc_input_t calc_input(calc_t *c, char ch)
{
    if (c->state != CALC_EDIT) {
        if (!is_digit(ch)) return CALC_REJECTED;
        calc_clear(c);                                      /* a digit starts a new expression */
    }
    if (!allowed(c, ch)) return CALC_REJECTED;
    if (ch == '=') {
        rat_t v;
        calc_err_t e = calc_eval(c->expr, &v);
        if (e == CALC_OK) {
            calc_format(v, c->result);
            c->state = CALC_RESULT;
        } else {
            c->err = (uint8_t)e;
            c->state = CALC_ERROR;
        }
        return CALC_EVALUATED;
    }
    c->expr[c->len++] = ch;
    c->expr[c->len] = 0;
    return CALC_ADDED;
}

uint8_t calc_backspace(calc_t *c)
{
    if (c->state != CALC_EDIT) {
        c->state = CALC_EDIT;                               /* back to the expression */
        c->result[0] = 0;
        c->err = CALC_OK;
        return 1;
    }
    if (!c->len) return 0;
    c->expr[--c->len] = 0;
    return 1;
}

void calc_display(const calc_t *c, char *buf)
{
    char *s = buf;
    for (uint8_t i = 0; i < c->len; i++) {
        char ch = c->expr[i];
        if (is_op(ch)) {
            const char *u = ch == '+' ? "+" : ch == '-' ? MINUS_UTF8 : ch == '*' ? TIMES_UTF8 : DIV_UTF8;
            *s++ = ' ';
            while (*u) *s++ = *u++;
            *s++ = ' ';
        } else {
            *s++ = ch;
        }
    }
    if (c->state != CALC_EDIT) {
        *s++ = ' ';
        *s++ = '=';
        if (c->state == CALC_RESULT) {
            *s++ = ' ';
            strcpy(s, c->result);
            s += strlen(c->result);
        }
    }
    *s = 0;
}
