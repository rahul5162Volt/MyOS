# MyOS

A hobby operating system written from scratch.

See [ROADMAP.md](ROADMAP.md) for the order of upcoming work.

---

# Current Focus

**Kernel development with full OS/QEMU testing**

The bootloader and 32-bit kernel foundation are working. Development is now focused on building the kernel's core subsystems while continuously testing the complete OS in QEMU.

UI, graphics, and hardware/video functionality remain in the source tree for testing and development, but they are **not counted as completed kernel milestones**.

## Kernel Development Progress

- [x] Boot sector
- [x] Two-stage bootloader
- [x] LBA disk loading
- [x] Kernel loaded at `0x10000`
- [x] A20 enabled
- [x] GDT
- [x] 32-bit protected mode
- [x] 32-bit kernel entry
- [x] C kernel execution
- [x] Kernel linking
- [x] Kernel status foundation
- [x] Kernel panic foundation
- [x] BIOS E820 memory-map detection
- [x] Kernel-end linker symbol
- [x] Kernel memory boundary alignment
- [x] Initial bump allocator
- [x] Basic page allocation
- [x] Proper physical page-frame allocator
- [x] Page freeing
- [x] Reserved-memory tracking
- [x] Kernel heap (`kmalloc` / `kfree` / `krealloc` / `kcalloc`)
- [x] Interrupt / exception infrastructure
- [x] Timer
- [x] Interrupt-driven keyboard
- [x] Process / task foundation
- [x] Virtual memory (paging, higher-half kernel at `0xC0000000`)
- [x] System calls (`int 0x80`)
- [x] Boot splash and home screen (editor, calculator, processes, diagnostics, restart)
- [x] User/kernel isolation
- [x] Locks, keyboard input for programs, shared console
- [x] Wall clock (RTC) and `time` system call
- [x] ATA disk driver (PIO) and block device layer
- [x] FAT12/16/32 filesystem, read only
- [x] Virtual filesystem and file system calls (`open`, `read`, `close`, `stat`, directory listing)
- [x] Creating, writing and deleting files (`create`, `write`, `delete`)
- [x] Folders and renaming (`mkdir`, `mv`)
- [x] C library for programs (strings, `printf`, `malloc`, system call wrappers)
- [x] Command shell (`ls`, `cat`, `echo`, `ps`, `mem`, `clear`, `reboot`, programs by name)
- [x] Editor and home menu as programs; the editor opens and saves files
- [x] Boot flow: `os.bin` alone carries the programs and boots to the home menu
- [x] Floating point in programs (x87 and SSE state per thread, `%f` in their `printf`)
- [x] Booting from a USB stick through BIOS ([how to](Docs/RealPC.md); tested in QEMU, real PC pending)
- [x] UEFI boot: the same `os.bin` also starts on 64-bit UEFI PCs, Secure Boot off (tested in QEMU)
- [x] AHCI disk driver: SATA disks with DMA, behind the same block device layer (tested in QEMU)
- [x] USB keyboard and mouse through xHCI, for PCs without PS/2 (tested in QEMU)

---

# Development Rule

The project is currently being developed **kernel-first**.

Every kernel subsystem is developed and tested through the complete boot path:

```text
Bootloader
    |
32-bit Protected Mode
    |
C Kernel
    |
Kernel Subsystem
    |
OS Environment
    |
QEMU Test
```

Existing UI, graphics, editor, and OS-startup code can be used as the test environment, but their functionality does not advance the kernel roadmap.

---

# Architecture

Current development architecture:

```text
BIOS
 |
Stage 1
 |
Stage 2
 |
A20 + GDT
 |
32-bit Protected Mode
 |
C Kernel
 |
+----------------------+
| Kernel               |
|                      |
| Memory               |
| Interrupts           |
| Timer                |
| Processes            |
| Virtual Memory       |
| Syscalls             |
+----------------------+
 |
OS Test Environment
 |
QEMU
```

Long-term architecture:

```text
Applications
     |
System Calls
     |
+-----------------------------+
|           Kernel            |
|                             |
| Process / Scheduler         |
| Memory Management           |
| Virtual Memory              |
| Filesystem                  |
| IPC                         |
| Security                    |
| Networking                  |
+-----------------------------+
     |
Device Drivers
     |
Hardware
```

