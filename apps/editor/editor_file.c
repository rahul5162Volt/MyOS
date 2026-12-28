#include "editor_file.h"

#include <stdint.h>

#include "lib/string.h"
#include "syscall.h"

#define FILE_TAB_WIDTH 4

/* A full document: every line full, and a newline between them. */
#define FILE_BYTES_MAX (EDITOR_MAX_LINES * (EDITOR_MAX_COLUMNS + 1))

_Static_assert(FILE_BYTES_MAX <= SYSCALL_FILE_WRITE_MAX, "a document is saved in one write");

static int add(editor_line_t* line, char character)
{
    if (line->length == EDITOR_MAX_COLUMNS)
    {
        return 0;
    }

    line->text[line->length++] = character;

    return 1;
}

static int fill(editor_document_t* document, const char* text, uint32_t size)
{
    uint32_t row = 0;

    for (uint32_t i = 0; i < size; ++i)
    {
        editor_line_t* line = &document->lines[row];
        char character = text[i];

        if (character == '\n')
        {
            if (row == EDITOR_MAX_LINES - 1)
            {
                return EDITOR_FILE_TOO_LARGE;
            }

            line->hard_break = 1;
            ++row;
        }
        else if (character == '\t')
        {
            for (uint32_t j = 0; j < FILE_TAB_WIDTH; ++j)
            {
                if (!add(line, ' '))
                {
                    return EDITOR_FILE_TOO_LARGE;
                }
            }
        }
        else if (character >= ' ' && character <= '~')
        {
            if (!add(line, character))
            {
                return EDITOR_FILE_TOO_LARGE;
            }
        }
        else if (character != '\r')
        {
            return EDITOR_FILE_NOT_TEXT;
        }
    }

    return 0;
}

int editor_file_load(editor_document_t* document, const char* path)
{
    /* Room for a CR before every newline, and one more to see that there is more. */
    static char text[FILE_BYTES_MAX + EDITOR_MAX_LINES + 1];
    uint32_t size = 0;

    memset(document, 0, sizeof(*document));

    int handle = sys_open(path);

    if (handle < 0)
    {
        return handle;
    }

    int32_t got = 0;

    while (size < sizeof(text) &&
           (got = sys_read(handle, &text[size], (uint32_t)(sizeof(text) - size))) > 0)
    {
        size += (uint32_t)got;
    }

    sys_close(handle);

    int error = got < 0                ? (int)got
                : size == sizeof(text) ? EDITOR_FILE_TOO_LARGE
                                       : fill(document, text, size);

    if (error != 0)
    {
        memset(document, 0, sizeof(*document));
    }

    return error;
}

int editor_file_save(const editor_document_t* document, const char* path)
{
    static char text[FILE_BYTES_MAX];
    uint32_t size = 0;
    uint32_t last = EDITOR_MAX_LINES - 1;

    while (last > 0 && document->lines[last].length == 0 && !document->lines[last - 1].hard_break)
    {
        --last;
    }

    for (uint32_t row = 0; row <= last; ++row)
    {
        const editor_line_t* line = &document->lines[row];

        memcpy(&text[size], line->text, line->length);
        size += line->length;

        if (row != last)
        {
            text[size++] = '\n';
        }
    }

    int handle = sys_create(path);

    if (handle < 0)
    {
        return handle;
    }

    int32_t written = size != 0 ? sys_file_write(handle, text, size) : 0;

    sys_close(handle);

    if (written < 0)
    {
        return (int)written;
    }

    return (uint32_t)written == size ? 0 : VFS_ERROR_NO_SPACE;
}

const char* editor_file_error(int error)
{
    switch (error)
    {
        case EDITOR_FILE_TOO_LARGE:
            return "too large: the editor holds 25 lines of 80 columns";
        case EDITOR_FILE_NOT_TEXT:
            return "not a text file";
        case VFS_ERROR_NOT_FOUND:
            return "not found (is the folder there?)";
        case VFS_ERROR_IS_DIRECTORY:
            return "is a directory";
        case VFS_ERROR_BAD_PATH:
            return "not a usable file name";
        case VFS_ERROR_NO_SPACE:
            return "the disk is full";
        case VFS_ERROR_BUSY:
            return "the file is open";
        case VFS_ERROR_NOT_WRITABLE:
            return "the file is read-only";
        default:
            return "disk error";
    }
}
