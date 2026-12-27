#ifndef SCREEN_KIT_H
#define SCREEN_KIT_H

#include <stdint.h>

/* The look shared by the splash, the home screen and the apps. */

#define KIT_VERSION     "MyOS v0.2"

#define KIT_BACKGROUND  0x00141B26
#define KIT_BAR         0x001D2736
#define KIT_TEXT        0x00FFFFFF
#define KIT_DIM         0x008C9AAD
#define KIT_ACCENT      0x002F7DD1
#define KIT_GOOD        0x0057D977
#define KIT_BAD         0x00FF5C5C

#define KIT_SCREEN_WIDTH  1024
#define KIT_SCREEN_HEIGHT 768
#define KIT_BAR_HEIGHT    48

/* One character cell of scale 2 text, spacing included. */
#define KIT_BIG_ADVANCE   20

#define KIT_KEY_ESCAPE    0x01

/* A text being built in a fixed buffer; what doesn't fit is dropped. */
typedef struct
{
    char text[128];
    uint32_t length;
} kit_line_t;

void kit_line_clear(kit_line_t* line);
void kit_line_text(kit_line_t* line, const char* text);
void kit_line_number(kit_line_t* line, int64_t value);
/* Spaces up to `column`, for tables. */
void kit_line_pad(kit_line_t* line, uint32_t column);

/* Clears the screen and draws the top bar (title) and bottom bar (keys). */
void kit_frame(const char* title, const char* keys);

/* The uptime at the right of the top bar. Cheap enough to call often. */
void kit_draw_uptime(void);

/* Scale 1 or 2 text on a cleared strip `width` pixels wide. */
void kit_text(uint16_t x, uint16_t y, uint16_t width, const char* text,
              uint32_t color, uint32_t background, uint8_t scale);

/*
 * The next key press, as a scancode. Returns 0 when a second of uptime
 * has passed without one, so the caller can refresh what changes.
 */
unsigned char kit_wait_key(void);

#endif
