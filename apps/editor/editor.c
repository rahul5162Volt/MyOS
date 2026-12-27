#include "editor.h"

#include "editor_document.h"
#include "lib/string.h"

/* Set 1 scancodes. */
enum
{
    CODE_BACKSPACE = 0x0E,
    CODE_TAB = 0x0F,
    CODE_Y = 0x15,
    CODE_ENTER = 0x1C,
    CODE_A = 0x1E,
    CODE_Z = 0x2C,
    CODE_X = 0x2D,
    CODE_C = 0x2E,
    CODE_V = 0x2F,
    CODE_HOME = 0x47,
    CODE_UP = 0x48,
    CODE_LEFT = 0x4B,
    CODE_RIGHT = 0x4D,
    CODE_END = 0x4F,
    CODE_DOWN = 0x50,
    CODE_DELETE = 0x53
};

#define TAB_WIDTH 4

typedef struct
{
    uint32_t start_row;
    uint32_t start_column;
    uint32_t end_row;
    uint32_t end_column;
} range_t;

/* The selected text in reading order. Returns 0 if nothing is selected. */
static int selection_range(const editor_t* editor, range_t* range)
{
    uint32_t row = editor->document.row;
    uint32_t column = editor->document.column;
    uint32_t anchor_row = editor->anchor_row;
    uint32_t anchor_column = editor->anchor_column;

    if (!editor->selecting || (row == anchor_row && column == anchor_column))
    {
        return 0;
    }

    if (anchor_row < row || (anchor_row == row && anchor_column < column))
    {
        *range = (range_t){anchor_row, anchor_column, row, column};
    }
    else
    {
        *range = (range_t){row, column, anchor_row, anchor_column};
    }

    return 1;
}

int editor_is_selected(const editor_t* editor, uint32_t row, uint32_t column)
{
    range_t range;

    if (!selection_range(editor, &range))
    {
        return 0;
    }

    int after_start =
        row > range.start_row || (row == range.start_row && column >= range.start_column);
    int before_end = row < range.end_row || (row == range.end_row && column < range.end_column);

    return after_start && before_end;
}

/* Returns 0 if the selection is there and removing it would make a line too long. */
static int delete_selection(editor_t* editor)
{
    range_t range;

    if (!selection_range(editor, &range))
    {
        return 1;
    }

    return editor_delete_range(&editor->document, range.start_row, range.start_column,
                               range.end_row, range.end_column);
}

static void start_selection(editor_t* editor)
{
    if (!editor->selecting)
    {
        editor->selecting = 1;
        editor->anchor_row = editor->document.row;
        editor->anchor_column = editor->document.column;
    }
}

static void move(editor_t* editor, editor_move_t* step, int extend)
{
    if (extend)
    {
        start_selection(editor);
    }
    else
    {
        editor->selecting = 0;
    }

    step(&editor->document);
}

static void copy(editor_t* editor)
{
    range_t range;

    if (!selection_range(editor, &range))
    {
        return;
    }

    editor->clipboard_lines = range.end_row - range.start_row + 1;

    for (uint32_t i = 0; i < editor->clipboard_lines; ++i)
    {
        const editor_line_t* line = &editor->document.lines[range.start_row + i];
        uint32_t from = i == 0 ? range.start_column : 0;
        uint32_t to = range.start_row + i == range.end_row ? range.end_column : line->length;

        editor->clipboard[i].length = to - from;
        memcpy(editor->clipboard[i].text, &line->text[from], to - from);
    }
}

static int paste(editor_t* editor)
{
    editor_document_t* document = &editor->document;

    if (!delete_selection(editor))
    {
        return 0;
    }

    /* The text after the cursor goes after the pasted text, so set it aside. */
    editor_line_t* line = &document->lines[document->row];
    editor_line_t tail = *line;
    uint32_t tail_start = document->column;

    line->length = tail_start;

    for (uint32_t i = 0; i < editor->clipboard_lines; ++i)
    {
        if (i > 0 && !editor_insert_newline(document))
        {
            return 0;
        }

        for (uint32_t j = 0; j < editor->clipboard[i].length; ++j)
        {
            if (!editor_insert_char(document, editor->clipboard[i].text[j]))
            {
                return 0;
            }
        }
    }

    uint32_t row = document->row;
    uint32_t column = document->column;

    for (uint32_t j = tail_start; j < tail.length; ++j)
    {
        if (!editor_insert_char(document, tail.text[j]))
        {
            return 0;
        }
    }

    editor_set_cursor(document, row, column);
    return 1;
}

static void push(editor_history_t* history, const editor_document_t* document)
{
    if (history->count == EDITOR_UNDO_DEPTH)
    {
        memmove(&history->items[0], &history->items[1],
                (EDITOR_UNDO_DEPTH - 1) * sizeof(history->items[0]));
        --history->count;
    }

    history->items[history->count++] = *document;
}

