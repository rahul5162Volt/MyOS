#include "kernel_test_menu.h"

#include "kernel_test_disk.h"
#include "kernel_test_session.h"
#include "kernel_test_vfs.h"
#include "menu.h"

int test_menu_program(void)
{
    static const char arguments[] = "menu\0"
                                    "0\0"
                                    "1\0"
                                    "1";

    if (!test_vfs_mount_scratch())
    {
        return test_scratch_disk() == 0;
    }

    /* Down twice from Shell is Calculator. */
    int ok = test_run_typed(arguments, 4, sizeof(arguments), "\016\016\n",
                            MENU_EXIT + MENU_CALCULATOR_ROW);

    test_vfs_restore();

    return ok;
}
