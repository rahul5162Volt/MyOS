#include "kernel_test_display.h"

#include <stdint.h>

#include "console/screen.h"
#include "interrupts/exception_vectors.h"
#include "kernel_test_disk.h"
#include "kernel_test_session.h"
#include "kernel_test_vfs.h"
#include "memory.h"
#include "paging.h"
#include "vm_layout.h"
#include "process/process.h"

#define TEST_ADDRESS 0x00400000u

/* Stand-ins for two programs; no process has such a PID. */
#define TEST_FIRST  0xFFFFFFF0u
#define TEST_SECOND 0xFFFFFFF1u

int test_screen_one_holder(void)
{
    int ok = screen_hold(TEST_FIRST) && screen_hold(TEST_FIRST) && !screen_hold(TEST_SECOND) &&
             !screen_claim(TEST_SECOND) && screen_taken();

    /* Another program ending changes nothing. */
    screen_release(TEST_SECOND);
    ok = ok && !screen_hold(TEST_SECOND);

    screen_release(TEST_FIRST);
    ok = ok && !screen_taken() && screen_hold(TEST_SECOND);
    screen_release(TEST_SECOND);

    return ok;
}

/* A shared frame outlives the address space it was mapped into. */
int test_paging_shared_page(void)
{
    uint32_t before = memory_get_free_pages();
    void* page = memory_allocate_page_below(KERNEL_DIRECT_MAP_PHYSICAL_LIMIT);
    uintptr_t directory = paging_create_address_space();
    int ok = page != 0 && directory != 0 &&
             paging_map_user_page(directory, TEST_ADDRESS, (uint32_t)(uintptr_t)page,
                                  PAGE_WRITABLE | PAGE_SHARED) &&
             paging_user_shared(directory, TEST_ADDRESS);

    paging_destroy_address_space(directory);
    ok = ok && memory_get_free_pages() == before - 1;
    memory_free_page(page);

    return ok && memory_get_free_pages() == before;
}

#ifndef MYOS_NO_USER_PROGRAMS

static int test_run_display(const char* arguments, uint32_t size, int exit_code)
{
    if (!test_vfs_mount_scratch())
    {
        return test_scratch_disk() == 0;
    }

    int ok = test_run_typed(arguments, 2, size, "", exit_code);

    test_vfs_restore();

    /* The screen came back when the program ended. */
    return ok && !screen_taken();
}

int test_display_program(void)
{
    static const char arguments[] = "display\0"
                                    "--selftest";

    return test_run_display(arguments, sizeof(arguments), 0);
}

int test_display_windows(void)
{
    static const char arguments[] = "display\0"
                                    "--windows";

    return test_run_display(arguments, sizeof(arguments), 0);
}

int test_display_apps(void)
{
    static const char arguments[] = "display\0"
                                    "--apps";

    return test_run_display(arguments, sizeof(arguments), 0);
}

int test_display_mouse_refused(void)
{
    static const char arguments[] = "display\0"
                                    "--badmouse";

    return test_run_display(arguments, sizeof(arguments), PROCESS_EXIT_FAULT(EXCEPTION_PAGE_FAULT));
}

int test_display_memory_refused(void)
{
    static const char arguments[] = "display\0"
                                    "--badwrite";

    return test_run_display(arguments, sizeof(arguments), PROCESS_EXIT_FAULT(EXCEPTION_PAGE_FAULT));
}

#endif