/* Undo and redo: take the newest document from one history, keeping ours in the other. */
static void restore(editor_t* editor, editor_history_t* from, editor_history_t* to)
{
    if (from->count > 0)
    {
        push(to, &editor->document);
        editor->document = from->items[--from->count];
        editor->selecting = 0;
    }
}

/*
 * Ends an edit that started with `before = document`. One that did not
 * fit is taken back whole; one that changed the text gets an undo step.
 */
static void finish_edit(editor_t* editor, int fitted, int new_step)
{
    if (!fitted)
    {
        editor->document = editor->before;
        return;
    }

    editor->selecting = 0;

    if (memcmp(editor->document.lines, editor->before.lines, sizeof(editor->before.lines)) != 0)
    {
        if (new_step)
        {
            push(&editor->undo, &editor->before);
        }

        editor->redo.count = 0;
    }
}

/* Keys that move the cursor. Returns 0 for any other key. */
static int move_key(editor_t* editor, uint8_t code, int shift, int ctrl)
{
    editor_move_t* step;

    switch (code)
    {
        case CODE_LEFT:
            step = ctrl ? editor_move_word_left : editor_move_left;
            break;
        case CODE_RIGHT:
            step = ctrl ? editor_move_word_right : editor_move_right;
            break;
        case CODE_UP:
            step = editor_move_up;
            break;
        case CODE_DOWN:
            step = editor_move_down;
            break;
        case CODE_HOME:
            step = ctrl && shift ? editor_move_text_start : editor_move_line_start;
            break;
        case CODE_END:
            step = ctrl && shift ? editor_move_text_end : editor_move_line_end;
            break;
        default:
            return 0;
    }

    move(editor, step, shift);
    return 1;
}

/* Ctrl shortcuts. Returns 0 for any other key. */
static int command_key(editor_t* editor, uint8_t code)
{
    switch (code)
    {
        case CODE_Z:
            restore(editor, &editor->undo, &editor->redo);
            break;
        case CODE_Y:
            restore(editor, &editor->redo, &editor->undo);
            break;
        case CODE_C:
            copy(editor);
            break;
        case CODE_X:
            copy(editor);
            editor->before = editor->document;
            finish_edit(editor, delete_selection(editor), 1);
            break;
        case CODE_V:
            if (editor->clipboard_lines > 0)
            {
                editor->before = editor->document;
                finish_edit(editor, paste(editor), 1);
            }
            break;
        case CODE_A:
            editor_move_text_start(&editor->document);
            editor->selecting = 0;
            start_selection(editor);
            editor_move_text_end(&editor->document);
            break;
        default:
            return 0;
    }

    return 1;
}

/* Enter, Tab, Backspace and Delete. Returns 0 for any other key. */
static int edit_key(editor_t* editor, uint8_t code, int ctrl)
{
    editor_document_t* document = &editor->document;
    range_t range;
    int selected = selection_range(editor, &range);
    int fitted = 1;

    if (code != CODE_ENTER && code != CODE_TAB && code != CODE_BACKSPACE && code != CODE_DELETE)
    {
        return 0;
    }

    editor->before = *document;

    if (code == CODE_ENTER)
    {
        fitted = delete_selection(editor) && editor_insert_newline(document);
    }
    else if (code == CODE_TAB)
    {
        fitted = delete_selection(editor);

        /* A nearly full line takes as many spaces as fit. */
        for (uint32_t i = 0; fitted && i < TAB_WIDTH; ++i)
        {
            editor_insert_char(document, ' ');
        }
    }
    else if (selected)
    {
        fitted = delete_selection(editor);
    }
    else if (code == CODE_BACKSPACE)
    {
        (ctrl ? editor_delete_word_backward : editor_delete_backward)(document);
    }
    else
    {
        (ctrl ? editor_delete_word_forward : editor_delete_forward)(document);
    }

    finish_edit(editor, fitted, 1);
    return 1;
}

static void type(editor_t* editor, char character)
{
    range_t range;
    int new_step = !editor->typing || selection_range(editor, &range);

    editor->before = editor->document;

    int fitted = delete_selection(editor) && editor_insert_char(&editor->document, character);

    finish_edit(editor, fitted, new_step);
    editor->typing = fitted;
}

void editor_key(editor_t* editor, const key_event_t* key)
{
    int shift = (key->flags & KEY_SHIFT) != 0;
    int ctrl = (key->flags & KEY_CTRL) != 0;

    if (move_key(editor, key->code, shift, ctrl) || (ctrl && command_key(editor, key->code)) ||
        edit_key(editor, key->code, ctrl))
    {
        editor->typing = 0;
    }
    else if (key->ascii != 0)
    {
        type(editor, key->ascii);
    }
}
