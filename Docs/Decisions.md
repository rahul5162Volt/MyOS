# Decisions

| Decision | Why |
| --- | --- |
| Own two-stage BIOS bootloader | Already works; learning the boot path is part of the project. |
| Stay 32-bit until after v0.7 | Finish a whole small OS before a port. |
| v1.0 has a 32-bit and a 64-bit kernel from one source tree, built in v0.10, before the stability milestones | Rahul wants both; stack, memory and system call protection depend on the processor mode and would otherwise be built twice. |
| One image holds both kernels and startup picks; the 64-bit kernel also runs 32-bit programs, not the other way around | Nothing for the user to choose, and today's programs test the new kernel early. |
| Processor code lives in `kernel/arch/<name>/`; the build picks one with `MYOS_ARCH`, and shared code includes its `cpu.h` and `vm_layout.h` by plain name | One source tree for two kernels without `#ifdef`s in shared code. |
| The paging, thread and frame interfaces pass addresses as `uintptr_t`; system call arguments are still cut to 32 bits | Today's programs are 32-bit; 64-bit programs (#101) widen them. |
| Higher-half kernel at `0xC0000000` before user mode | Programs need the lower 3 GiB. |
| FAT for the first filesystem | Disk images can be filled from Windows and Linux. |
| Kernel heap at a fixed address (`0xF0000000`) | Cannot clash with device memory mappings. |
| Each process is waited for exactly once | Simple ownership; no parent/child links yet. |
| A CPU exception in ring 3 ends the whole process | The only way a program can end before system calls exist, and the kernel must survive it. NMI, double fault and machine check still halt. |
| Interrupt stubs save and reload DS/ES/FS/GS | A program can load a null selector; the kernel must not run with it. |
| System calls: number in `eax`, arguments in `ebx`/`ecx`, result in `eax` | The usual i386 convention; numbers are our own. |
| `write` takes at most 128 bytes and runs with interrupts off | Lines from two programs don't mix, and no clock tick is lost. |
| `exit` keeps the low 8 bits of the code | A program can't pose as one ended by a CPU exception. |
| Boot goes to a keyboard-only home screen; test pages are under Diagnostics and open by themselves on a failure | A usable first screen; mouse and windows wait for v0.7. |
| The 64-bit kernel is linked at -2 GiB and maps RAM separately at `0xFFFF800000000000` with 2 MiB pages | The usual layout for `-mcmodel=kernel`; RAM above 4 GiB can be added without moving anything. |
| The 64-bit kernel has two entries: 32-bit for stage 2, 64-bit for the UEFI loader, which loads its own page tables before copying | UEFI stays in long mode; the firmware's tables may lie where the kernel goes. Five-level firmware takes the 32-bit entry. |
| The 64-bit kernel runs today's programs in compatibility mode, through the same `int 0x80` and `syscall.c` | The programs need no change; only the processor code differs. |
| The 64-bit build makes the programs with a second, i686-elf build of the same tree (`cmake/user32.cmake`) | They are byte for byte the 32-bit build's. `x86_64-elf-gcc -m32` usually has no 32-bit libgcc. |
| The 64-bit interrupt entry saves and restores DS, ES, FS and GS, as the 32-bit one does | A program may load them; another thread must not change them. |
| In the 64-bit kernel a program's memory ends at `PROGRAM_SPACE_END` (3 GiB), as in the 32-bit kernel | Today's 32-bit programs run unchanged (#100). |
| Calculator uses whole numbers (64-bit) with remainders | FPU registers are not saved on a thread switch yet. |
| Text is JetBrains Mono (OFL), pre-rasterized with 4-bit anti-aliasing by `tools/gen_font.py`; same character grid as before | Easier to read; no font engine in the kernel and no layout changes. |
| A bad pointer in a system call ends the process, like a page fault | It is what would have happened had the program touched it itself, and a broken program cannot ignore it. |
| The keyboard interrupt queues key events with the modifiers as they were at that key; one queue for the system | Typing ahead keeps the right case and Ctrl state. Which process gets the keys waits for the shell. |
| `read_key` returns one event packed into `eax`, not through a buffer pointer | Nothing to validate, and no event is lost to a bad pointer. A general `read` comes with files (v0.4). |
| One source folder per subsystem, not per file, about two levels deep, created when its code arrives | Many tiny folders made files hard to find and every one needed an include path. |
| Mutexes and semaphores hand over to the longest waiter | Fair, and a thread that keeps relocking can't starve the others. |
| A thread that ends releases its mutexes and passes on an unused semaphore unit | Killing a process must not deadlock the rest of the kernel. |
| Short kernel critical sections (heap, console) still turn interrupts off | They never block, and interrupt handlers use them. |
| A console line has one writer; another writer or `kprintf` ends an unfinished line | No mixed lines, and prompts without a newline still show at once (a line buffer per program would hold them back). |
| `clang-format` sets the layout; `STYLE.md` has the rules a tool can't check | The code had two styles. |
| The older GUI (windows, layout, viewport) was deleted | Nothing started it; v0.7 will design its own, and git history keeps the old one. |
| An editor change that would not fit is refused whole; it never drops text | Lines are fixed at 80 columns and the document at 25 lines. |
| The clock is read from the CMOS chip each time and shown as stored, with no time zone; QEMU is started with `-rtc base=localtime` | Matches the PC's own clock; time zones need settings, and there is no disk to keep them. |
| `time` returns seconds since 1970, unsigned, 0 if unreadable | A familiar format that lasts until 2106. |
| Disks are polled in PIO mode with 28-bit LBA; the disk interrupt is off | Simplest thing that works in QEMU and on older PCs; DMA and interrupts can come if speed matters. |
| Filesystems use `block_device_t`, never a disk driver | AHCI or USB can be added without touching them. |
| The disk tests write only to a disk that starts with `MYOS SCRATCH DISK` | A test must never overwrite a real drive; without the scratch disk they are skipped. |
| A disk write returns after the drive's cache is flushed | Power off right after a save must not lose it. |
| The FAT driver reads FAT12, FAT16 and FAT32 with long names, on a whole disk or the first FAT partition | Disks filled by Windows or Linux can be any of these. |
| The test FAT volume is a partition on the scratch disk, written out in NASM; CI also boots with volumes made by `mkfs.fat` and `mtools` | The Windows build needs no new tools, and the ATA driver sees only two drives. CI still checks what other tools write. |
| The VFS has one volume at `/` and no mount table | One disk volume is all there is; a filesystem is a table of functions, so a second one can be added. |
| Open files live in a per-process table behind a mutex | Threads can share handles without one closing a file another is reading; everything goes with the process. |
| File calls run with interrupts off and `read` returns at most 2 KiB | A thread can't be killed halfway through a disk transfer, and each call stays short. |
| A system call's results go only to memory the program may write | The loader's copy ignores read-only pages; a program must not use a call to write its own code. |
| Programs are static ELF32 executables linked at 4 MiB, with code and data on separate pages | No relocation or dynamic linker needed, and code stays read-only. |
| The loader reads the whole file into the kernel heap first (1 MiB limit) | Simple, needs no seeking, and a bad file is checked against its real size. |
| A program's stack is 64 KiB at the top of its space, with unmapped pages above and below | An overflow faults instead of overwriting data. |
| Test programs take fixed 32 KiB slots on the NASM-built test volume | NASM can't size the FAT chain from the file, and the Windows build needs no new tools. |
| A file is written only through a handle from `create`, which empties it; writes go at the end | Enough to save files, with no seek, open flags or partial overwrite to get wrong. |
| A file that is open can't be created again or deleted | Another handle never reads clusters that have been freed and reused. |
| One lock for the whole VFS | A write changes the table and directories every other call reads; there is only one volume. |
| FAT writes are ordered so a power cut leaves at worst unused clusters marked used | A repair tool can reclaim them; two files never share a cluster. |
| The FAT32 free-space hint is marked unknown, not maintained | Other systems recount it; a wrong number would be worse. |
| Programs link a C library of our own that reuses the kernel's string and formatting code | One copy to test; no outside dependency. |
| One heap call, `sbrk`, that only grows, up to 16 MiB | All `malloc` needs; the limit keeps one program from taking all memory. |
| One call, `run`, starts a program and waits for it; no PIDs to wait on | The shell runs one program at a time, so there are no orphans and only one program reads the keys. Background jobs would need separate start and wait calls. |
| The shell is a ring-3 program; a kernel screen starts it and draws the console | The shell already is what step 4 boots into; drawing stays in the kernel until there is a terminal. |
| Shell commands are built in, not separate programs | Fewer test-disk slots, and `ps` and `mem` are one call each. |
| Programs draw with two calls, filled rectangle and text; `screen_kit` is built again on top of them for programs | Enough for every current screen, nothing to map or validate but a string, and one copy of the look. |
| The menu is a program; it ends with a code to ask the kernel for a screen that is still in the kernel | Those screens can't run inside a system call, which has interrupts off. |
| Without `/bin/menu.elf` the kernel shows a short screen with diagnostics and restart | `os.bin` alone must still boot; step #25 puts the programs on the boot disk. |
| The editor works on a file (`/notes.txt` unless named) and refuses one it can't hold whole | A program's memory ends with it, and saving a cut file would lose text. |
| The editor's tests run inside the program (`edit --selftest`) | The editor is no longer part of the kernel image. |
| The programs are on a FAT12 volume inside `os.bin`, listed in its partition table | One file boots the whole system; the shell and editor need no second disk, and saved files stay on it. |
| NASM lays out that volume; the build passes it the program sizes | No new tools on Windows, and no fixed size per program. |
| Keyboard and mouse share one event queue type and a device list, but keep their own event types | One sleeping and wake-up path to test; a key and a movement have nothing else in common. |
| A missing PS/2 mouse is not a failed test | A real PC without one must still boot clean; CI checks that QEMU's mouse starts. |
| Boot ends at the home menu with Shell highlighted, not inside the shell; diagnostics run on every boot | Keeps the approved home screen, and CI reads the test report without extra input. |
| PCI is read through configuration ports `0xCF8`/`0xCFC`, trying every bus, once at boot | Works on any PC this kernel boots on, needs no ACPI tables and no walking of bridges. |
| The APIC is used when the CPU and the ACPI MADT offer it, else the PIC and PIT stay | Old PCs and odd firmware still boot; CI boots both ways. |
| The local APIC timer is measured against PIT channel 2, polled | Its frequency differs between PCs, and polling needs no interrupts. |
| APIC interrupts keep the PIC's vector numbers, and its timer arrives as IRQ0 | Handlers and counters don't care which controller delivered. |
| Floating-point registers are saved and restored on every thread switch | Simple and leaks nothing between programs; lazy switching saves little and has had CPU leaks. |
| The kernel is built with `-mgeneral-regs-only` | It can't touch a program's registers by accident, so system calls and interrupts need not save them. |
| `%f` is in the programs' `printf` only, rounding halves up, below 2^64 | The kernel has no floating point; enough to show results without a math library. |
| AHCI is polled, one command at a time, through one 64 KiB DMA buffer | Callers' memory need not be fit for DMA; interrupts and queuing need threads that wait for disks. |
| AHCI disks need 48-bit LBA and 512-byte sectors, and are cut at 2 TiB | Every SATA disk in use has the first; the block layer counts 512-byte sectors in 32 bits. |
| UEFI boot and AHCI come after the v0.7 desktop (v0.8) | Finish the desktop first; a newer target PC could move UEFI earlier. |
| The UEFI loader is written in NASM, PE headers included | The Windows build needs no second compiler or new tool. |
| One `os.bin` boots BIOS and UEFI: the loader is a file on the boot volume, the kernels are in its reserved sectors | One file to write to a stick or release; both loaders read fixed sectors, so they need no FAT code, and nothing on MyOS can delete a kernel. One copy serves both, which leaves room for two kernels. |
| The UEFI loader hands the kernel what stage 2 does, at the same addresses, plus the ACPI pointer | The kernels have no UEFI code. |
| On a UEFI screen without 1024x768, the picture is centered in a larger mode | Real PCs often offer only their own resolution; the GUI assumes 1024x768. |
| Stage 2 copies the boot volume to RAM through the BIOS | A USB stick boots and runs programs with no USB driver; saves are lost until there is one. |
| The window manager is part of the display server and draws into a back buffer, copying only what changed | No protocol between two programs before apps need one, and nothing is seen half drawn. |
| The display server draws text with the kernel's font sources, built a second time | The drawing calls write to the screen, not to the back buffer; one copy of the font code. |
| The focused window is the front one; a click focuses, a title bar drags | One rule, and no second order to keep. |
| Only the boot disk's volume is ever mounted; a disk must match the copy in RAM | On a real PC the first FAT disk may be the user's own, or an old MyOS install. |
| A display server gets the framebuffer mapped into its own memory, and holds it until it ends | It can draw any pixels at full speed; one holder means nothing draws over it, and there is no release call to get wrong. |
| Mapped screen pages are marked shared: not freed with the process, and refused as system call memory | They are not RAM the process owns, and the kernel can't reach them through its direct map. |
| A program in a window is an ordinary process whose output and keys go through the kernel: printing and draw calls are queued for the display server, which draws them | The shell, the editor and programs started from them work in windows without knowing how windows are drawn; no shared memory or second drawing library. |
| Closing a window ends its programs at their next system call | A thread waiting in `run` for a child must still collect it; one that never calls the kernel keeps running unseen. |
| Keys go to the front window; Ctrl+Q leaves the desktop, and Esc only when no program is in front | The editor already uses Esc. |
| Renaming removes the old name before writing the new one, after reserving its place | Power lost in between loses a name but never leaves two files sharing clusters. |
| The disk cache sits in the block layer and is write-through: every write still reaches the disk and is flushed before it returns | Filesystems and drivers don't change, and power off right after a save loses nothing. |
| Only registered disks are cached, not the RAM copy of the boot volume; transfers over 32 KiB pass through | Registered devices live for good, so no sector outlives its disk; a long read would push out everything else. |
| One cache lock, held across the disk transfer | A read can't put old data back after a write; the drivers take turns anyway. |
| `mv` can move files between folders, but a folder can only be renamed where it is | Moving a folder needs its `..` changed and loops ruled out; nothing needs it yet. |
| v1.0 is a complete, stable kernel on one core; multi-core, networking, accounts and an installer come after it | Multi-core changes how every part protects its data, which works against getting it stable first. |
| USB support is xHCI only, for boot-protocol keyboards and mice on the controller's own ports | Current PCs have xHCI; the boot protocol needs no report parser. Hubs can follow. |
| xHCI is polled once a tick by a kernel thread | PCI interrupts aren't routed; 10 ms is fast enough for typing and pointing. |
| USB keys become the PS/2 scancodes and go through the same keyboard code | Modifiers, Caps Lock and programs work the same with either keyboard. |
| Registers above 4 GiB are reached through a 4 MiB page (PSE-36) | UEFI may put a 64-bit BAR there, and this needs no PAE. |
| Disk drivers limit their waits by the processor's cycle counter, measured against the ticks at boot | System calls run with interrupts off, so ticks stand still; a count of status reads is not a length of time. |
| A wait lasts up to 10 s, and the block layer tries a failed transfer three times | A busy drive or host can pause for seconds. A whole write is repeated, flush included, as a failed flush may lose data. |
| 64-bit programs use `int 0x80` with the same numbers, registers and structs; only pointers are wider | One system call table and one C library for both; `syscall`/`sysret` would add a second entry path for speed nothing needs yet. |
| A 64-bit program's code and heap stay at the 32-bit addresses; its stack is just under the top of the lower half | Nothing else had to move, and every pointer to `argv` or a local is above 4 GiB, so one cut to 32 bits fails at once. |
| `os.bin` holds 32-bit programs in `/bin` and 64-bit ones in `/bin64`; a 64-bit kernel runs the `/bin64` one when asked for `/bin/...` | Both sets fit, and paths in programs and the shell stay the same on both kernels. |
| The x86_64 build makes the full image and builds the 32-bit half inside it | One command for the image; the nested build was already there for test programs. |
| A byte of stage 2 (byte 2559 of `os.bin`) forces the 32-bit kernel | Tests can set it in a copy of the image; no key to press or second image to build. |
