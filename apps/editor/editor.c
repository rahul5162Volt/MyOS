#include "editor.h"

#include "home/screen_kit.h"

/* The editor core's header (editor/core), not this app's. */
#include "core/editor.h"
#include "core/state.h"

#include "framebuffer.h"
#include "keyboard.h"
#include "ui_draw.h"

/* In 8x16 text cells: the 80x25 document, centred. */
#define EDITOR_APP_ROW    8
#define EDITOR_APP_COLUMN 24

void editor_run(void)
{
    static int initialized;

    /* Once: the text stays while the machine is on. */
    if (!initialized)
    {
        editor_init();
        initialized = 1;
    }

    ui_draw_init();
    kit_frame("Editor", "Ctrl+Z undo   Ctrl+C/X/V clipboard   Esc back");

    framebuffer_draw_rect(
        EDITOR_APP_COLUMN * 8 - 9, EDITOR_APP_ROW * 16 - 9,
        EDITOR_MAX_COLUMNS * 8 + 18, EDITOR_MAX_LINES * 16 + 18,
        KIT_DIM);

    for (;;)
    {
        editor_render(EDITOR_APP_ROW, EDITOR_APP_COLUMN,
                      EDITOR_MAX_COLUMNS, EDITOR_MAX_LINES);

        unsigned char key;

        while ((key = kit_wait_key()) == 0)
        {
            kit_draw_uptime();
        }

        if (key == KIT_KEY_ESCAPE)
        {
            return;
        }

        editor_handle_key(key);
    }
}
