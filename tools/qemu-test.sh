#!/usr/bin/env bash
# ------------------------------------------------------------------
# Boot an OS image headless in QEMU and check the kernel's serial
# test report.
#
#   tools/qemu-test.sh <os.bin> [memory] [timeout-seconds]
#
# Passes when the serial log contains "TESTS DONE: N passed, 0 failed"
# and no panic or CPU exception. Used by CI; works locally on Linux,
# macOS and WSL.
#
# SCRATCH_SOURCE=<img> boots with another scratch disk, such as one
# from tools/make-fat-test-disk.sh.
#
# BOOT=usb boots from a USB stick, which the kernel has no driver for, so
# it must run its programs from the copy in RAM. SCRATCH=none leaves out
# the scratch disk, as on a real PC; the disk tests are then skipped.
#
# BOOT=sata puts both disks on an AHCI controller (the q35 machine).
#
# USB_INPUT=1 adds an xHCI controller with a USB keyboard and mouse, then
# types and moves through them; the kernel must see both. With
# QEMU_ARGS="-machine q35,i8042=off" there is no PS/2 at all (with NO_PS2=1).
#
# FIRMWARE=uefi boots through UEFI (OVMF, 128M or more) instead of BIOS;
# OVMF_CODE and OVMF_VARS name its two files.
#
# SLOW_DISK=1 (Linux only) makes the host take 600 ms over each of the
# first 40 disk flushes, as a busy PC can. See tools/slow-flush.c.
#
# The 64-bit build's os.bin holds both kernels. KERNEL=32 (the default)
# boots it on a 32-bit processor, KERNEL=64 on a 64-bit one; UEFI always
# starts the 64-bit kernel. The test fails if the other kernel started.
#
# FORCE32=1 boots a 64-bit processor with the image set to start the
# 32-bit kernel (byte 2559, see boot/stage2.asm).
#
# QEMU_ARGS="..." adds QEMU options. The kernel must report that it uses
# INTERRUPTS=<APIC|PIC> (default APIC); -machine acpi=off gives PIC.
# ------------------------------------------------------------------
set -euo pipefail

IMAGE=${1:?usage: qemu-test.sh <os.bin> [memory] [timeout-seconds]}
MEMORY=${2:-128M}
TIMEOUT=${3:-60}
INTERRUPTS=${INTERRUPTS:-APIC}

LOG_DIR=${LOG_DIR:-$(dirname "$IMAGE")}
SERIAL_LOG="$LOG_DIR/serial-$MEMORY.log"
QEMU_LOG="$LOG_DIR/qemu-$MEMORY.log"

rm -f "$SERIAL_LOG" "$QEMU_LOG"

KERNEL=${KERNEL:-32}
# The 64-bit build keeps the 32-bit kernel's scratch disk in i386/.
SCRATCH_DEFAULT="$(dirname "$IMAGE")/scratch.img"
if [[ $KERNEL == 32 && -f "$(dirname "$IMAGE")/i386/scratch.img" ]]; then
    SCRATCH_DEFAULT="$(dirname "$IMAGE")/i386/scratch.img"
fi

if [[ ${FORCE32:-} == 1 ]]; then
    cp "$IMAGE" "$LOG_DIR/force32.img"
    printf '\001' | dd of="$LOG_DIR/force32.img" bs=1 seek=2559 conv=notrunc status=none
    IMAGE="$LOG_DIR/force32.img"
fi

BOOT=${BOOT:-ide}
if [[ $BOOT == usb ]]; then
    DRIVES=(-drive "if=none,id=stick,format=raw,file=$IMAGE,snapshot=on"
        -device qemu-xhci -device "usb-storage,drive=stick,bootindex=0")
    BOOT_DISK="no driver for it, using the copy in RAM"
else
    DRIVES=(-drive "format=raw,file=$IMAGE,snapshot=on")
    BOOT_DISK="ata0"
    if [[ $BOOT == sata ]]; then
        DRIVES+=(-machine q35)
        BOOT_DISK="sata0"
    fi
