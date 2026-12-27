# Backlog

## RESUME HERE

Next: system call gate, `int 0x80` (issue #11), then isolation (issue #12).

For #12: exceptions in ring 3 already end the process; what is left is checking pointers passed to system calls.

## Bugs and gaps

- FPU/SSE registers are not saved on a thread switch, so programs cannot use floating point yet.
- No guard page under kernel stacks; an overflow corrupts the heap silently.

## Ideas

- The OS menu and apps are not reachable from `kernel_main`, which only runs diagnostics.
