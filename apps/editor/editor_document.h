/* Text and cursor operations. Those that return int return 0 when the result would not fit. */
#ifndef EDITOR_DOCUMENT_H
#define EDITOR_DOCUMENT_H

#include "editor.h"

typedef void editor_move_t(editor_document_t* document);

editor_move_t editor_move_left;
editor_move_t editor_move_right;
editor_move_t editor_move_up;
editor_move_t editor_move_down;
editor_move_t editor_move_word_left;
editor_move_t editor_move_word_right;
editor_move_t editor_move_line_start;
editor_move_t editor_move_line_end;
editor_move_t editor_move_text_start;
editor_move_t editor_move_text_end;

void editor_set_cursor(editor_document_t* document, uint32_t row, uint32_t column);

int editor_insert_char(editor_document_t* document, char character);
int editor_insert_newline(editor_document_t* document);

/* Removes the text from the first position up to, not including, the second. */
int editor_delete_range(editor_document_t* document, uint32_t start_row, uint32_t start_column,
                        uint32_t end_row, uint32_t end_column);

void editor_delete_backward(editor_document_t* document);
void editor_delete_forward(editor_document_t* document);
void editor_delete_word_backward(editor_document_t* document);
void editor_delete_word_forward(editor_document_t* document);

#endif