fi

# The disk tests write here; each boot gets a fresh copy.
SCRATCH_DISK="$LOG_DIR/scratch-$MEMORY.img"
if [[ ${SCRATCH:-} != none ]]; then
    cp "${SCRATCH_SOURCE:-$SCRATCH_DEFAULT}" "$SCRATCH_DISK"
    DRIVES+=(-drive "format=raw,file=$SCRATCH_DISK")
fi

MONITOR=none
if [[ ${USB_INPUT:-} == 1 ]]; then
    DRIVES+=(-device qemu-xhci,id=input -device usb-kbd,bus=input.0 -device usb-mouse,bus=input.0)
    MONITOR="$LOG_DIR/monitor-$MEMORY"
    rm -f "$MONITOR.in" "$MONITOR.out"
    mkfifo "$MONITOR.in" "$MONITOR.out"
fi

QEMU=qemu-system-i386
[[ $KERNEL == 64 || ${FORCE32:-} == 1 ]] && QEMU=qemu-system-x86_64
EXPECTED_FIRMWARE=BIOS
if [[ ${FIRMWARE:-bios} == uefi ]]; then
    QEMU=qemu-system-x86_64
    EXPECTED_FIRMWARE=UEFI
    # The firmware keeps its settings in the second file: use a copy.
    cp "${OVMF_VARS:-/usr/share/OVMF/OVMF_VARS_4M.fd}" "$LOG_DIR/ovmf-vars.fd"
    DRIVES+=(-drive "if=pflash,format=raw,readonly=on,file=${OVMF_CODE:-/usr/share/OVMF/OVMF_CODE_4M.fd}"
        -drive "if=pflash,format=raw,file=$LOG_DIR/ovmf-vars.fd" -net none)
fi

SLOW=()
if [[ ${SLOW_DISK:-} == 1 ]]; then
    gcc -shared -fPIC -O2 -o "$LOG_DIR/slow-flush.so" "$(dirname "$0")/slow-flush.c" -ldl
    SLOW=(env "LD_PRELOAD=$(realpath "$LOG_DIR/slow-flush.so")" SLOW_FLUSH_MS=600 SLOW_FLUSH_COUNT=40)
fi

"${SLOW[@]}" "$QEMU" \
    -m "$MEMORY" \
    "${DRIVES[@]}" \
    -display none \
    -no-reboot \
    -serial "file:$SERIAL_LOG" \
    -d cpu_reset,guest_errors \
    -D "$QEMU_LOG" \
    -monitor "$([[ $MONITOR == none ]] && echo none || echo "pipe:$MONITOR")" \
    ${QEMU_ARGS:-} &
QEMU_PID=$!

if [[ $MONITOR != none ]]; then
    cat "$MONITOR.out" >/dev/null &
    exec 3<>"$MONITOR.in"
fi

trap 'kill "$QEMU_PID" 2>/dev/null || true' EXIT

result=timeout
for ((elapsed = 0; elapsed < TIMEOUT * 2; elapsed++)); do
    if [[ -f "$SERIAL_LOG" ]]; then
        if grep -qE 'KERNEL PANIC|CPU EXCEPTION' "$SERIAL_LOG"; then
            result=crash
            break
        fi
        if grep -q 'TESTS DONE:' "$SERIAL_LOG"; then
            result=done
            break
        fi
    fi
    if ! kill -0 "$QEMU_PID" 2>/dev/null; then
        result=exited   # -no-reboot: a triple fault ends QEMU
        break
    fi
    sleep 0.5
done

# Press keys and move the mouse until the kernel has seen both.
if [[ $result == done && $MONITOR != none ]]; then
    for ((i = 0; i < 20; i++)); do
        printf 'sendkey shift\nmouse_move 3 3\nsendkey a\n' >&3
        sleep 0.5
        grep -q 'USB keyboard: first key' "$SERIAL_LOG" &&
            grep -q 'USB mouse: first report' "$SERIAL_LOG" && break
    done
