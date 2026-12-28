#include "editor_selftest.h"

#include <stdint.h>

#include "editor.h"
#include "lib/string.h"

/*
 * Keys as text: letters type themselves, '\n' is Enter, '\t' is Tab and
 * '\b' is Backspace.
 */
static void type_keys(editor_t* editor, const char* text)
{
    for (; *text != '\0'; ++text)
    {
        key_event_t key = {0};

        if (*text == '\n')
        {
            key.code = 0x1C;
        }
        else if (*text == '\t')
        {
            key.code = 0x0F;
        }
        else if (*text == '\b')
        {
            key.code = 0x0E;
        }
        else
        {
            key.ascii = *text;
        }

        editor_key(editor, &key);
    }
}

static void press(editor_t* editor, uint8_t code, uint8_t flags, uint32_t times)
{
    key_event_t key = {.code = code, .flags = flags};

    while (times-- > 0)
    {
        editor_key(editor, &key);
    }
}

static int line_is(const editor_t* editor, uint32_t row, const char* text)
{
    const editor_line_t* line = &editor->document.lines[row];

    return line->length == strlen(text) && memcmp(line->text, text, line->length) == 0;
}

#define CODE_LEFT   0x4B
#define CODE_UP     0x48
#define CODE_HOME   0x47
#define CODE_DELETE 0x53
#define CODE_A      0x1E
#define CODE_C      0x2E
#define CODE_V      0x2F
#define CODE_Y      0x15
#define CODE_Z      0x2C

static int edits_lines(editor_t* editor)
{
    /* Enter in the middle of a line keeps its join to the next one. */
    type_keys(editor, "AB\nCD");
    press(editor, CODE_UP, 0, 1);
    press(editor, CODE_HOME, 0, 1);
    press(editor, 0x4D, 0, 1);
    type_keys(editor, "\n");

    if (!line_is(editor, 0, "A") || !line_is(editor, 1, "B") || !line_is(editor, 2, "CD") ||
        !editor->document.lines[1].hard_break)
    {
        return 0;
    }

    /* Joining moves the lines below up, from either side. */
    type_keys(editor, "\b");
    press(editor, CODE_DELETE, 0, 2);

    if (!line_is(editor, 0, "ACD") || !line_is(editor, 1, ""))
    {
        return 0;
    }

    /* Undo takes back the last step, redo puts it back. */
    press(editor, CODE_Z, KEY_CTRL, 1);

    if (!line_is(editor, 0, "A") || !line_is(editor, 1, "CD"))
    {
        return 0;
    }

    press(editor, CODE_Y, KEY_CTRL, 1);
    return line_is(editor, 0, "ACD");
}

static int keeps_the_last_line(editor_t* editor)
{
    for (uint32_t i = 0; i < EDITOR_MAX_LINES - 1; ++i)
    {
        type_keys(editor, "x\n");
    }

    type_keys(editor, "end");
    press(editor, CODE_UP, 0, 5);
    type_keys(editor, "\n");

    return line_is(editor, EDITOR_MAX_LINES - 1, "end") &&
           editor->document.row == EDITOR_MAX_LINES - 6;
}

static int replaces_selection(editor_t* editor)
{
    type_keys(editor, "one two");
    press(editor, CODE_LEFT, KEY_SHIFT, 3);
    press(editor, CODE_C, KEY_CTRL, 1);
    press(editor, CODE_HOME, 0, 1);
    press(editor, 0x4D, KEY_SHIFT, 3);
    press(editor, CODE_V, KEY_CTRL, 1);

    if (!line_is(editor, 0, "two two"))
    {
        return 0;
    }

    press(editor, CODE_A, KEY_CTRL, 1);
    type_keys(editor, "\t");

    return line_is(editor, 0, "    ");
}

static int refuses_what_does_not_fit(editor_t* editor)
{
    for (uint32_t i = 0; i < 50; ++i)
    {
        type_keys(editor, "y");
    }

    press(editor, CODE_A, KEY_CTRL, 1);
    press(editor, CODE_C, KEY_CTRL, 1);
    press(editor, CODE_LEFT, 0, 1);
    press(editor, CODE_V, KEY_CTRL, 1);

    return editor->document.lines[0].length == 50 && editor->undo.count == 1;
}

/* Each case gets an empty editor. */
static int run(int (*test)(editor_t* editor))
{
    static editor_t editor;

    memset(&editor, 0, sizeof(editor));

    return test(&editor);
}

int editor_selftest(const char* name)
{
    int passed = 0;

    if (strcmp(name, "lines") == 0)
    {
        passed = run(edits_lines) && run(keeps_the_last_line);
    }
    else if (strcmp(name, "selection") == 0)
    {
        passed = run(replaces_selection) && run(refuses_what_does_not_fit);
    }

    return passed ? 0 : 1;
}
