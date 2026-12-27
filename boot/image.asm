; ================================================================
; MyOS disk image
;
; Concatenates boot sector, Stage 2 and kernel, then pads to a
; 1.44 MiB image. Built by NASM so the build needs no shell tools.
; The build passes its output directory with -I so the files below
; are found there.
; ================================================================

%define IMAGE_SIZE 1474560

incbin "boot.bin"
incbin "stage2.bin"
incbin "kernel.bin"

; Fails with "TIMES value is negative" if the image is too large.
times IMAGE_SIZE - ($ - $$) db 0