---

# Roadmap

## Phase 0 — Development Foundation

### Milestone 0 — Toolchain

- [x] NASM
- [x] i686-elf GCC
- [x] CMake
- [x] Ninja
- [x] Git
- [x] QEMU
- [x] Automated build script

---

# Phase 1 — Boot System

## Milestone 1 — Boot Sector

- [x] BIOS boot sector
- [x] `0x7C00` entry point
- [x] Boot signature
- [x] Preserve boot drive
- [x] Load Stage 2

## Milestone 2 — Two-Stage Bootloader

- [x] Stage 1
- [x] Stage 2 at `0x8000`
- [x] BIOS disk access
- [x] LBA disk loading
- [x] Kernel loading at `0x10000`

## Milestone 3 — Protected Mode

- [x] A20
- [x] GDT
- [x] Code segment
- [x] Data segment
- [x] Protected-mode transition
- [x] 32-bit stack
- [x] Jump to kernel

## Milestone 4 — C Kernel

- [x] Kernel entry assembly
- [x] `kernel_main()`
- [x] C kernel foundation
- [x] Kernel linking
- [x] Kernel status system
- [x] Kernel panic foundation

---

# Phase 2 — Kernel Architecture

## Milestone 5 — Kernel Core

- [x] Kernel initialization path
- [x] Kernel status system
- [x] Kernel panic system
- [x] Kernel logging
- [x] Shared console (screen and serial, one writer per line)
- [ ] Kernel configuration
- [ ] Kernel subsystem registration
- [ ] Kernel-wide initialization ordering

Target structure:

```text
kernel/
├── kernel.c
├── kernel.h
├── kernel_panic.c
├── kernel_panic.h
├── kernel_status.h
└── memory/
```

---

## Milestone 6 — Physical Memory Management

- [x] BIOS E820 memory-map detection
- [x] Memory-map structure
- [x] Kernel-end linker symbol
- [x] Kernel memory boundary alignment
- [x] Initial usable-region detection
- [x] Initial bump allocation
- [x] Basic page allocation
- [x] Page-frame bitmap
- [x] Proper physical page allocator
- [x] Page freeing
- [x] Reserved-memory tracking
- [ ] Kernel memory protection

Physical memory layout:

```text
0x00009000  Video info from Stage 2
0x0000A000  E820 memory map from Stage 2
0x00010000  Kernel load address (.text, .rodata, .data, then .bss)
0x00080000  Limit for kernel + .bss (checked by the linker)
0x00090000  Kernel stack top (grows down)
0x00100000  Physical page bitmaps (sized to installed RAM)
```

Virtual memory layout (higher-half kernel, see `kernel/arch/i386/vm_layout.h`):

```text
0x00000000 - 0xBFFFFFFF  User space (3 GiB), unmapped for now
0xC0000000 - 0xEFFFFFFF  Direct map of physical 0 - 768 MiB
                         (kernel runs at 0xC0010000 = physical 0x10000)
0xF0000000 - 0xF7FFFFFF  Kernel heap (128 MiB, grows on demand)
0xF8000000 - 0xFFBFFFFF  Device memory (framebuffer, ...)
```

`kernel_entry.asm` turns paging on with a temporary directory of 4 MiB
pages, jumps to the higher half and calls `kernel_main`. `paging_initialize`
then builds the real kernel directory, which has no low mappings at
all, so null and other stray low pointers raise a page fault.

---

## Milestone 7 — Kernel Heap

- [x] Heap initialization
- [x] Heap region management
- [x] Small allocations
- [x] Free blocks
- [x] Block coalescing
- [x] Heap integrity checks
- [x] Allocation failure handling

---

## Milestone 8 — Interrupt & Exception Foundation

- [x] IDT
- [x] Interrupt descriptors
- [x] CPU exception entry
- [x] General Protection Fault
- [x] Page Fault
- [x] Double Fault
- [x] Common interrupt handler
- [x] Interrupt controller setup

---

## Milestone 9 — Timer

- [x] PIT initialization
- [x] Timer IRQ
- [x] Tick counter
- [x] Timekeeping (uptime in ticks and milliseconds)
- [x] Timer abstraction (`timer_ticks`, `timer_uptime_ms`, `timer_sleep_ms`)

