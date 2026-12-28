/* Reading and writing the editor's document, with the file system calls. */
#ifndef EDITOR_FILE_H
#define EDITOR_FILE_H

#include "editor.h"

/* Besides the VFS_ERROR_* values. */
#define EDITOR_FILE_TOO_LARGE (-200) /* more than 25 lines of 80 columns */
#define EDITOR_FILE_NOT_TEXT  (-201)

/*
 * Fills the document from the file, or leaves it empty and returns an
 * error: a file that doesn't fit whole is not opened, so that saving
 * can't cut it. Tabs become spaces and carriage returns are dropped.
 */
int editor_file_load(editor_document_t* document, const char* path);

/* Writes the document, a newline after every line but the last. Returns 0 or an error. */
int editor_file_save(const editor_document_t* document, const char* path);

const char* editor_file_error(int error);

#endif
