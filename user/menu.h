/* What the menu program and the kernel that starts it agree on. */
#ifndef MENU_H
#define MENU_H

#define MENU_PROGRAM "/bin/menu.elf"
#define MENU_EDITOR  "/bin/edit.elf"

enum
{
    MENU_SHELL_ROW,
    MENU_EDITOR_ROW,
    MENU_CALCULATOR_ROW,
    MENU_PROCESSES_ROW,
    MENU_DIAGNOSTICS_ROW,
    MENU_RESTART_ROW,
    MENU_ITEM_COUNT
};

/* Exit code MENU_EXIT + row asks the kernel for that screen. */
#define MENU_EXIT 10

#endif