fi

sleep 0.5   # let the last serial bytes land
kill "$QEMU_PID" 2>/dev/null || true
wait "$QEMU_PID" 2>/dev/null || true

echo "===== serial log ($MEMORY) ====="
cat "$SERIAL_LOG" 2>/dev/null || echo "(empty)"
echo "================================"

resets=$(grep -c 'CPU Reset' "$QEMU_LOG" 2>/dev/null || true)

case "$result" in
    done)
        if [[ $KERNEL == 64 ]] && ! grep -q 'MyOS 64-bit kernel starting' "$SERIAL_LOG"; then
            echo "FAIL ($MEMORY): this was not the 64-bit kernel"
            exit 1
        fi
        if [[ $KERNEL == 32 ]] && grep -q 'MyOS 64-bit kernel starting' "$SERIAL_LOG"; then
            echo "FAIL ($MEMORY): this was not the 32-bit kernel"
            exit 1
        fi

        # The first words of sectors 256 and 512 (the last one written by
        # the long transfer) must be their own numbers.
        first=256
        last=512
        skipped=0
        if [[ ${SCRATCH:-} != none ]]; then
            first=$(od -An -tu4 -j $((256 * 512)) -N4 "$SCRATCH_DISK" | tr -d ' ')
            last=$(od -An -tu4 -j $((512 * 512)) -N4 "$SCRATCH_DISK" | tr -d ' ')
            skipped=$(grep -c 'test skipped' "$SERIAL_LOG" || true)
        fi
        if [[ $skipped != 0 || $first != 256 || $last != 512 ]]; then
            echo "FAIL ($MEMORY): the disk tests did not reach the scratch disk"
        elif ! grep -q "Firmware: $EXPECTED_FIRMWARE" "$SERIAL_LOG"; then
            echo "FAIL ($MEMORY): the firmware was not $EXPECTED_FIRMWARE"
        elif ! grep -q "Boot disk: $BOOT_DISK" "$SERIAL_LOG"; then
            echo "FAIL ($MEMORY): the boot disk was not $BOOT_DISK"
        elif [[ ${NO_PS2:-} != 1 ]] && ! grep -q 'PS/2 mouse ready' "$SERIAL_LOG"; then
            echo "FAIL ($MEMORY): the PS/2 mouse did not start"
        elif [[ ${NO_PS2:-} == 1 ]] && ! grep -q 'No PS/2 controller' "$SERIAL_LOG"; then
            echo "FAIL ($MEMORY): there was a PS/2 controller"
        elif [[ $MONITOR != none ]] && ! { grep -q 'USB keyboard: first key' "$SERIAL_LOG" &&
            grep -q 'USB mouse: first report' "$SERIAL_LOG"; }; then
            echo "FAIL ($MEMORY): no input from the USB keyboard and mouse"
        elif ! grep -q "Interrupts: $INTERRUPTS" "$SERIAL_LOG"; then
            echo "FAIL ($MEMORY): the kernel did not use the $INTERRUPTS"
        elif grep -qE 'TESTS DONE: [0-9]+ passed, 0 failed' "$SERIAL_LOG"; then
            echo "PASS ($MEMORY): $(grep 'TESTS DONE:' "$SERIAL_LOG")"
            exit 0
        else
            echo "FAIL ($MEMORY): some kernel tests failed:"
        fi
        grep -E '^TEST .* FAIL' "$SERIAL_LOG" || true
        ;;
    crash)  echo "FAIL ($MEMORY): kernel panic or CPU exception (see log above)" ;;
    exited) echo "FAIL ($MEMORY): QEMU exited early (triple fault?). CPU resets: $resets" ;;
    *)      echo "FAIL ($MEMORY): no test report within ${TIMEOUT}s. CPU resets: $resets" ;;
esac

exit 1
