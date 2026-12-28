#ifndef KERNEL_TEST_UI_H
#define KERNEL_TEST_UI_H

#include <stdint.h>

#include "memory_map.h"
#include "mouse.h"

void kernel_test_ui_init(void);

void kernel_test_ui_title(const char* text);

void kernel_test_ui_section(const char* text);

void kernel_test_ui_test(const char* label, int passed);

void kernel_test_ui_count(const char* label, uint16_t count);

void kernel_test_ui_memory_region(uint16_t index, uint16_t row, const memory_region_t* region);

/* The devices the boot-time scan found. */
void kernel_test_ui_pci_devices(void);

/* The input devices found, one per line. */
void kernel_test_ui_input_devices(void);

/* The mouse position and buttons, and a half-size map of the screen. */
void kernel_test_ui_mouse(const mouse_event_t* mouse, uint16_t width, uint16_t height);

void kernel_test_ui_status(const char* text);

void kernel_test_ui_set_page(uint16_t current_page, uint16_t total_pages);

void kernel_test_ui_page(void);

void kernel_test_ui_render_page(uint16_t page);

/* The second E820 page is skipped when the first holds every region. */
int kernel_test_ui_page_hidden(uint16_t page, uint16_t region_count);

/* The number shown for a page, not counting a skipped one before it. */
uint16_t kernel_test_ui_page_number(uint16_t page, uint16_t region_count);

#endif