---

## Milestone 10 — Keyboard Interrupts

- [x] Keyboard IRQ
- [x] Interrupt-driven keyboard driver
- [x] Input queue
- [x] Key events
- [x] Replace polling-based application input

Target:

```text
Keyboard
   |
IRQ
   |
Keyboard Driver
   |
Input Queue
   |
OS / Applications
```

---

## Milestone 11 — Process & Task Foundation

- [x] Task structure (kernel threads)
- [x] Process structure
- [x] Process IDs
- [x] Context storage
- [x] Context switching
- [x] Scheduler foundation (preemptive round-robin, sleep, join, idle thread)
- [x] Wait queues, mutexes and semaphores
- [ ] Process states
- [x] Process creation
- [x] Process termination

---

## Milestone 12 — Virtual Memory

- [x] Paging
- [x] Page directory
- [x] Page tables
- [x] Virtual-to-physical mapping
- [x] Kernel address space (higher half at `0xC0000000`)
- [x] Page faults
- [x] User address space

---

## Milestone 13 — System Calls

- [x] Syscall mechanism
- [x] Process syscalls
- [ ] Memory syscalls
- [x] Console syscalls
- [x] Input syscalls
- [x] Time syscalls
- [ ] File syscalls

Architecture:

```text
User Application
       |
   System Call
       |
     Kernel
       |
    Hardware
```

---

## Milestone 14 — User / Kernel Isolation

- [x] Ring 3
- [x] User processes
- [x] Kernel/user separation
- [x] Protected memory
- [x] Syscall boundary
- [x] Process isolation

---

# Phase 3 — Hardware & Drivers

These components are important for the OS, but they are **not counted as completed kernel functionality while the project is in kernel-first development**.

## Milestone 15 — Hardware Abstraction

- [x] Port I/O abstraction
- [ ] Device interface
- [x] Device discovery
- [x] PIC
- [x] APIC
- [x] PIT
- [ ] RTC / CMOS
- [x] PCI

## Milestone 16 — Display & Video

- [ ] VBE initialization
- [ ] Framebuffer
- [ ] Renderer
- [ ] Font system
- [ ] Video abstraction

## Milestone 17 — Input Hardware

- [ ] Keyboard driver
- [x] Mouse driver
- [ ] Input device abstraction

---

# Phase 4 — UI & Applications

UI and application functionality remains available as the OS test environment, but it is intentionally **unchecked in the kernel roadmap** until the underlying kernel architecture is mature.

## Milestone 18 — UI System

- [ ] UI abstraction
- [ ] UI backend
- [ ] Framebuffer backend
- [ ] UI color system
- [ ] UI drawing API
- [ ] Panels
- [ ] Windows
- [ ] Text
- [ ] Layout system
- [ ] Screen system

## Milestone 19 — OS Startup

- [ ] Startup layer
- [ ] Startup logo
- [ ] Main menu
- [ ] Menu navigation
- [ ] Application launch

## Milestone 20 — Application Framework

- [ ] Application abstraction
- [x] Application entry point
- [ ] Application lifecycle
- [x] Application loading
- [x] Application termination
- [x] Application isolation

## Milestone 21 — Editor

- [ ] Text editing foundation
- [ ] Cursor
- [ ] Selection
- [ ] Navigation
- [ ] Clipboard
- [ ] Undo / redo
- [ ] File loading
- [ ] File saving
- [ ] Window integration

---

# Phase 5 — Storage

## Milestone 22 — Disk Driver

- [x] Disk abstraction
- [x] ATA / IDE or AHCI
- [x] Sector read
- [x] Sector write
- [x] Disk identification
- [x] Block device layer
- [x] Disk cache
- [x] Disk waits by time, with retries

## Milestone 23 — Filesystem

- [x] Filesystem abstraction
- [x] File structure
- [x] Directory structure
- [x] File creation
- [x] File deletion
- [x] File reading
- [x] File writing
- [x] Open
- [x] Close

---

# Phase 6 — Shell

## Milestone 24 — Command Shell

Create:

```text
MyOS Shell
>
```

