#ifndef KERNEL_TEST_SESSION_H
#define KERNEL_TEST_SESSION_H

#include <stdint.h>

/*
 * Runs the program whose arguments are given as for program_start_args
 * (its name picks it: "sh" is /bin/sh.elf), types `keys` at it through
 * the keyboard driver and waits for it to end. Its drawing is dropped,
 * so the splash stays. Returns 1 if it took all keys, ended with
 * `exit_code` and no memory is lost. The volume must be mounted.
 *
 * In `keys`, '\n' is Enter, '\b' Backspace, '\033' Esc, '\023' Ctrl+S
 * and '\016' the Down arrow.
 */
int test_run_typed(const char* arguments, uint32_t count, uint32_t size, const char* keys,
                   int exit_code);

#endif
