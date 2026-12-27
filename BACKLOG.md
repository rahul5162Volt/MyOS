# Backlog

## RESUME HERE

v0.2 (user mode and system calls) is complete with user/kernel isolation (#12).

Next: v0.3 (locks, input); see `ROADMAP.md`.

## Bugs and gaps

- FPU/SSE registers are not saved on a thread switch, so programs cannot use floating point yet.
- No guard page under kernel stacks; an overflow corrupts the heap silently.
- Program output is on diagnostics page 4 only; it is not drawn live while programs run.
- Nothing limits how much memory or how many threads a process takes.
- System calls run with interrupts off. A slow or blocking call will need to enable them.

## Ideas

- The older menu in `os/main/` is unused since the home screen; delete it.
- Editor text is lost on restart (no disk yet).
