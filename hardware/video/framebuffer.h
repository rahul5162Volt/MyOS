#ifndef FRAMEBUFFER_H
#define FRAMEBUFFER_H

#include <stdint.h>

void framebuffer_init(
    uint32_t address,
    uint16_t pitch,
    uint16_t width,
    uint16_t height,
    uint8_t bpp
);

/* Kernel virtual address the framebuffer is drawn through (0 before init). */
uint32_t framebuffer_get_address(void);

void framebuffer_clear(uint32_t color);

void framebuffer_put_pixel(
    uint16_t x,
    uint16_t y,
    uint32_t color
);

/* alpha 0 keeps under, 255 gives over. */
uint32_t framebuffer_mix(uint32_t under, uint32_t over, uint8_t alpha);

void framebuffer_blend_pixel(
    uint16_t x,
    uint16_t y,
    uint32_t color,
    uint8_t alpha
);

void framebuffer_fill_rect(
    uint16_t x,
    uint16_t y,
    uint16_t width,
    uint16_t height,
    uint32_t color
);

void framebuffer_draw_rect(
    uint16_t x,
    uint16_t y,
    uint16_t width,
    uint16_t height,
    uint32_t color
);

void framebuffer_draw_line(
    uint16_t x1,
    uint16_t y1,
    uint16_t x2,
    uint16_t y2,
    uint32_t color
);

void framebuffer_fill_circle(
    uint16_t center_x,
    uint16_t center_y,
    uint16_t radius,
    uint32_t color
);

#endif