Initial commands:

- [ ] `help`
- [ ] `clear`
- [ ] `echo`
- [ ] `ls`
- [ ] `cd`
- [ ] `cat`
- [x] `mkdir`
- [ ] `touch`
- [ ] `rm`
- [ ] `pwd`
- [ ] `time`
- [ ] `mem`
- [ ] `ps`

---

# Phase 7 — GUI

## Milestone 25 — Window Manager

- [x] Framebuffer access for a display server
- [x] Window objects
- [x] Window stacking
- [x] Window focus
- [x] Active window
- [x] Mouse cursor
- [x] Window movement
- [ ] Window resizing
- [ ] Minimize
- [ ] Maximize
- [x] Close
- [x] Apps in windows (shell and editor)

---

# Phase 8 — Networking

## Milestone 26 — Network Stack

- [ ] NIC driver
- [ ] Ethernet
- [ ] ARP
- [ ] IPv4
- [ ] ICMP
- [ ] UDP
- [ ] TCP
- [ ] DNS
- [ ] DHCP

---

# Phase 9 — Security & System Services

## Milestone 27 — Security

- [ ] Permissions
- [ ] File ownership
- [ ] Process isolation
- [ ] Memory protection
- [ ] Syscall validation

## Milestone 28 — OS Services

- [ ] Init / system manager
- [ ] Device manager
- [ ] Process manager
- [ ] Filesystem service
- [ ] Input service
- [ ] Window manager
- [ ] Logging service

---

# Phase 10 — Developer Ecosystem

## Milestone 29 — Native Development

- [x] Standard C library (small: strings, `printf`, `malloc`, system calls)
- [ ] C runtime
- [ ] System headers
- [ ] Static libraries
- [ ] Executable format
- [ ] Application loader
- [ ] Native compiler/toolchain
- [ ] Debugging support

Long-term goal:

> Develop MyOS applications directly from MyOS.

---

# Phase 11 — Advanced Hardware

## Milestone 30 — Modern Hardware

- [ ] ACPI
- [ ] SMP / multiple CPU cores
- [ ] PCIe
- [x] USB (xHCI controller, ports only, no hubs)
- [x] USB HID (keyboard and mouse)
- [ ] Audio
- [ ] GPU acceleration

---

# Phase 12 — x86-64

## Milestone 31 — 64-bit MyOS

After the 32-bit architecture is mature:

- [x] 64-bit bootloader
- [x] PAE
- [x] Long mode
- [x] 64-bit GDT
- [x] 64-bit paging
- [x] 64-bit kernel: interrupts, threads and drivers
- [x] The 64-bit kernel runs the 32-bit programs
- [x] 64-bit syscall ABI
- [x] 64-bit applications
- [x] One `os.bin` with both kernels

---

# Phase 13 — MyOS 1.0

## Milestone 32 — Production OS

- [ ] Stable boot
- [ ] Stable kernel
- [ ] Memory management
- [ ] Interrupt system
- [ ] Processes
- [ ] Multitasking
- [ ] Filesystem
- [ ] Shell
- [ ] GUI
- [ ] Applications
- [ ] Security
- [ ] Documentation
- [ ] Release system

After 1.0:

- [ ] Networking
- [ ] User accounts
- [ ] Installer
- [ ] Recovery environment

---

# Project Structure

```text
MyOS/
├── boot/          bootloader
├── kernel/        cpu, interrupts, memory, scheduler, processes, system calls, diagnostics
├── drivers/       disk, input, rtc, serial, video
├── fs/            FAT filesystem
├── gui/           drawing, text, fonts
├── os/            boot splash, home screen
├── apps/          calculator (kernel), editor (program)
├── user/          programs loaded from disk
├── linker/
├── cmake/
├── tools/
├── Docs/
├── CMakeLists.txt
└── build.bat
```

---

# Current Status

MyOS boots in QEMU through the bootloader into the 32-bit C kernel and runs the kernel diagnostics (92 tests, all passing).

The kernel now has:

