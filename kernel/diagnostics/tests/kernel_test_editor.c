#include "kernel_test_editor.h"

#include <stdint.h>

#include "kernel_test_disk.h"
#include "kernel_test_session.h"
#include "kernel_test_vfs.h"
#include "kprintf.h"
#include "lib/string.h"
#include "vfs.h"

#define TEST_FILE "/edit.txt"

static int selftest(const char* arguments, uint32_t size)
{
    if (!test_vfs_mount_scratch())
    {
        return test_scratch_disk() == 0;
    }

    int ok = test_run_typed(arguments, 3, size, "", 0);

    test_vfs_restore();

    return ok;
}

int test_editor_lines(void)
{
    static const char arguments[] = "edit\0--selftest\0lines";

    return selftest(arguments, sizeof(arguments));
}

int test_editor_selection(void)
{
    static const char arguments[] = "edit\0--selftest\0selection";

    return selftest(arguments, sizeof(arguments));
}

static int file_is(const char* text)
{
    vfs_files_t files = {0};
    char data[64] = {0};
    int handle = vfs_open(&files, TEST_FILE);

    if (handle < 0)
    {
        return 0;
    }

    int32_t size = vfs_read(&files, handle, data, sizeof(data) - 1);

    vfs_close(&files, handle);

    return size == (int32_t)strlen(text) && memcmp(data, text, (size_t)size) == 0;
}

/* Makes a file, then opens it again and adds to it. */
int test_editor_files(void)
{
    static const char arguments[] = "edit\0" TEST_FILE;

    if (!test_vfs_mount_scratch())
    {
        return test_scratch_disk() == 0;
    }

    vfs_delete(TEST_FILE);

    int ok = test_run_typed(arguments, 2, sizeof(arguments), "one\ntwo\023\033", 0) &&
             file_is("one\ntwo");

    /* Unsaved text takes a second Esc to drop. */
    ok = ok && test_run_typed(arguments, 2, sizeof(arguments), "x\033\033", 0) &&
         file_is("one\ntwo");
    ok = ok && test_run_typed(arguments, 2, sizeof(arguments), "\016s\023\033", 0) &&
         file_is("one\nstwo");

    ok = vfs_delete(TEST_FILE) == 0 && ok;
    test_vfs_restore();

    return ok;
}
