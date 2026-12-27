# Architecture map

Boot: `boot/` stage 1 (`0x7C00`) -> stage 2 (`0x8000`, VBE 1024x768x32, E820) -> protected mode -> `kernel/kernel_entry.asm` (turns on paging) -> `kernel_main`.

| Path | What is there |
| --- | --- |
| `kernel/cpu/` | GDT, TSS, entry into ring 3 |
| `kernel/interrupts/` | IDT, interrupt stubs, PIC, PIT, exception handler |
| `kernel/memory/` | Page-frame allocator, paging and address spaces, heap; layout in `vm_layout.h` |
| `kernel/sched/` | Preemptive round-robin threads |
| `kernel/process/` | Processes, kernel and user threads |
| `kernel/syscall/` | `int 0x80` gate and call table; numbers in `syscall_numbers.h` |
| `kernel/console/` | Program output: serial and an on-screen scrollback |
| `kernel/diagnostics/` | Boot-time tests and their pages; results also on COM1 |
| `os/home/` | Boot splash (runs the tests), home screen, Processes screen, shared screen look (`screen_kit`) |
| `drivers/`, `hardware/`, `graphics/`, `ui/` | Keyboard, serial, framebuffer, fonts |
| `apps/`, `editor/` | Editor and calculator, opened from the home screen |
| `filesystem/`, `os/main/`, `os/startup/`, `ui/window` etc. | Older code, not reachable yet |

Test: `tools/qemu-test.sh <os.bin> [memory]`. Build on Linux: see `.github/workflows/qemu-tests.yml`.
