#ifndef FRAMEBUFFER_H
#define FRAMEBUFFER_H

#include <stdint.h>

void framebuffer_init(uintptr_t address, uint16_t pitch, uint16_t width, uint16_t height,
                      uint8_t bpp);

/* Kernel virtual address the framebuffer is drawn through (0 before init). */
uintptr_t framebuffer_get_address(void);

void framebuffer_clear(uint32_t color);

void framebuffer_put_pixel(uint16_t x, uint16_t y, uint32_t color);

/* alpha 0 keeps under, 255 gives over. */
static inline uint32_t framebuffer_mix(uint32_t under, uint32_t over, uint8_t alpha)
{
    uint32_t result = 0;

    for (uint32_t shift = 0; shift < 24; shift += 8)
    {
        uint32_t from = (under >> shift) & 0xFF;
        uint32_t to = (over >> shift) & 0xFF;

        result |= ((from * (255 - alpha) + to * alpha + 127) / 255) << shift;
    }

    return result;
}

void framebuffer_blend_pixel(uint16_t x, uint16_t y, uint32_t color, uint8_t alpha);

void framebuffer_fill_rect(uint16_t x, uint16_t y, uint16_t width, uint16_t height, uint32_t color);

void framebuffer_draw_rect(uint16_t x, uint16_t y, uint16_t width, uint16_t height, uint32_t color);

#endif
