# Backlog

## RESUME HERE

v0.2 (user mode and system calls) is complete with user/kernel isolation (#12).

v0.3 is complete: locks (#13), keyboard to processes (#14), shared console (#15), wall clock (#16). Released as v0.3. v0.4 step 1, the ATA disk driver (#17), is done. FAT read only (#18) is done (`fs/fat.h`), and so is the virtual filesystem with its file calls (#19, `fs/vfs.h`). The ELF loader (#20, `kernel/process/program.h`) is done; only tests start programs so far. FAT write (#21) is done, which completes v0.4. Released as v0.4. v0.5 step 1, the programs' C library (#22, `user/lib/`), is done. The shell (#23, `user/sh.c`) is done. The editor and the home menu are programs (#24). The boot flow (#25) puts the programs on `os.bin`, which completes v0.5. Released as v0.5. v0.6 step 1, the PCI scan (#26, `drivers/pci/pci.h`), is done. The PS/2 mouse (#27, `drivers/input/mouse.h`) is done. APIC (#28, `kernel/interrupts/apic.h`) is done. Programs can use floating point (`kernel/cpu/fpu.h`). Booting from USB (#29) works in QEMU; how to try a real PC is in `Docs/RealPC.md`. v0.6 is released as tested in QEMU only; #29 stays open until someone tries a real PC. v0.7 step 1, the screen for a display server (#30, `user/display.c`), is done. The window manager (#31, `user/display/`) moves windows with the mouse; `display` in the shell starts it, Esc leaves. The shell and editor run in windows (#32), which completes v0.7. Released as v0.7. v0.8 step 1, UEFI boot (#65, `boot/uefi.asm`), is done, tested in QEMU with OVMF. v0.8 step 2, the AHCI disk driver (#66, `drivers/disk/ahci.h`), is done, tested in QEMU (`q35`). That completes v0.8. Released as v0.8. v0.9 step 1, folders and renaming (#77, `mkdir` and `mv` in the shell), is done; The disk cache (#78, `drivers/disk/block_cache.h`) is done. USB keyboard and mouse (#79, `drivers/usb/xhci.h`) is done, tested in QEMU. Disk waits by time, with retries (#84), is done, which completes v0.9. Released as v0.9. v0.10 step 1, the processor code in `kernel/arch/i386` behind `arch.h` (#97), is done. 64-bit startup and paging (#98, `build.bat 64`) is done; 64-bit interrupts, threads and drivers (#99) is done: `kernel/kernel.c` runs on both, and the 64-bit kernel passes the kernel, disk and file tests. 32-bit programs run on the 64-bit kernel (#100). The 64-bit kernel's own programs are 64-bit, and the 32-bit kernel refuses them (#101). One `os.bin` holds both (#102), which completes v0.10. Next: release v0.10, then v0.11 (#85).

## Bugs and gaps

- The boot volume has about 225 KiB free for the user's files, with both kernels and both sets of programs on it. When the kernels grow, the 1.44 MiB image (`boot/layout.inc`) has to grow too; the RAM copy at 1 MiB then runs into what is at 2 MiB.
- 64-bit programs still take 32-bit sizes in system calls, and have the same 16 MiB limits on heap and segments as 32-bit ones.
- No guard page or overflow check for kernel stacks in the 64-bit kernel either; only a double fault has its own stack.
- Windows have a fixed size (no resize, minimize or maximize), at most four run programs, and only the shell and editor have buttons.
- Closing the editor's window (its X) drops unsaved text without a warning (#112).
- A program that never makes a system call keeps running after its window is closed.
- Two editors on one file: the last save wins.
- Programs have no math library (`sqrt`, `sin`), and `printf` has only `%f` (no `%e`, `%g`).
- Floating-point registers are saved on every thread switch, used or not.
- The Calculator still works in whole numbers.
- No guard page under kernel stacks; an overflow corrupts the heap silently.
- Program output is drawn live on the Shell screen only; no scrollback beyond the last 36 lines.
- Nothing limits how much memory or how many threads a process takes.
- A thread killed while holding a mutex releases it; the data behind it may be half updated.
- System calls run with interrupts off. A blocking call sleeps; a slow one would need to enable them.
- One key queue for everything: any program can read keys. Fine while programs run one at a time.
- The shell has no working directory, command history, Ctrl+C or background jobs; a stuck program needs a restart.
- Files saved on `os.bin` are lost when it is rebuilt or replaced by a new release.
- Booting a real PC from USB (#29) is tested only in QEMU, by BIOS and by UEFI.
- USB: no hubs (so no keyboards behind a monitor or desktop hub), no EHCI or older controllers, only boot-protocol keyboards and mice, no Caps Lock light, no scroll wheel. An endpoint that reports an error stays stopped until the device is plugged in again. Never tried on real hardware.
- Deleting or renaming `/efi` or the files in it stops UEFI boot.
- Diagnostics run on every boot; there is no way to skip them.
- `run` loads the program with interrupts off.
- Disk transfers busy-wait and hold one lock; with interrupts off (in a system call) a large one would delay the clock. A dead disk now freezes the machine for up to 30 s per transfer (three tries of 10 s). File calls are limited to 2 KiB per read, but a long directory search or cluster chain still runs with interrupts off.
- One volume, at `/`, picked at boot: the first disk with a FAT volume. No mount call, no working directory, no seek.
- A file call reports a disk error during path lookup as "not found".
- A process that exits keeps its open files until it is waited for.
- IDE disks: only the primary channel, 28-bit LBA (128 GiB). SATA disks: at most four, up to 2 TiB, 512-byte sectors only. Controllers in RAID mode, NVMe and SATA hot-plug are not supported.
- AHCI copies every transfer through one 64 KiB buffer and polls; one command at a time.
- FAT names outside ASCII show as `?` and can only be opened by their short name.
- FAT reads and writes go one cluster per disk command. The disk cache (256 KiB, a fixed size, no read-ahead) saves rereads, but each write still flushes the drive, and appending walks the cluster chain from the start.
- Directories can't be removed or moved to another directory (only renamed), and the shell can't delete files. No seek or append to an existing file: `create` empties it.
- A long file write runs with interrupts off (2 KiB per call). A kernel thread killed in the middle of a write can leave a lost cluster.
- One lock for the whole filesystem, so file calls take turns.
- PCI devices are only listed: no BARs, interrupts or drivers. Only configuration mechanism #1.
- The heap only grows; freed memory returns to the system when the process ends. Programs have no `scanf` or line input yet.
- Interrupt controllers come from the ACPI MADT through the RSDT only: no XSDT, no MP tables, no x2APIC (any of these missing means the PIC). Only one processor is started. PCI device interrupts are not routed.

- Calculator, Processes and Diagnostics screens are still in the kernel.
- The editor saves by emptying the file and writing it again: a disk error in between loses the old text. It drops carriage returns and turns tabs into spaces.
- A program's drawing is not tied to a window: any program can draw anywhere, unless one has taken the whole screen.
- While a program holds the screen, other programs' drawing is dropped, and console output is kept but not shown.
- The mapped screen has no write combining set up, and can't be passed to a system call.
- No scroll wheel. A PS/2 mouse plugged in after boot is not found.
- The desktop's windows hold fixed text; they can't be closed, resized or added. It is started from the shell, not the home menu.
- The display server looks at the keyboard every 20 ms, as no call waits for keys and mouse together.
- Programs can only be started with a blocking `run`, so windows can't hold running apps yet (#32).

## Ideas

- `krealloc` with a size close to 4 GB wraps to zero and reports success. Only tests call it today.
