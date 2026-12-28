#ifndef TERMINAL_H
#define TERMINAL_H

/*
 * The screen for the shell: starts /bin/sh.elf and shows the console
 * until it exits. The keys go to the programs; this screen reads none.
 */
void terminal_run(void);

#endif
