#!/usr/bin/env bash
# ------------------------------------------------------------------
# After a boot: check that the scratch disk's FAT volume is still
# sound to the Linux tools, and that they read the file MyOS wrote.
#
#   tools/check-fat-disk.sh <scratch.img>
#
# KERNEL=64: that kernel runs no shell yet, so its file isn't there.
# ------------------------------------------------------------------
set -euo pipefail

IMAGE=${1:?usage: check-fat-disk.sh <scratch.img>}
START=2048 # the partition, in sectors

work=$(mktemp -d)
trap 'rm -rf "$work"' EXIT

# The partition table says how long the volume is.
sectors=$(od -An -tu4 -j 458 -N4 "$IMAGE" | tr -d ' ')
dd if="$IMAGE" of="$work/volume" bs=512 skip=$START count="$sectors" status=none

# -n: report only. Exits nonzero if anything would need repair.
fsck.fat -n "$work/volume"

export MTOOLS_SKIP_CHECK=1
text=$(mtype -i "$work/volume" "::docs/notes/Written by MyOS.txt")

if [[ $text != "MyOS wrote this" ]]; then
    echo "FAIL: the file MyOS wrote reads as: $text"
    exit 1
fi

if [[ ${KERNEL:-32} != 64 ]]; then
    text=$(mtype -i "$work/volume" "::docs/notes/made by the shell/renamed.txt")

    if [[ $text != "moved by the shell" ]]; then
        echo "FAIL: the file MyOS moved reads as: $text"
        exit 1
    fi
fi

echo "PASS: $IMAGE"
