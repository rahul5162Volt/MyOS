# Backlog

## RESUME HERE

v0.2 (user mode and system calls) is complete with user/kernel isolation (#12).

v0.3: locks done (#13). Next: keyboard to processes (#14); see `ROADMAP.md`.

## Bugs and gaps

- FPU/SSE registers are not saved on a thread switch, so programs cannot use floating point yet.
- No guard page under kernel stacks; an overflow corrupts the heap silently.
- Program output is on diagnostics page 4 only; it is not drawn live while programs run.
- Nothing limits how much memory or how many threads a process takes.
- A thread killed while holding a mutex releases it; the data behind it may be half updated.
- System calls run with interrupts off. A slow or blocking call will need to enable them.

## Ideas

- `gui/` windows, layout and screen code is not reachable; `gui/render.c` calls into the editor, so `apps/editor/` is on the kernel include path. Delete or rework it for v0.7.
- Editor text is lost on restart (no disk yet).
