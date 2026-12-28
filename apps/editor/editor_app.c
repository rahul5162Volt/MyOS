/*
 * The editor program:  edit [file]
 * Without a file it opens /notes.txt. A name without a leading slash is
 * taken from the root.
 *
 * `edit --selftest lines|selection` runs the editor's own tests for the
 * kernel diagnostics and exits with 0 if they pass.
 */

#include <stdint.h>

#include "editor.h"
#include "editor_file.h"
#include "editor_selftest.h"
#include "framebuffer.h"
#include "lib/string.h"
#include "screen_kit.h"
#include "stdio.h"
#include "syscall.h"

#define EDITOR_DEFAULT_PATH "/notes.txt"

/* In 8x16 text cells: the 80x25 document, centred. */
#define EDITOR_APP_ROW    8
#define EDITOR_APP_COLUMN 24
#define EDITOR_STATUS_Y   (EDITOR_APP_ROW * 16 + EDITOR_MAX_LINES * 16 + 24)

/* Set 1 scancode. */
#define CODE_S 0x1F

static editor_t editor;
/* The lines as they are in the file, to tell whether there is something to save. */
static editor_line_t saved[EDITOR_MAX_LINES];
/* What is on the screen: drawing is a system call per run of one color. */
static struct
{
    char character;
    uint8_t look;
} shown[EDITOR_MAX_LINES][EDITOR_MAX_COLUMNS];

enum
{
    LOOK_NONE, /* not drawn yet */
    LOOK_TEXT,
    LOOK_CURSOR,
    LOOK_SELECTED
};

/* Draws the cells that changed, neighbours that look alike in one go. */
static void draw(void)
{
    static const uint32_t foreground[] = {0, 0x00FFFFFF, 0x00FFFFFF, 0x00000000};
    static const uint32_t background[] = {0, 0x00000000, 0x0000FF00, 0x00FFFFFF};
    const editor_document_t* document = &editor.document;

    for (uint32_t row = 0; row < EDITOR_MAX_LINES; ++row)
    {
        const editor_line_t* line = &document->lines[row];
        char run[EDITOR_MAX_COLUMNS + 1];
        uint32_t length = 0;
        uint32_t start = 0;
        uint8_t run_look = LOOK_NONE;

        for (uint32_t column = 0; column <= EDITOR_MAX_COLUMNS; ++column)
        {
            char character = column < line->length ? line->text[column] : ' ';
            uint8_t look = LOOK_NONE;

            if (column < EDITOR_MAX_COLUMNS)
            {
                look = row == document->row && column == document->column ? LOOK_CURSOR
                       : editor_is_selected(&editor, row, column)         ? LOOK_SELECTED
                                                                          : LOOK_TEXT;

                if (shown[row][column].character == character && shown[row][column].look == look)
                {
                    look = LOOK_NONE;
                }
                else
                {
                    shown[row][column].character = character;
                    shown[row][column].look = look;
                }
            }

            if (length != 0 && look != run_look)
            {
                uint16_t x = (uint16_t)((EDITOR_APP_COLUMN + start) * 8);
                uint16_t y = (uint16_t)((EDITOR_APP_ROW + row) * 16);

                run[length] = '\0';
                framebuffer_fill_rect(x, y, (uint16_t)(length * 8), 16, background[run_look]);
                /* Text moves 10 pixels a character; the grid has 8. One at a time. */
                for (uint32_t i = 0; i < length; ++i)
                {
                    char one[2] = {run[i], '\0'};

                    if (run[i] != ' ')
                    {
                        sys_draw_text(SCREEN_POINT(x + i * 8, y), one, foreground[run_look], 1);
                    }
                }

                length = 0;
            }

            if (look != LOOK_NONE)
            {
                if (length == 0)
                {
                    start = column;
                    run_look = look;
                }

                run[length++] = character;
            }
        }
    }
}

static void status(const char* text, uint32_t color)
{
    kit_text(EDITOR_APP_COLUMN * 8, EDITOR_STATUS_Y, EDITOR_MAX_COLUMNS * 8, text, color,
             KIT_BACKGROUND, 1);
}

