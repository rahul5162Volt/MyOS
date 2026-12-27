# Backlog

## RESUME HERE

v0.2 (user mode and system calls) is complete with user/kernel isolation (#12).

v0.3: locks (#13) and keyboard to processes (#14) done. Next: shared console (#15), then wall clock (#16); see `ROADMAP.md`.

## Bugs and gaps

- FPU/SSE registers are not saved on a thread switch, so programs cannot use floating point yet.
- No guard page under kernel stacks; an overflow corrupts the heap silently.
- Program output is on diagnostics page 4 only; it is not drawn live while programs run.
- Nothing limits how much memory or how many threads a process takes.
- A thread killed while holding a mutex releases it; the data behind it may be half updated.
- System calls run with interrupts off. A blocking call sleeps; a slow one would need to enable them.
- One key queue for everything: any program can read keys. The shell (v0.5) needs a notion of which process has the keyboard.

## Ideas

- `krealloc` with a size close to 4 GB wraps to zero and reports success. Only tests call it today.
- Editor: Enter mid-line breaks the next line join; Enter with all 25 lines full drops the last line; paste and Tab don't replace the selection. Fixed by the editor rewrite (style cleanup, PR 2).
- Editor text is lost on restart (no disk yet).
