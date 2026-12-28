; ================================================================
; MyOS disk image (1.44 MiB)
;
; Boot sector, stage 2 and kernel, then the FAT volume with the
; programs. Built by NASM so the build needs no shell tools.
; The build passes its output directory with -I so the files below
; are found there, and the programs' sizes (cmake/build_image.cmake).
; ================================================================

%include "layout.inc"

image_start:

incbin "boot.bin"
incbin "stage2.bin"
incbin "kernel.bin"

; Fails with "TIMES value is negative" if the kernel reaches the volume.
times BOOT_VOLUME_START * 512 - ($ - image_start) db 0

%include "boot_volume.inc"

times BOOT_IMAGE_SECTORS * 512 - ($ - image_start) db 0