static int modified(void)
{
    return memcmp(editor.document.lines, saved, sizeof(saved)) != 0;
}

static void save(const char* path)
{
    int error = editor_file_save(&editor.document, path);

    if (error != 0)
    {
        status(editor_file_error(error), KIT_BAD);
        return;
    }

    memcpy(saved, editor.document.lines, sizeof(saved));
    char text[128];

    snprintf(text, sizeof(text), "Saved %s", path);
    status(text, KIT_GOOD);
}

/* Shows why the file can't be edited, until Esc. */
static int refuse(const char* path, int error)
{
    char text[128];

    kit_frame("Editor", "Esc back");
    snprintf(text, sizeof(text), "%s: %s", path, editor_file_error(error));
    kit_text(32, 112, 960, text, KIT_BAD, KIT_BACKGROUND, 1);

    while (kit_wait_key() != KIT_KEY_ESCAPE)
    {
        kit_draw_clock();
    }

    return 1;
}

static int edit(const char* path)
{
    int error = editor_file_load(&editor.document, path);

    /* A file that doesn't exist yet starts empty. */
    if (error != 0 && error != VFS_ERROR_NOT_FOUND)
    {
        return refuse(path, error);
    }

    memcpy(saved, editor.document.lines, sizeof(saved));

    kit_frame("Editor", "Ctrl+S save  Ctrl+Z undo  Ctrl+C/X/V  Esc back");

    /* The border around the text. */
    uint16_t x = EDITOR_APP_COLUMN * 8 - 9;
    uint16_t y = EDITOR_APP_ROW * 16 - 9;
    uint16_t width = EDITOR_MAX_COLUMNS * 8 + 18;
    uint16_t height = EDITOR_MAX_LINES * 16 + 18;

    framebuffer_fill_rect(x, y, width, height, KIT_DIM);
    framebuffer_fill_rect((uint16_t)(x + 1), (uint16_t)(y + 1), (uint16_t)(width - 2),
                          (uint16_t)(height - 2), KIT_BACKGROUND);

    int warned = 0;

    status(path, KIT_DIM);

    for (;;)
    {
        draw();

        uint32_t packed = sys_wait_key(1000);

        if (packed == 0)
        {
            kit_draw_clock();
            continue;
        }

        key_event_t key = {
            .code = (uint8_t)KEY_EVENT_CODE(packed),
            .flags = (uint8_t)KEY_EVENT_FLAGS(packed),
            .ascii = (char)KEY_EVENT_ASCII(packed),
        };

        if (key.code == 0 || (key.flags & KEY_RELEASED))
        {
            continue;
        }

        if (key.code == KIT_KEY_ESCAPE)
        {
            if (warned || !modified())
            {
                return 0;
            }

            warned = 1;
            status("Not saved. Esc again to leave anyway, Ctrl+S to save.", KIT_BAD);
            continue;
        }

        /* Modifiers alone don't take a message away. */
        if (key.ascii == 0 && (key.flags & (KEY_CTRL | KEY_SHIFT)) &&
            (key.code == 0x1D || key.code == 0x2A || key.code == 0x36))
        {
            continue;
        }

        warned = 0;
        status(path, KIT_DIM);

        if ((key.flags & KEY_CTRL) && key.code == CODE_S)
        {
            save(path);
        }
        else
        {
            editor_key(&editor, &key);
        }
    }
}

int main(int argc, char** argv)
{
    if (argc > 2 && strcmp(argv[1], "--selftest") == 0)
    {
        return editor_selftest(argv[2]);
    }

    char path[VFS_PATH_MAX];
    const char* name = argc > 1 ? argv[1] : EDITOR_DEFAULT_PATH;

    if (snprintf(path, sizeof(path), "%s%s", name[0] == '/' ? "" : "/", name) >= (int)sizeof(path))
    {
        return refuse(name, VFS_ERROR_BAD_PATH);
    }

    return edit(path);
}
