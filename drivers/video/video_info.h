#ifndef VIDEO_INFO_H
#define VIDEO_INFO_H

#include <stdint.h>

/*
 * Stage 2 stores this at physical 0x9000. The kernel reads it through
 * the higher-half direct map (0xC0000000 + physical).
 */
#define VIDEO_INFO_PHYSICAL_ADDRESS 0x9000
#define VIDEO_INFO_ADDRESS          (0xC0000000u + VIDEO_INFO_PHYSICAL_ADDRESS)

typedef struct
{
    uint16_t pitch;
    uint16_t width;
    uint16_t height;
    uint8_t bpp;
    uint32_t framebuffer;
} video_info_t;

#endif
