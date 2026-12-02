/*
 * calc.h - calculator mode (proposal: 숫자와 + − × ÷ = 를 손글씨로 입력, '=' 입력 시
 * 연산자 우선순위대로 계산)
 *
 * The expression is kept as ASCII: digits and + - * /. Context for recognition:
 * only digits at the start and after an operator; after a digit also operators
 * and '='. A number has at most CALC_MAX_DIGITS digits, the expression at most
 * CALC_MAX_LEN characters.
 *
 * Evaluation is exact: rational numbers with int32 numerator/denominator,
 * x and / before + and -, left to right. Division by zero and results that do
 * not fit are errors. Display: integer, or up to 4 decimals (rounded).
 */
#ifndef CALC_H
#define CALC_H

#include <stdint.h>

#define CALC_MAX_LEN    20
#define CALC_MAX_DIGITS 6

typedef enum { CALC_EDIT, CALC_RESULT, CALC_ERROR } calc_state_t;
typedef enum { CALC_OK = 0, CALC_ERR_DIV0, CALC_ERR_RANGE, CALC_ERR_SYNTAX } calc_err_t;

typedef enum {
    CALC_ADDED,         /* character appended */
    CALC_EVALUATED,     /* '=' given: state is now RESULT or ERROR */
    CALC_REJECTED,      /* not allowed here (context or length) */
} calc_input_t;

typedef struct { int32_t num, den; } rat_t;    /* den > 0, reduced */

typedef struct {
    char    expr[CALC_MAX_LEN + 1];
    uint8_t len;
    uint8_t state;      /* calc_state_t */
    uint8_t err;        /* calc_err_t when state == CALC_ERROR */
    char    result[24]; /* formatted result (UTF-8) when state == CALC_RESULT */
} calc_t;

void         calc_clear(calc_t *c);
uint16_t     calc_mask(const calc_t *c);       /* classes allowed next (recog.h masks) */
calc_input_t calc_input(calc_t *c, char ch);   /* '0'-'9', '+', '-', '*', '/', '=' */
uint8_t      calc_backspace(calc_t *c);        /* removes the result or the last character */

/* expression for display: "12 + 3 × 4" (+ " = 24" when there is a result); buf >= 96 bytes */
void calc_display(const calc_t *c, char *buf);

calc_err_t calc_eval(const char *expr, rat_t *out);
void       calc_format(rat_t v, char *buf);    /* buf >= 24 bytes */

#endif
