#include "kernel_test_ui.h"
#include "../kernel_test_results.h"

#include "kernel_test_ui_config.h"
#include "kernel_test_ui_format.h"
#include "../tests/kernel_test_memory.h"

#include "framebuffer.h"
#include "font.h"
#include "format.h"
#include "input.h"
#include "pci.h"

#include <stdarg.h>

static uint16_t kernel_test_ui_test_y;

static uint16_t kernel_test_ui_current_page;
static uint16_t kernel_test_ui_total_pages;

void kernel_test_ui_init(void)
{
    framebuffer_clear(KERNEL_TEST_BACKGROUND);

    kernel_test_ui_test_y = KERNEL_TEST_TEST_START_Y;

    kernel_test_ui_current_page = 1;
    kernel_test_ui_total_pages = 1;
}

void kernel_test_ui_set_page(uint16_t current_page, uint16_t total_pages)
{
    kernel_test_ui_current_page = current_page;
    kernel_test_ui_total_pages = total_pages;
}

void kernel_test_ui_page(void)
{
    char current_page_text[6];
    char total_pages_text[6];

    kernel_test_format_uint16(kernel_test_ui_current_page, current_page_text);

    kernel_test_format_uint16(kernel_test_ui_total_pages, total_pages_text);

    font_draw_string_scaled(KERNEL_TEST_PAGE_X, KERNEL_TEST_PAGE_Y, "Page", KERNEL_TEST_PAGE_COLOR,
                            KERNEL_TEST_PAGE_SCALE);

    font_draw_string_scaled(KERNEL_TEST_PAGE_X + 48, KERNEL_TEST_PAGE_Y, current_page_text,
                            KERNEL_TEST_PAGE_COLOR, KERNEL_TEST_PAGE_SCALE);

    font_draw_string_scaled(KERNEL_TEST_PAGE_X + 72, KERNEL_TEST_PAGE_Y, "/",
                            KERNEL_TEST_PAGE_COLOR, KERNEL_TEST_PAGE_SCALE);

    font_draw_string_scaled(KERNEL_TEST_PAGE_X + 88, KERNEL_TEST_PAGE_Y, total_pages_text,
                            KERNEL_TEST_PAGE_COLOR, KERNEL_TEST_PAGE_SCALE);
}

void kernel_test_ui_render_page(uint16_t page)
{
    if (page < 1 || page > KERNEL_TEST_PAGE_COUNT)
    {
        return;
    }

    framebuffer_clear(KERNEL_TEST_BACKGROUND);

    kernel_test_ui_test_y = KERNEL_TEST_TEST_START_Y;

    uint16_t regions = kernel_test_get_memory_map_count();

    kernel_test_ui_set_page(kernel_test_ui_page_number(page, regions),
                            kernel_test_ui_page_number(KERNEL_TEST_PAGE_COUNT, regions));

    kernel_test_ui_page();
}

int kernel_test_ui_page_hidden(uint16_t page, uint16_t region_count)
{
    return page == KERNEL_TEST_E820_PAGE + 1 && region_count <= KERNEL_TEST_E820_ROWS;
}

uint16_t kernel_test_ui_page_number(uint16_t page, uint16_t region_count)
{
    if (page > KERNEL_TEST_E820_PAGE + 1 &&
        kernel_test_ui_page_hidden(KERNEL_TEST_E820_PAGE + 1, region_count))
    {
        return page - 1;
    }

    return page;
}

void kernel_test_ui_title(const char* text)
{
    font_draw_string_scaled(KERNEL_TEST_MARGIN_X, KERNEL_TEST_TITLE_Y, text,
                            KERNEL_TEST_TITLE_COLOR, KERNEL_TEST_TITLE_SCALE);
}

void kernel_test_ui_section(const char* text)
{
    font_draw_string_scaled(KERNEL_TEST_MARGIN_X, KERNEL_TEST_SECTION_Y, text,
                            KERNEL_TEST_SECTION_COLOR, KERNEL_TEST_SECTION_SCALE);
}

