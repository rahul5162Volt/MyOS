#include "calculator_eval.h"

/* How deeply parentheses and signs may nest (the stack is small). */
#define CALCULATOR_MAX_DEPTH 32

typedef struct
{
    const char* text;
    int64_t remainder;
    calculator_status_t status;
    uint32_t depth;
} parser_t;

static int64_t parse_sum(parser_t* parser);

static char peek(parser_t* parser)
{
    while (*parser->text == ' ')
    {
        ++parser->text;
    }

    return *parser->text;
}

static void fail(parser_t* parser, calculator_status_t status)
{
    if (parser->status == CALCULATOR_OK)
    {
        parser->status = status;
    }
}

static int64_t parse_value(parser_t* parser)
{
    int64_t value = 0;
    char next = peek(parser);

    if (++parser->depth > CALCULATOR_MAX_DEPTH)
    {
        fail(parser, CALCULATOR_BAD_EXPRESSION);
    }
    else if (next == '-')
    {
        ++parser->text;

        if (__builtin_sub_overflow((int64_t)0, parse_value(parser), &value))
        {
            fail(parser, CALCULATOR_TOO_LARGE);
        }
    }
    else if (next == '(')
    {
        ++parser->text;
        value = parse_sum(parser);

        if (peek(parser) == ')')
        {
            ++parser->text;
        }
        else
        {
            fail(parser, CALCULATOR_BAD_EXPRESSION);
        }
    }
    else if (next >= '0' && next <= '9')
    {
        while (*parser->text >= '0' && *parser->text <= '9')
        {
            if (__builtin_mul_overflow(value, (int64_t)10, &value) ||
                __builtin_add_overflow(value,
                    (int64_t)(*parser->text - '0'), &value))
            {
                fail(parser, CALCULATOR_TOO_LARGE);
            }

            ++parser->text;
        }
    }
    else
    {
        fail(parser, CALCULATOR_BAD_EXPRESSION);
    }

    --parser->depth;
    return value;
}

static int64_t parse_product(parser_t* parser)
{
    int64_t value = parse_value(parser);

    while (parser->status == CALCULATOR_OK &&
           (peek(parser) == '*' || peek(parser) == '/'))
    {
        char operation = *parser->text++;
        int64_t right = parse_value(parser);

        if (operation == '*')
        {
            if (__builtin_mul_overflow(value, right, &value))
            {
                fail(parser, CALCULATOR_TOO_LARGE);
            }
        }
        else if (right == 0)
        {
            fail(parser, CALCULATOR_DIVIDE_BY_ZERO);
        }
        else if (right == -1 && value == INT64_MIN)
        {
            fail(parser, CALCULATOR_TOO_LARGE);
        }
        else
        {
            parser->remainder = value % right;
            value /= right;
        }
    }

    return value;
}

static int64_t parse_sum(parser_t* parser)
{
    int64_t value = parse_product(parser);

    while (parser->status == CALCULATOR_OK &&
           (peek(parser) == '+' || peek(parser) == '-'))
    {
        char operation = *parser->text++;
        int64_t right = parse_product(parser);

        if (operation == '+'
                ? __builtin_add_overflow(value, right, &value)
                : __builtin_sub_overflow(value, right, &value))
        {
            fail(parser, CALCULATOR_TOO_LARGE);
        }
    }

    return value;
}

calculator_status_t calculator_evaluate(const char* text, int64_t* result,
                                        int64_t* remainder)
{
    parser_t parser = { text, 0, CALCULATOR_OK, 0 };
    int64_t value = parse_sum(&parser);

    if (peek(&parser) != '\0')
    {
        fail(&parser, CALCULATOR_BAD_EXPRESSION);
    }

    if (parser.status == CALCULATOR_OK)
    {
        *result = value;
        *remainder = parser.remainder;
    }

    return parser.status;
}
