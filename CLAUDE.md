# Rules

- Read this file, `Docs/Decisions.md`, `BACKLOG.md` and `SNAPSHOT.md` before a job; update the relevant ones at the end.
- US English.
- One roadmap step = one branch = one PR. `main` stays bootable. Tick the README checklist in the same PR.
- Every step adds tests to the kernel diagnostics. CI (`qemu-tests`) must be green, then the Windows test PC.
- Never build or test inside the user's `C:\MyOS` checkout; use a temporary git worktree.
- Keep our own bootloader. The kernel is 32-bit (i686) until v0.10 adds a 64-bit build from the same source; the 32-bit kernel must keep passing its tests.
- GCC 15 i686-elf makes `uint32_t` `unsigned long`: cast to `unsigned` for `kprintf`.
- Follow `STYLE.md`; run `clang-format -i` on the C files you change.
