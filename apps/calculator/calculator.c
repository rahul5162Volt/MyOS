#include "calculator.h"

#include "calculator_eval.h"
#include "screen_kit.h"

#include "framebuffer.h"
#include "keyboard.h"

#define CALCULATOR_INPUT_LENGTH 46
#define CALCULATOR_HISTORY      8

static char calculator_input[CALCULATOR_INPUT_LENGTH + 1];
static uint32_t calculator_length;

static kit_line_t calculator_history[CALCULATOR_HISTORY];

static void calculator_set_input(const char* text)
{
    calculator_length = 0;

    while (text[calculator_length] != '\0' && calculator_length < CALCULATOR_INPUT_LENGTH)
    {
        calculator_input[calculator_length] = text[calculator_length];
        ++calculator_length;
    }

    calculator_input[calculator_length] = '\0';
}

static void calculator_draw_input(void)
{
    framebuffer_fill_rect(32, 96, 960, 56, KIT_BAR);
    kit_text(48, 108, 928, calculator_input, KIT_TEXT, KIT_BAR, 2);

    framebuffer_fill_rect((uint16_t)(48 + calculator_length * KIT_BIG_ADVANCE), 138, 16, 4,
                          KIT_ACCENT);
}

static void calculator_draw_history(void)
{
    for (uint32_t i = 0; i < CALCULATOR_HISTORY; ++i)
    {
        kit_text(48, (uint16_t)(188 + i * 56), 944, calculator_history[i].text,
                 i == 0 ? KIT_TEXT : KIT_DIM, KIT_BACKGROUND, 2);
    }
}

/* Evaluates the input. Returns 1 if the input is now the result. */
static int calculator_enter(void)
{
    int64_t result = 0;
    int64_t remainder = 0;
    calculator_status_t status;
    kit_line_t line;
    kit_line_t value;

    if (calculator_length == 0)
    {
        return 0;
    }

    status = calculator_evaluate(calculator_input, &result, &remainder);

    kit_line_clear(&line);
    kit_line_text(&line, calculator_input);

    if (status == CALCULATOR_OK)
    {
        kit_line_text(&line, " = ");
        kit_line_number(&line, result);

        if (remainder != 0)
        {
            kit_line_text(&line, " r ");
            kit_line_number(&line, remainder);
        }
    }
    else
    {
        kit_line_text(&line, status == CALCULATOR_DIVIDE_BY_ZERO ? " : can't divide by 0"
                             : status == CALCULATOR_TOO_LARGE    ? " : too large"
                                                                 : " : not a sum");
    }

    for (uint32_t i = CALCULATOR_HISTORY - 1; i > 0; --i)
    {
        calculator_history[i] = calculator_history[i - 1];
    }

    calculator_history[0] = line;

    if (status != CALCULATOR_OK)
    {
        return 0;
    }

    kit_line_clear(&value);
    kit_line_number(&value, result);
    calculator_set_input(value.text);
    return 1;
}

void calculator_run(void)
{
    /* After a result, a digit starts over and an operator carries on. */
    int fresh_result = 0;

    kit_frame("Calculator", "Enter result   C clear   Esc back");
    calculator_draw_input();
    calculator_draw_history();

    for (;;)
    {
        unsigned char key = kit_wait_key();
        char character;

        if (key == 0)
        {
            kit_draw_uptime();
            continue;
        }

        if (key == KIT_KEY_ESCAPE)
        {
            return;
        }

        character = keyboard_scancode_to_ascii(key);

        if (keyboard_is_enter(key) || character == '=')
        {
            fresh_result = calculator_enter();
            calculator_draw_history();
        }
        else if (keyboard_is_backspace(key))
        {
            if (calculator_length > 0)
            {
                calculator_input[--calculator_length] = '\0';
            }

            fresh_result = 0;
        }
        else if (character == 'c' || character == 'C')
        {
            calculator_set_input("");
            fresh_result = 0;
        }
        else if ((character >= '0' && character <= '9') || character == '+' || character == '-' ||
                 character == '*' || character == '/' || character == '(' || character == ')' ||
                 character == ' ')
        {
            if (fresh_result && character >= '0' && character <= '9')
            {
                calculator_set_input("");
            }

            fresh_result = 0;

            if (calculator_length < CALCULATOR_INPUT_LENGTH)
            {
                calculator_input[calculator_length++] = character;
                calculator_input[calculator_length] = '\0';
            }
        }

        calculator_draw_input();
    }
}
