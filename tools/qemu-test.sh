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
# ------------------------------------------------------------------
set -euo pipefail

IMAGE=${1:?usage: qemu-test.sh <os.bin> [memory] [timeout-seconds]}
MEMORY=${2:-128M}
TIMEOUT=${3:-60}

LOG_DIR=${LOG_DIR:-$(dirname "$IMAGE")}
SERIAL_LOG="$LOG_DIR/serial-$MEMORY.log"
QEMU_LOG="$LOG_DIR/qemu-$MEMORY.log"

rm -f "$SERIAL_LOG" "$QEMU_LOG"

qemu-system-i386 \
    -m "$MEMORY" \
    -drive "format=raw,file=$IMAGE,snapshot=on" \
    -display none \
    -no-reboot \
    -serial "file:$SERIAL_LOG" \
    -d cpu_reset,guest_errors \
    -D "$QEMU_LOG" &
QEMU_PID=$!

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

sleep 0.5   # let the last serial bytes land
kill "$QEMU_PID" 2>/dev/null || true
wait "$QEMU_PID" 2>/dev/null || true

echo "===== serial log ($MEMORY) ====="
cat "$SERIAL_LOG" 2>/dev/null || echo "(empty)"
echo "================================"

resets=$(grep -c 'CPU Reset' "$QEMU_LOG" 2>/dev/null || true)

case "$result" in
    done)
        if grep -qE 'TESTS DONE: [0-9]+ passed, 0 failed' "$SERIAL_LOG"; then
            echo "PASS ($MEMORY): $(grep 'TESTS DONE:' "$SERIAL_LOG")"
            exit 0
        fi
        echo "FAIL ($MEMORY): some kernel tests failed:"
        grep -E '^TEST .* FAIL' "$SERIAL_LOG" || true
        ;;
    crash)  echo "FAIL ($MEMORY): kernel panic or CPU exception (see log above)" ;;
    exited) echo "FAIL ($MEMORY): QEMU exited early (triple fault?). CPU resets: $resets" ;;
    *)      echo "FAIL ($MEMORY): no test report within ${TIMEOUT}s. CPU resets: $resets" ;;
esac

exit 1
