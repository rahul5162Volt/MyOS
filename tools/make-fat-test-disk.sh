#!/usr/bin/env bash
# ------------------------------------------------------------------
# Make a scratch disk whose FAT volume is formatted and filled by the
# usual Linux tools (dosfstools, mtools), with the files listed in
# tools/scratch_disk.asm. Shows the driver reads what others write.
#
#   tools/make-fat-test-disk.sh <12|16|32> <output.img>
#
# Programs are taken from the build, in the output image's folder.
# ------------------------------------------------------------------
set -euo pipefail

TYPE=${1:?usage: make-fat-test-disk.sh <12|16|32> <output.img>}
IMAGE=${2:?usage: make-fat-test-disk.sh <12|16|32> <output.img>}

# Partition size in MiB, partition type, sectors per cluster.
case $TYPE in
    12) size=3  id=01 cluster=2 ;;
    16) size=16 id=06 cluster=2 ;;
    32) size=40 id=0c cluster=1 ;;
    *)  echo "FAT type must be 12, 16 or 32" >&2; exit 1 ;;
esac

start=2048
sectors=$((size * 2048))
work=$(mktemp -d)
trap 'rm -rf "$work"' EXIT

# One spare MiB after the partition: the disk tests write the last sector.
rm -f "$IMAGE"
truncate -s $(((size + 2) * 1024 * 1024)) "$IMAGE"
echo "start=$start, size=$sectors, type=$id" | sfdisk -q "$IMAGE"
printf 'MYOS SCRATCH DISK' | dd of="$IMAGE" conv=notrunc status=none

mkfs.fat -F "$TYPE" -s "$cluster" -n "MYOS TEST" --offset "$start" "$IMAGE" $((size * 1024)) >/dev/null

printf 'Hello from FAT\n' >"$work/HELLO.TXT"
printf 'A long name\n' >"$work/A long file name.txt"
printf 'Deep down\n' >"$work/deep.txt"
: >"$work/empty.txt"
# 5000 little-endian words, each holding its own index.
for ((i = 0; i < 5000; i++)); do
    printf -v word '\\x%02x\\x%02x\\x00\\x00' $((i & 255)) $((i >> 8))
    printf '%b' "$word"
done >"$work/BIG.BIN"

volume="$IMAGE@@$((start * 512))"
export MTOOLS_SKIP_CHECK=1

mcopy -i "$volume" "$work/HELLO.TXT" "$work/A long file name.txt" "$work/empty.txt" ::
# A deleted file leaves its entry behind.
mcopy -i "$volume" "$work/deep.txt" ::deleted.txt
mdel -i "$volume" ::deleted.txt
mmd -i "$volume" ::docs ::docs/notes ::many
mcopy -i "$volume" "$work/deep.txt" ::docs/notes/
for ((i = 0; i < 40; i++)); do
    mcopy -i "$volume" "$work/empty.txt" "::many/entry $(printf '%02d' "$i").txt"
done
mcopy -i "$volume" "$work/BIG.BIN" ::
mmd -i "$volume" ::bin
for name in hello libtest sh menu edit display; do
    program="$(dirname "$IMAGE")/$name.elf"
    mcopy -i "$volume" "$program" ::bin/
done
# The 64-bit build adds two 32-bit programs.
if [[ -f "$(dirname "$IMAGE")/hello32.elf" ]]; then
    mcopy -i "$volume" "$(dirname "$IMAGE")/hello32.elf" ::bin/
    mcopy -i "$volume" "$(dirname "$IMAGE")/libtest32.elf" ::bin/libt32.elf
fi
