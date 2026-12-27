#include "editor_document.h"

#include "lib/string.h"

static editor_line_t* current_line(editor_document_t* document)
{
    return &document->lines[document->row];
}

void editor_set_cursor(editor_document_t* document, uint32_t row, uint32_t column)
{
    document->row = row;
    document->column = column;
    document->preferred_column = column;
}

void editor_move_left(editor_document_t* document)
{
    if (document->column > 0)
    {
        editor_set_cursor(document, document->row, document->column - 1);
    }
    else if (document->row > 0 && document->lines[document->row - 1].hard_break)
    {
        editor_set_cursor(document, document->row - 1, document->lines[document->row - 1].length);
    }
}

void editor_move_right(editor_document_t* document)
{
    if (document->column < current_line(document)->length)
    {
        editor_set_cursor(document, document->row, document->column + 1);
    }
    else if (document->row < EDITOR_MAX_LINES - 1 && current_line(document)->hard_break)
    {
        editor_set_cursor(document, document->row + 1, 0);
    }
}

static void move_to_row(editor_document_t* document, uint32_t row)
{
    uint32_t length = document->lines[row].length;

    document->row = row;
    document->column = document->preferred_column < length ? document->preferred_column : length;
}

void editor_move_up(editor_document_t* document)
{
    if (document->row > 0)
    {
        move_to_row(document, document->row - 1);
    }
}

void editor_move_down(editor_document_t* document)
{
    if (document->row < EDITOR_MAX_LINES - 1)
    {
        move_to_row(document, document->row + 1);
    }
}

/* The column where the word before `column` starts. */
static uint32_t word_start(const editor_line_t* line, uint32_t column)
{
    while (column > 0 && line->text[column - 1] == ' ')
    {
        --column;
    }

    while (column > 0 && line->text[column - 1] != ' ')
    {
        --column;
    }

    return column;
}

void editor_move_word_left(editor_document_t* document)
{
    if (document->column == 0)
    {
        if (document->row == 0)
        {
            return;
        }

        --document->row;
        document->column = current_line(document)->length;
    }

    editor_set_cursor(document, document->row,
                      word_start(current_line(document), document->column));
}

void editor_move_word_right(editor_document_t* document)
{
    const editor_line_t* line = current_line(document);
    uint32_t column = document->column;

    while (column < line->length && line->text[column] != ' ')
    {
        ++column;
    }

    while (column < line->length && line->text[column] == ' ')
    {
        ++column;
    }

    if (column == line->length && line->hard_break && document->row < EDITOR_MAX_LINES - 1)
    {
        editor_set_cursor(document, document->row + 1, 0);
    }
    else
    {
        editor_set_cursor(document, document->row, column);
    }
}

void editor_move_line_start(editor_document_t* document)
{
    editor_set_cursor(document, document->row, 0);
}

void editor_move_line_end(editor_document_t* document)
{
    editor_set_cursor(document, document->row, current_line(document)->length);
}

void editor_move_text_start(editor_document_t* document)
{
    editor_set_cursor(document, 0, 0);
}

void editor_move_text_end(editor_document_t* document)
{
    uint32_t row = EDITOR_MAX_LINES - 1;

    while (row > 0 && document->lines[row].length == 0 && !document->lines[row - 1].hard_break)
    {
        --row;
    }

    editor_set_cursor(document, row, document->lines[row].length);
}

int editor_insert_char(editor_document_t* document, char character)
{
    editor_line_t* line = current_line(document);

    if (line->length >= EDITOR_MAX_COLUMNS)
    {
        return 0;
    }

    memmove(&line->text[document->column + 1], &line->text[document->column],
            line->length - document->column);
    line->text[document->column] = character;
    ++line->length;

    editor_set_cursor(document, document->row, document->column + 1);
    return 1;
}

int editor_insert_newline(editor_document_t* document)
{
    const editor_line_t* last = &document->lines[EDITOR_MAX_LINES - 1];

    /* The last line falls off the end, so it has to be unused. */
    if (document->row >= EDITOR_MAX_LINES - 1 || last->length > 0 || (last - 1)->hard_break)
    {
        return 0;
    }

    editor_line_t* line = current_line(document);
    editor_line_t* next = line + 1;

    memmove(next + 1, next, (EDITOR_MAX_LINES - document->row - 2) * sizeof(*next));

    next->length = line->length - document->column;
    memcpy(next->text, &line->text[document->column], next->length);
    next->hard_break = line->hard_break;

    line->length = document->column;
    line->hard_break = 1;

    editor_set_cursor(document, document->row + 1, 0);
    return 1;
}

int editor_delete_range(editor_document_t* document, uint32_t start_row, uint32_t start_column,
                        uint32_t end_row, uint32_t end_column)
{
    editor_line_t* first = &document->lines[start_row];
    const editor_line_t* last = &document->lines[end_row];
    uint32_t tail = last->length - end_column;

    if (start_column + tail > EDITOR_MAX_COLUMNS)
    {
        return 0;
    }

    /* memmove: both ends may be the same line. */
    memmove(&first->text[start_column], &last->text[end_column], tail);
    first->length = start_column + tail;
    first->hard_break = last->hard_break;

    uint32_t removed = end_row - start_row;

    if (removed > 0)
    {
        memmove(first + 1, first + 1 + removed, (EDITOR_MAX_LINES - 1 - end_row) * sizeof(*first));
        memset(&document->lines[EDITOR_MAX_LINES - removed], 0, removed * sizeof(*first));
    }

    editor_set_cursor(document, start_row, start_column);
    return 1;
}

void editor_delete_backward(editor_document_t* document)
{
    uint32_t row = document->row;
    uint32_t column = document->column;

    if (column > 0)
    {
        editor_delete_range(document, row, column - 1, row, column);
    }
    else if (row > 0 && document->lines[row - 1].hard_break)
    {
        editor_delete_range(document, row - 1, document->lines[row - 1].length, row, 0);
    }
}

void editor_delete_forward(editor_document_t* document)
{
    uint32_t row = document->row;
    uint32_t column = document->column;

    if (column < current_line(document)->length)
    {
        editor_delete_range(document, row, column, row, column + 1);
    }
    else if (row < EDITOR_MAX_LINES - 1 && current_line(document)->hard_break)
    {
        editor_delete_range(document, row, column, row + 1, 0);
    }
}

void editor_delete_word_backward(editor_document_t* document)
{
    editor_delete_range(document, document->row,
                        word_start(current_line(document), document->column), document->row,
                        document->column);
}

void editor_delete_word_forward(editor_document_t* document)
{
    const editor_line_t* line = current_line(document);
    uint32_t end = document->column;

    while (end < line->length && line->text[end] == ' ')
    {
        ++end;
    }

    while (end < line->length && line->text[end] != ' ')
    {
        ++end;
    }

    editor_delete_range(document, document->row, document->column, document->row, end);
}
