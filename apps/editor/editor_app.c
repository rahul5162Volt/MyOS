#include "editor_app.h"

#include "editor.h"
#include "framebuffer.h"
#include "screen_kit.h"
#include "ui_draw.h"

/* In 8x16 text cells: the 80x25 document, centred. */
#define EDITOR_APP_ROW    8
#define EDITOR_APP_COLUMN 24

/* The text stays while the machine is on. */
static editor_t editor;

static void draw(void)
{
    const editor_document_t* document = &editor.document;

    for (uint32_t row = 0; row < EDITOR_MAX_LINES; ++row)
    {
        const editor_line_t* line = &document->lines[row];

        for (uint32_t column = 0; column < EDITOR_MAX_COLUMNS; ++column)
        {
            char character = column < line->length ? line->text[column] : ' ';
            ui_color_t color = {.foreground = 0x00FFFFFF, .background = 0x00000000};

            if (row == document->row && column == document->column)
            {
                color.background = 0x0000FF00;
            }
            else if (editor_is_selected(&editor, row, column))
            {
                color = (ui_color_t){.foreground = 0x00000000, .background = 0x00FFFFFF};
            }

            ui_draw_cell(EDITOR_APP_ROW + row, EDITOR_APP_COLUMN + column, character, color);
        }
    }
}

void editor_run(void)
{
    ui_draw_init();
    kit_frame("Editor", "Ctrl+Z undo   Ctrl+C/X/V clipboard   Esc back");

    framebuffer_draw_rect(EDITOR_APP_COLUMN * 8 - 9, EDITOR_APP_ROW * 16 - 9,
                          EDITOR_MAX_COLUMNS * 8 + 18, EDITOR_MAX_LINES * 16 + 18, KIT_DIM);

    for (;;)
    {
        draw();

        unsigned char code;

        while ((code = kit_wait_key()) == 0)
        {
            kit_draw_uptime();
        }

        if (code == KIT_KEY_ESCAPE)
        {
            return;
        }

        key_event_t key = {
            .code = code,
            .flags = (keyboard_is_shift_pressed() ? KEY_SHIFT : 0) |
                     (keyboard_is_ctrl_pressed() ? KEY_CTRL : 0),
            .ascii = keyboard_scancode_to_ascii(code),
        };

        editor_key(&editor, &key);
    }
}
