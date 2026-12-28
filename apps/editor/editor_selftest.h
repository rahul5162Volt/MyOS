/* The editor's tests, run by the kernel diagnostics through `edit --selftest`. */
#ifndef EDITOR_SELFTEST_H
#define EDITOR_SELFTEST_H

/* `name` is "lines" or "selection". Returns 0 if the tests pass. */
int editor_selftest(const char* name);

#endif
