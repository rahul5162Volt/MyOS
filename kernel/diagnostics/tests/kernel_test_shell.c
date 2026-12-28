#include "kernel_test_shell.h"

#include <stdint.h>

#include "console/console.h"
#include "kernel_test_disk.h"
#include "kernel_test_session.h"
#include "kernel_test_vfs.h"
#include "kprintf.h"
#include "string.h"
#include "vfs.h"

#define TEST_SHELL "/bin/sh.elf"

/* Whether the program output has a line that reads exactly `text`. */
static int test_shown(const char* text)
{
    for (uint32_t i = 0; i < CONSOLE_LINES; ++i)
    {
        if (strcmp(console_line(i), text) == 0)
        {
            return 1;
        }
    }

    return 0;
}

/*
 * Runs a shell, types `keys` (which must end it with "exit") and checks
 * that every line of `expected` is on the console.
 */
static int test_session(const char* keys, const char* const* expected, uint32_t count)
{
    if (!test_vfs_mount_scratch())
    {
        return test_scratch_disk() == 0;
    }

    console_clear();

    int ok = test_run_typed("sh\0", 1, 3, keys, 0);

    test_vfs_restore();

    for (uint32_t i = 0; i < count; ++i)
    {
        if (!test_shown(expected[i]))
        {
            kprintf("shell: missing line \"%s\"\n", expected[i]);
            ok = 0;
        }
    }

    return ok;
}

int test_shell_commands(void)
{
    static const char* const expected[] = {
        "MyOS shell. Type help for the commands.",
        "myos> echo \"one  two\" three",
        "one  two three",
        "Hello from FAT",
        "     <dir>  docs",
        "  PID  THREADS  NAME",
        "nosuch: not found",
        "cat: /docs: is a directory",
    };

    /* The "x" is taken back with Backspace. */
    return test_session("echo \"one  two\" threx\be\n"
                        "cat hello.txt\n"
                        "ls /\n"
                        "ps\n"
                        "mem\n"
                        "nosuch\n"
                        "cat /docs\n"
                        "exit\n",
                        expected, sizeof(expected) / sizeof(expected[0]));
}

/* Keep in sync with tools/check-fat-disk.sh. */
#define FOLDER  "/docs/notes/made by the shell"
#define DRAFT   "/docs/notes/draft.txt"
#define RENAMED FOLDER "/renamed.txt"

int test_shell_folders(void)
{
    static const char* const expected[] = {
        "mkdir: docs/notes: already exists",
        "mv: nosuch: not found",
        "moved by the shell",
        "myos> exit",
    };
    static const char text[] = "moved by the shell\n";
    vfs_files_t files = {0};

    if (!test_vfs_mount_scratch())
    {
        return test_scratch_disk() == 0;
    }

    /* The scratch disk keeps what an earlier boot made. */
    vfs_delete(RENAMED);

    int made = vfs_mkdir(FOLDER);
    int file = vfs_create(&files, DRAFT);
    int ok = (made == 0 || made == VFS_ERROR_EXISTS) && file >= 0 &&
             vfs_write(&files, file, text, sizeof(text) - 1) == sizeof(text) - 1;

    vfs_close_all(&files);
    test_vfs_restore();

    return test_session("mkdir docs/notes\n"
                        "mv nosuch other\n"
                        "mv docs/notes/draft.txt \"docs/notes/made by the shell\"\n"
                        "mv \"docs/notes/made by the shell/draft.txt\" "
                        "\"docs/notes/made by the shell/renamed.txt\"\n"
                        "cat \"docs/notes/made by the shell/renamed.txt\"\n"
                        "exit\n",
                        expected, sizeof(expected) / sizeof(expected[0])) &&
           ok;
}

int test_shell_programs(void)
{
    static const char* const expected[] = {
        "Hello from a program on disk",
        "from a child",
        "myos> exit",
    };

    return test_session("hello\n"
                        "/bin/sh.elf -c echo from a child\n"
                        "sh -c echo from a child\n"
                        "exit\n",
                        expected, sizeof(expected) / sizeof(expected[0]));
}