void kernel_test_ui_test(const char* label, int passed)
{
    uint16_t y = kernel_test_ui_test_y;

    font_draw_string_scaled(KERNEL_TEST_MARGIN_X, y, label, KERNEL_TEST_LABEL_COLOR,
                            KERNEL_TEST_LABEL_SCALE);

    const char* value = passed ? "PASS" : "FAIL";
    uint32_t color = passed ? KERNEL_TEST_VALUE_PASS_COLOR : KERNEL_TEST_VALUE_FAIL_COLOR;

    if (passed == KERNEL_TEST_NOT_RUN)
    {
        value = "--";
        color = KERNEL_TEST_LABEL_COLOR;
    }

    font_draw_string_scaled(KERNEL_TEST_MARGIN_X + 480, y, value, color, KERNEL_TEST_VALUE_SCALE);

    kernel_test_ui_test_y += KERNEL_TEST_TEST_ROW_HEIGHT;
}

void kernel_test_ui_count(const char* label, uint16_t count)
{
    char count_text[6];

    kernel_test_format_uint16(count, count_text);

    font_draw_string_scaled(KERNEL_TEST_MARGIN_X, KERNEL_TEST_E820_Y, label,
                            KERNEL_TEST_LABEL_COLOR, KERNEL_TEST_LABEL_SCALE);

    font_draw_string_scaled(KERNEL_TEST_MARGIN_X + 480, KERNEL_TEST_E820_Y, count_text,
                            KERNEL_TEST_VALUE_PASS_COLOR, KERNEL_TEST_VALUE_SCALE);
}

void kernel_test_ui_memory_region(uint16_t index, uint16_t row, const memory_region_t* region)
{
    char index_text[6];
    char base_text[19];
    char length_text[19];
    char type_text[6];

    kernel_test_format_uint16(index, index_text);

    kernel_test_format_uint64_hex(region->base, base_text);

    kernel_test_format_uint64_hex(region->length, length_text);

    kernel_test_format_uint16((uint16_t)region->type, type_text);

    uint16_t y = KERNEL_TEST_E820_REGION_Y + (row * KERNEL_TEST_E820_REGION_HEIGHT);

    font_draw_string_scaled(KERNEL_TEST_MARGIN_X, y, "Region", KERNEL_TEST_LABEL_COLOR,
                            KERNEL_TEST_LABEL_SCALE);

    font_draw_string_scaled(KERNEL_TEST_MARGIN_X + 120, y, index_text, KERNEL_TEST_LABEL_COLOR,
                            KERNEL_TEST_LABEL_SCALE);

    font_draw_string_scaled(KERNEL_TEST_MARGIN_X + 180, y, base_text, KERNEL_TEST_VALUE_PASS_COLOR,
                            KERNEL_TEST_VALUE_SCALE);

    font_draw_string_scaled(KERNEL_TEST_MARGIN_X + 440, y, length_text,
                            KERNEL_TEST_VALUE_PASS_COLOR, KERNEL_TEST_VALUE_SCALE);

    font_draw_string_scaled(KERNEL_TEST_MARGIN_X + 700, y, type_text, KERNEL_TEST_VALUE_PASS_COLOR,
                            KERNEL_TEST_VALUE_SCALE);
}

void kernel_test_ui_status(const char* text)
{
    font_draw_string_scaled(KERNEL_TEST_MARGIN_X, KERNEL_TEST_STATUS_Y, text,
                            KERNEL_TEST_STATUS_COLOR, KERNEL_TEST_STATUS_SCALE);
}

typedef struct
{
    char text[64];
    uint32_t length;
} kernel_test_line_t;

static void kernel_test_line_put(char character, void* context)
{
    kernel_test_line_t* line = context;

    if (line->length < sizeof(line->text) - 1)
    {
        line->text[line->length++] = character;
    }
}

