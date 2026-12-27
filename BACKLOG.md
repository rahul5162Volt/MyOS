# Backlog

## RESUME HERE

Next: user/kernel isolation (issue #12), the last v0.2 step.

Exceptions in ring 3 already end the process. `write` rejects a bad pointer with `SYSCALL_ERROR_BAD_ADDRESS`; #12 says it should end the process instead.

## Bugs and gaps

- FPU/SSE registers are not saved on a thread switch, so programs cannot use floating point yet.
- No guard page under kernel stacks; an overflow corrupts the heap silently.

- Program output is on diagnostics page 3 only; it is not drawn live while programs run.
- System calls run with interrupts off. A slow or blocking call will need to enable them.

## Ideas

- The older menu in `os/main/` is unused since the home screen; delete it.
- Editor text is lost on restart (no disk yet).
