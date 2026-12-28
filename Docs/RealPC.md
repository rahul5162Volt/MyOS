# Running MyOS on a real PC

## What the PC needs

- BIOS boot ("Legacy" or "CSM"), or 64-bit UEFI with Secure Boot off. UEFI is tested only in QEMU.
- BIOS: a 1024x768, 32-bit video mode. UEFI: a screen of at least 1024x768; larger ones show MyOS in the middle.
- A PS/2 keyboard, or a USB keyboard plugged straight into a USB 3 (xHCI) port, not through a hub. PCs with only older USB controllers need the firmware's PS/2 emulation ("USB legacy support").

## Write the USB stick

**This erases the stick.** Use one with nothing on it you need.

1. Take `os.bin` from a build and name it `myos.img`.
2. On Windows, open [Rufus](https://rufus.ie), pick the stick under Device, pick `myos.img` with SELECT, press START. (balenaEtcher also works.)
3. If Windows then offers to format the stick, choose Cancel.

## Boot it

1. In the PC's setup, turn Secure Boot off and USB legacy support on (the firmware needs it to boot from the stick).
2. Plug the stick in, open the boot menu (often F12, F11, F9 or Esc at power on) and pick the stick. A "UEFI:" entry uses the UEFI loader, the other one BIOS.

## What to expect

- MyOS never mounts or writes the PC's own disks. It reads SATA (AHCI) and IDE disks to identify them and to find its own boot disk.
- Booted from USB, programs run from a copy in RAM: saved files are lost at power off.
- The diagnostics page "Boot Disk" says which case you are in. The disk tests that need the test disk are skipped and count as passed.

## If it does not start

| What you see | Meaning |
| --- | --- |
| The stick is not offered, or the PC skips it | Legacy/CSM boot is off or missing |
| `MyOS: cannot read the boot disk` | The BIOS can't read the stick; try another port or stick |
| `MyOS: this PC has no 1024x768x32 video mode` | The video card does not offer the mode MyOS needs |
| `Loading Stage2...` and nothing more | Note the PC model and report it |
| A crash screen | Photograph it and report it |
| The menu shows but keys do nothing | Plug the keyboard straight into a port on the PC, not a hub or a monitor; try other ports; or use a PS/2 keyboard |

## Tested PCs

None yet. In QEMU, USB boot is tested on every change.
