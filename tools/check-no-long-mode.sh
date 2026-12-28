#!/usr/bin/env bash
# The 64-bit image on a 32-bit processor must say why it stops.
#
#   tools/check-no-long-mode.sh <os.bin>
set -euo pipefail

IMAGE=${1:?usage: check-no-long-mode.sh <os.bin>}
SCREEN="$(dirname "$IMAGE")/screen-text.bin"
rm -f "$SCREEN"

# The text screen is at 0xB8000: a character and a color byte each.
(sleep 8; echo "pmemsave 0xb8000 4000 \"$SCREEN\""; sleep 1; echo quit) |
    qemu-system-i386 -drive "format=raw,file=$IMAGE,snapshot=on" \
        -display none -monitor stdio >/dev/null

if tr -d '\007' <"$SCREEN" | grep -aq 'cannot run the 64-bit kernel'; then
    echo "PASS: stage 2 refuses a processor without long mode"
else
    echo "FAIL: no message about the missing long mode"
    exit 1
fi
