; ================================================================
; Scratch disk for the disk tests: 4 MiB, attached as the second
; drive. The tests write only to a disk that starts with this text,
; so they can never touch a real one.
; ================================================================

%define IMAGE_SIZE (4 * 1024 * 1024)

db "MYOS SCRATCH DISK"
times IMAGE_SIZE - ($ - $$) db 0
