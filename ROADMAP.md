# MyOS Roadmap

This file gives the **order** of work. The README checklist (Milestones 1 to 32) stays the feature list; each step below names the README items it ticks.

## How it works

- Each version below is one GitHub milestone.
- Each numbered step is one GitHub issue and one pull request.
- A step is done when its tests are in the kernel diagnostics, CI (`qemu-tests`) is green, it passes on the Windows test PC, and the README checklist is ticked in the same PR.

## Design choices

- Higher-half kernel first in v0.2: programs need the lower addresses.
- FAT for the filesystem: the disk image can be filled from Windows and Linux.
- Stay 32-bit (i686) until after v0.7.

## v0.1 Foundation (done)

Startup fix, serial logging and `kprintf`, own GDT/TSS, crash screen, E820 fix, paging, RAM-sized page allocator, `kmalloc`/`kfree`, CI boot tests, system clock and `sleep`, preemptive kernel threads (PRs #2 to #7).

## v0.2 User mode and system calls (done)

Goal: A program runs in ring 3, talks to the kernel only through system calls, and cannot crash the kernel. README Milestones 11, 12, 13 and 14.

1. **Higher-half kernel.** Move the kernel to 0xC0000000 so the lower 3 GB is free for programs. Give the heap a fixed virtual address, which also removes the future clash with device memory (PCI/APIC MMIO).
2. **Processes.** Process structure with a PID, its own page directory and a list of threads. Process create and exit; the kernel frees every page a process owned.
3. **Ring 3 entry.** Enter user mode with `iret`, with the TSS kernel stack (esp0) switched per thread.
4. **System call gate.** `int 0x80` with a call table. First calls: `exit`, `write` (screen and serial), `sleep`, `getpid`, `yield`, `uptime`.
5. **User/kernel isolation.** A user page fault, or a bad pointer passed to a system call, kills that process and not the kernel. Tests prove it: a test program that reads kernel memory is killed and the next test still runs.

Done when: Two user programs, built into the kernel image for now, print in turn while the diagnostics keep passing.

## v0.3 Synchronisation and input (done)

Goal: Threads and processes wait for each other and for the keyboard without busy loops. README Milestones 10 and 13.

1. **Wait queues, mutexes and semaphores.** Threads block and wake instead of spinning.
2. **Keyboard to processes.** Key events (press, release, modifiers) go into a queue; a `read` system call blocks until a key arrives.
3. **Shared console.** A text console that several processes can use safely, on the framebuffer and on serial.
4. **Wall clock.** Read the date and time from the RTC (CMOS), with a `time` system call.

Done when: A user program reads typed keys through a blocking `read` system call, and no kernel code busy-waits.

## v0.4 Disk, files and loading programs (done)

Goal: Programs live as files on the disk and the kernel loads them. README Milestones 20, 22 and 23.

1. **ATA disk driver.** PIO mode (QEMU and most older PCs), sector read and write, and a block device layer.
2. **FAT filesystem (read only).** FAT so the disk image can be filled from Windows and Linux with normal tools.
3. **Virtual filesystem.** `open`, `read`, `close`, `stat` and directory listing as system calls.
4. **ELF program loader.** Programs are built separately and loaded from disk into their own address space.
5. **FAT write support.** Create, write and delete files.

Done when: The kernel loads a program from a FAT disk and runs it in its own address space.

## v0.5 Shell and first apps (done)

Goal: MyOS boots to a shell, and the old menu and editor run as real programs. README Milestones 19, 20, 21 and 24.

1. **Small C library.** Strings, `printf`, memory and system call wrappers for programs.
2. **Shell.** Commands such as `ls`, `cat`, `echo`, `ps`, `mem`, `clear`, `reboot`, and starting programs by name.
3. **Move editor and menu out of the kernel.** Turn them into user programs that use the file system calls.
4. **Boot flow.** Kernel starts, runs the diagnostics if asked, then starts the shell.

Done when: Booting MyOS ends at a shell prompt that can start the editor from disk.

## v0.6 Hardware

Goal: Run on more machines and use more devices. README Milestones 15, 16 and 17.

1. **PCI scan.** Enumerate PCI devices.
2. **PS/2 mouse.** Interrupt-driven mouse driver with an input-device abstraction.
3. **APIC.** Local APIC timer and IO-APIC, replacing the PIC and PIT where present.
4. **Boot on a real PC.** Boot from a USB stick and document what works.

Done when: MyOS boots on at least one real PC from USB, with notes on what works.

## v0.7 Graphics desktop

Goal: Windows and the mouse in user space. README Milestones 18 and 25.

1. **Framebuffer access for a display server.** One user program owns the framebuffer.
2. **Window manager.** Moving windows and mouse focus.
3. **Apps in windows.** Shell and editor running in windows.

Done when: The shell and editor run in movable windows driven by the mouse.

## v0.8 Newer PCs

Goal: MyOS starts and finds its disk on PCs without legacy BIOS. README Milestones 2 and 22.

1. **UEFI boot.** Our own UEFI loader next to the BIOS one: screen setup and memory map from UEFI. The kernel stays 32-bit. Secure Boot must be off.
2. **AHCI disk driver.** SATA disks with DMA, behind the existing block device layer, found by the PCI scan.

Done when: MyOS boots in QEMU with UEFI firmware and reads and writes files on an AHCI disk, and BIOS boot still works.

## v0.9 Folders, disk cache and USB input

Goal: folders and renaming work, repeated disk reads are faster, and MyOS is usable on PCs without PS/2. README Milestones 2, 22 and 23.

1. **Folders and file renaming.** Create folders, rename files, and use paths, from system calls and the shell.
2. **Disk cache.** Keep recently read sectors in memory, behind the existing block device layer.
3. **USB keyboard and mouse.** USB host controller driver and HID keyboard and mouse input.

Done when: a folder can be created and a file renamed from the shell, a file read a second time comes from memory, and a USB keyboard and mouse work in QEMU with PS/2 input unused.

## v0.10 Files you can trust

Goal: Saved files survive disk errors and slow disks, and every basic file operation is there. README Milestones 22, 23 and 24.

1. **Disk waits by time, with retries** (#84). Wait for a disk by the clock instead of a number of status reads, and retry before reporting an error. A pause of about half a second in QEMU makes a save fail today, the likely cause of the `editor_files` failures in CI.
2. **Safe saving and clear disk errors** (#85). Saving never loses the old file: write the new one first, then swap. Report a disk error as a disk error, not as "not found".
3. **Clock and programs run during disk work** (#86). System calls that wait for the disk no longer keep interrupts off, so the clock and other programs keep going.
4. **Move and delete folders, append, `rm`, `cd`, `pwd`** (#87). Move a folder to another folder, delete an empty one, add to an existing file, and give the shell `rm`, `cd` and `pwd`.

Done when: a save that fails keeps the old file, a disk that pauses for a few seconds loses nothing, and folders can be moved and deleted from the shell.

## v0.11 Programs can't hurt the system

Goal: A faulty or greedy program can be stopped and can't take the system down. README Milestones 6 and 14.

1. **Guarded kernel stacks and read-only kernel code** (#88). An unmapped page under each kernel stack, a separate stack for the double fault handler so an overflow reaches the crash screen, and write protection for kernel code.
2. **Memory limits** (#89). A limit on the memory each program takes, with some kept back for the kernel.
3. **Ctrl+C and closing windows** (#90). Ctrl+C in the shell ends the running program, and closing a window always ends its program, even one that makes no system calls.

Done when: a kernel stack overflow shows the crash screen, a program that asks for all memory is refused while the rest keeps working, and Ctrl+C ends a stuck program.

## v0.12 Prove it

Goal: Automatic tests show that the kernel survives what v0.10 and v0.11 protect against.

1. **Disk failure and full memory tests** (#91). Make the disk fail and memory run out at many different points; nothing may crash or leak.
2. **Random system call test** (#92). A program sends random bad system calls; the kernel must survive all of them.
3. **Power-cut tests** (#93). Stop QEMU in the middle of a write, then check the disk and the files on it.
4. **Overnight run** (#94). Start programs and save files for 8 hours, watching memory and files. Runs every night.

Done when: all four kinds of test run automatically and pass.

## v1.0 Stable kernel

Goal: A complete and stable kernel: stable in QEMU, not tested on real hardware unless #29 is done by then. Bug fixes and documentation only.

1. **Freeze, documentation and release** (#95). Fix what the tests find, bring the documentation up to date, and release.

Done when: seven overnight runs in a row pass, CI has no unexplained failure in that time, and no known bug can crash the kernel or lose data.

## After v1.0

Multi-core, networking (README 26), user accounts (27), OS services (28), native development (29), 64-bit (31), and an installer and recovery environment. Multi-core comes first after v1.0: the kernel protects its data by turning interrupts off, which only works with one core, so it changes almost every part.
