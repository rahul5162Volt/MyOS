#ifndef RENDERER_H
#define RENDERER_H

#include <stdint.h>

void renderer_init(
    uint32_t address,
    uint16_t pitch,
    uint16_t width,
    uint16_t height,
    uint8_t bpp
);

void renderer_fill_rect(
    uint16_t x,
    uint16_t y,
    uint16_t width,
    uint16_t height,
    uint32_t color
);

#endif
