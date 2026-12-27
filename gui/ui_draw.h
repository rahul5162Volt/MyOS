#ifndef UI_DRAW_H
#define UI_DRAW_H

#include "ui_color.h"

void ui_draw_init(void);

void ui_draw_cell(
    unsigned int row,
    unsigned int column,
    char character,
    ui_color_t color
);

#endif