- Kernel-owned GDT and TSS
- Serial logging (COM1) with `kprintf`
- BIOS E820 memory map and a bitmap physical page allocator sized to installed RAM, with freeing and reserved-memory tracking
- A higher-half kernel at `0xC0000000` with 32-bit paging (map / unmap / translate), a direct map of RAM, and an unmapped lower 3 GiB ready for user programs
- A kernel heap (`kmalloc`, `kfree`, `krealloc`, `kcalloc`) with block splitting, merging, integrity checks and double-free detection, growing on demand through paging
- IDT, CPU exception handling with a crash screen (registers and CR2), and panic reporting
- PIC remapping, PIT timer at 100 Hz, interrupt-driven keyboard
- Ring 3 processes isolated from the kernel and each other, with system calls over `int 0x80`
- Key events with modifiers, queued by the keyboard interrupt; readers (kernel or program) sleep until one arrives
- Wait queues, mutexes and semaphores that block threads instead of spinning
- A console that programs share without mixing lines, on screen and serial
- A system clock (uptime) and `timer_sleep_ms`
- A real-time clock, and ATA disks read and written in PIO mode through a block device layer
- A FAT12, FAT16 and FAT32 filesystem (read, create, write, rename, delete, new folders) with long file names, on a whole disk or a partition
- A virtual filesystem with file system calls, and an ELF loader that runs programs from disk
- A small C library for programs: strings, `printf`, `malloc` on a growable heap, and the system calls
- A command shell, opened from the home screen, with built-in commands and programs started by name
- A home menu and a text editor that run as programs from disk, drawing through system calls
- A desktop (`display`) with windows moved by the mouse, running the shell and the editor
- Boot by legacy BIOS or UEFI (Secure Boot off) from the same image, and SATA disks on AHCI controllers
- `mkdir` and `mv` in the shell, a disk cache, and USB keyboard and mouse on xHCI controllers
- A 64-bit kernel beside the 32-bit one, both in one `os.bin`; the 64-bit kernel runs 32-bit and 64-bit programs
- Preemptive kernel threads: create, yield, sleep, exit and join, scheduled round-robin on every timer tick, with an idle thread

The OS, graphics, UI, and editor code are retained as the current testing environment.

**v0.10, one `os.bin` with a 32-bit and a 64-bit kernel, is complete (see [ROADMAP.md](ROADMAP.md)).**

---

# Build

The project uses a cross-compilation toolchain:

- i686-elf-gcc for C compilation
- NASM for assembly
- ld for linking
- objcopy for binary conversion
- CMake for build configuration
- Ninja for builds
- QEMU for testing

Build the OS with:

```powershell
.\build.bat
```

This needs both `x86_64-elf-gcc` and `i686-elf-gcc`: `os.bin` holds a 32-bit and a 64-bit kernel, each with its programs. A 64-bit PC starts the 64-bit one, which also runs 32-bit programs; a 32-bit PC, by BIOS, starts the 32-bit one. UEFI always starts the 64-bit kernel. `.\build.bat 32` starts the same image on a 32-bit processor. Setting byte 2559 of `os.bin` to 1 makes BIOS startup use the 32-bit kernel on any PC.

`build.bat` starts QEMU with `-serial stdio`, so the kernel log appears in the terminal. Kernel diagnostics end with a line like:

```text
TESTS DONE: 92 passed, 0 failed
```

## Automated tests

Every pull request and every push to `main` runs the **QEMU tests** GitHub Actions workflow (`.github/workflows/qemu-tests.yml`, check name `qemu-tests`). It builds MyOS on Linux, boots it headless in QEMU on a 64-bit and a 32-bit processor, with a scratch disk as the second drive, with 128 MB, 16 MB and 3 GB of RAM, then with FAT12, FAT16 and FAT32 volumes made by `mkfs.fat` and `mtools`, and passes only if the serial log reports `TESTS DONE: N passed, 0 failed` with no panic or CPU exception. It also checks the volume with the programs inside `os.bin`.

Run the same check locally (Linux, macOS or WSL):

```sh
tools/qemu-test.sh build-cmake/os.bin 128M            # 32-bit kernel
KERNEL=64 tools/qemu-test.sh build-cmake/os.bin 128M  # 64-bit kernel
```

The CMake build itself has no Windows-only steps; on Linux or macOS run the same `cmake` commands as `build.bat` with `i686-elf` and `x86_64-elf` cross toolchains.
