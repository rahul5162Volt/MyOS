#ifndef CALCULATOR_EVAL_H
#define CALCULATOR_EVAL_H

#include <stdint.h>

/*
 * Whole-number arithmetic: + - * /, parentheses and a leading minus,
 * with the usual precedence, in 64 bits. Division drops the fraction
 * and reports the remainder of the last division done.
 */

typedef enum
{
    CALCULATOR_OK,
    CALCULATOR_BAD_EXPRESSION,
    CALCULATOR_DIVIDE_BY_ZERO,
    CALCULATOR_TOO_LARGE
} calculator_status_t;

calculator_status_t calculator_evaluate(const char* text, int64_t* result,
                                        int64_t* remainder);

#endif
