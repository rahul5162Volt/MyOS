/* The text editor without its screen: a 25 x 80 document, selection, clipboard and undo. */
#ifndef EDITOR_H
#define EDITOR_H

#include <stdint.h>

#include "keyboard.h"

#define EDITOR_MAX_LINES   25
#define EDITOR_MAX_COLUMNS 80
#define EDITOR_UNDO_DEPTH  4

typedef struct
{
    char text[EDITOR_MAX_COLUMNS];
    uint32_t length;
    int hard_break; /* Enter ended this line, so it joins the next one */
} editor_line_t;

/* Everything undo restores. */
typedef struct
{
    editor_line_t lines[EDITOR_MAX_LINES];
    uint32_t row;
    uint32_t column;           /* never past the line's length */
    uint32_t preferred_column; /* where up and down try to go */
} editor_document_t;

typedef struct
{
    editor_document_t items[EDITOR_UNDO_DEPTH];
    uint32_t count;
} editor_history_t;

/* All zeros is an empty editor. */
typedef struct
{
    editor_document_t document;

    int selecting; /* from the anchor to the cursor */
    uint32_t anchor_row;
    uint32_t anchor_column;

    editor_line_t clipboard[EDITOR_MAX_LINES];
    uint32_t clipboard_lines;

    editor_history_t undo;
    editor_history_t redo;
    editor_document_t before; /* the document as it was before the current edit */
    int typing;               /* typed characters share one undo step */
} editor_t;

/* Applies one key press. */
void editor_key(editor_t* editor, const key_event_t* key);

int editor_is_selected(const editor_t* editor, uint32_t row, uint32_t column);

#endif