static void kernel_test_ui_line(uint16_t x, uint16_t y, const char* format, ...)
{
    kernel_test_line_t line = {.length = 0};
    va_list arguments;

    va_start(arguments, format);
    format_write(kernel_test_line_put, &line, format, arguments);
    va_end(arguments);

    line.text[line.length] = 0;

    font_draw_string_scaled(x, y, line.text, KERNEL_TEST_LABEL_COLOR, KERNEL_TEST_LABEL_SCALE);
}

void kernel_test_ui_pci_devices(void)
{
    uint32_t shown = 0;
    const pci_device_t* d;

    for (; shown < 2 * KERNEL_TEST_PCI_ROWS && (d = pci_get_device(shown)) != 0; ++shown)
    {
        uint16_t x =
            KERNEL_TEST_MARGIN_X + (shown / KERNEL_TEST_PCI_ROWS) * KERNEL_TEST_PCI_COLUMN_WIDTH;
        uint16_t y =
            KERNEL_TEST_PCI_Y + (shown % KERNEL_TEST_PCI_ROWS) * KERNEL_TEST_TEST_ROW_HEIGHT;

        kernel_test_ui_line(x, y, "%02x:%02x.%u  %04x:%04x  %s", d->bus, d->device, d->function,
                            d->vendor_id, d->device_id, pci_class_name(d->class_code, d->subclass));
    }

    if (pci_found_count() > shown)
    {
        kernel_test_ui_line(KERNEL_TEST_MARGIN_X, KERNEL_TEST_STATUS_Y - 24, "and %u more",
                            (unsigned)(pci_found_count() - shown));
    }
}

void kernel_test_ui_input_devices(void)
{
    const input_device_t* device;

    for (uint32_t i = 0; (device = input_get_device(i)) != 0; ++i)
    {
        kernel_test_ui_line(KERNEL_TEST_MARGIN_X, kernel_test_ui_test_y, "%s", device->name);
        kernel_test_ui_test_y += KERNEL_TEST_TEST_ROW_HEIGHT;
    }
}

void kernel_test_ui_mouse(const mouse_event_t* mouse, uint16_t width, uint16_t height)
{
    uint16_t box_width = width / 2;
    uint16_t box_height = height / 2;

    /* The box must end above the status line. */
    if (box_height > KERNEL_TEST_STATUS_Y - KERNEL_TEST_MOUSE_BOX_Y - 16)
    {
        box_height = KERNEL_TEST_STATUS_Y - KERNEL_TEST_MOUSE_BOX_Y - 16;
    }

    framebuffer_fill_rect(KERNEL_TEST_MARGIN_X, KERNEL_TEST_MOUSE_Y, box_width,
                          KERNEL_TEST_TEST_ROW_HEIGHT, KERNEL_TEST_BACKGROUND);
    kernel_test_ui_line(KERNEL_TEST_MARGIN_X, KERNEL_TEST_MOUSE_Y, "X %d  Y %d  %s %s %s",
                        (int)mouse->x, (int)mouse->y,
                        mouse->buttons & MOUSE_BUTTON_LEFT ? "Left" : "",
                        mouse->buttons & MOUSE_BUTTON_MIDDLE ? "Middle" : "",
                        mouse->buttons & MOUSE_BUTTON_RIGHT ? "Right" : "");

    framebuffer_fill_rect(KERNEL_TEST_MARGIN_X, KERNEL_TEST_MOUSE_BOX_Y, box_width, box_height,
                          KERNEL_TEST_MOUSE_BOX);

    uint16_t x = (uint16_t)((uint32_t)mouse->x * (box_width - KERNEL_TEST_MOUSE_POINT) / width);
    uint16_t y = (uint16_t)((uint32_t)mouse->y * (box_height - KERNEL_TEST_MOUSE_POINT) / height);

    framebuffer_fill_rect(KERNEL_TEST_MARGIN_X + x, KERNEL_TEST_MOUSE_BOX_Y + y,
                          KERNEL_TEST_MOUSE_POINT, KERNEL_TEST_MOUSE_POINT,
                          mouse->buttons ? KERNEL_TEST_MOUSE_PRESS : KERNEL_TEST_LABEL_COLOR);
}
