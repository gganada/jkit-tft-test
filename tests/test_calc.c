#include <string.h>
#include "test.h"
#include "calc.h"
#include "recog.h"

static const char *eval_str(const char *expr)
{
    static char buf[32];
    rat_t v;
    calc_err_t e = calc_eval(expr, &v);
    if (e == CALC_ERR_DIV0) return "DIV0";
    if (e == CALC_ERR_RANGE) return "RANGE";
    if (e == CALC_ERR_SYNTAX) return "SYNTAX";
    calc_format(v, buf);
    return buf;
}

static calc_input_t type(calc_t *c, const char *s)
{
    calc_input_t r = CALC_ADDED;
    while (*s) r = calc_input(c, *s++);
    return r;
}

SUITE(calc)
{
    /* precedence, associativity, exact rationals */
    CHECK(strcmp(eval_str("12+3*4"), "24") == 0);
    CHECK(strcmp(eval_str("1-2-3"), "\xE2\x88\x92" "4") == 0);
    CHECK(strcmp(eval_str("8/2/2"), "2") == 0);
    CHECK(strcmp(eval_str("2+3*4-6/2"), "11") == 0);
    CHECK(strcmp(eval_str("7/2"), "3.5") == 0);
    CHECK(strcmp(eval_str("10/3"), "3.3333") == 0);
    CHECK(strcmp(eval_str("2/3"), "0.6667") == 0);          /* rounded */
    CHECK(strcmp(eval_str("1/3*3"), "1") == 0);             /* exact, not 0.9999 */
    CHECK(strcmp(eval_str("1/8"), "0.125") == 0);
    CHECK(strcmp(eval_str("1-1/3"), "0.6667") == 0);
    CHECK(strcmp(eval_str("1/3-1"), "\xE2\x88\x92" "0.6667") == 0);
    CHECK(strcmp(eval_str("1/100000"), "0") == 0);          /* rounds to zero: no minus sign */
    CHECK(strcmp(eval_str("0"), "0") == 0);
    CHECK(strcmp(eval_str("007+1"), "8") == 0);
    CHECK(strcmp(eval_str("5/0"), "DIV0") == 0);
    CHECK(strcmp(eval_str("5/(1)"), "SYNTAX") == 0);
    CHECK(strcmp(eval_str("5+"), "SYNTAX") == 0);
    CHECK(strcmp(eval_str("999999*999999"), "RANGE") == 0);
    CHECK(strcmp(eval_str("99999*9999"), "999890001") == 0);
    CHECK(strcmp(eval_str("999999*999999/999999"), "RANGE") == 0);   /* left to right overflows first */

    calc_t c;
    char disp[96];
    calc_clear(&c);

    /* context: digits only at the start */
    CHECK_EQ(calc_mask(&c), MASK_DIGITS);
    CHECK_EQ(calc_input(&c, '+'), CALC_REJECTED);
    CHECK_EQ(calc_input(&c, '='), CALC_REJECTED);
    CHECK_EQ(calc_input(&c, '1'), CALC_ADDED);
    CHECK_EQ(calc_mask(&c), MASK_ALL);
    CHECK_EQ(calc_input(&c, '*'), CALC_ADDED);
    /* after an operator: digits only */
    CHECK_EQ(calc_mask(&c), MASK_DIGITS);
    CHECK_EQ(calc_input(&c, '-'), CALC_REJECTED);
    type(&c, "12-3/4");
    calc_display(&c, disp);
    CHECK(strcmp(disp, "1 \xC3\x97 12 \xE2\x88\x92 3 \xC3\xB7 4") == 0);
    CHECK_EQ(calc_input(&c, '='), CALC_EVALUATED);
    CHECK_EQ(c.state, CALC_RESULT);
    CHECK(strcmp(c.result, "11.25") == 0);
    calc_display(&c, disp);
    CHECK(strcmp(disp, "1 \xC3\x97 12 \xE2\x88\x92 3 \xC3\xB7 4 = 11.25") == 0);

    /* after a result: an operator is refused, a digit starts a new expression */
    CHECK_EQ(calc_mask(&c), MASK_DIGITS);
    CHECK_EQ(calc_input(&c, '+'), CALC_REJECTED);
    CHECK_EQ(calc_input(&c, '9'), CALC_ADDED);
    CHECK(strcmp(c.expr, "9") == 0);
    CHECK_EQ(c.state, CALC_EDIT);

    /* backspace: result first, then characters */
    type(&c, "/0=");
    CHECK_EQ(c.state, CALC_ERROR);
    CHECK_EQ(c.err, CALC_ERR_DIV0);
    calc_display(&c, disp);
    CHECK(strcmp(disp, "9 \xC3\xB7 0 =") == 0);
    CHECK_EQ(calc_backspace(&c), 1);
    CHECK_EQ(c.state, CALC_EDIT);
    CHECK(strcmp(c.expr, "9/0") == 0);
    CHECK_EQ(calc_backspace(&c), 1);
    CHECK_EQ(calc_backspace(&c), 1);
    CHECK_EQ(calc_backspace(&c), 1);
    CHECK_EQ(calc_backspace(&c), 0);
    CHECK_EQ(c.len, 0);

    /* a number has at most 6 digits */
    calc_clear(&c);
    type(&c, "123456");
    CHECK_EQ(calc_mask(&c) & MASK_DIGITS, 0);
    CHECK_EQ(calc_input(&c, '7'), CALC_REJECTED);
    CHECK_EQ(calc_input(&c, '+'), CALC_ADDED);
    CHECK_EQ(calc_mask(&c), MASK_DIGITS);

    /* the expression is at most CALC_MAX_LEN characters and never ends on an operator */
    calc_clear(&c);
    type(&c, "1+2+3+4+5+6+7+8+9+");   /* 18 chars */
    CHECK_EQ(c.len, 18);
    CHECK_EQ(calc_input(&c, '1'), CALC_ADDED);              /* 19 */
    CHECK_EQ(calc_mask(&c) & MASK_OPERATORS, 0);            /* no room for a digit after an operator */
    CHECK_EQ(calc_input(&c, '0'), CALC_ADDED);              /* 20 */
    CHECK_EQ(calc_mask(&c), MASK_EQUALS);
    CHECK_EQ(calc_input(&c, '1'), CALC_REJECTED);
    CHECK_EQ(calc_input(&c, '='), CALC_EVALUATED);
    CHECK(strcmp(c.result, "55") == 0);
}
