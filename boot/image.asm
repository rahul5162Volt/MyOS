; ================================================================
; MyOS disk image (1.44 MiB)
;
; Boot sector and stage 2, then the FAT volume with the kernels and
; programs. Built by NASM so the build needs no shell tools.
; The build passes its output directory with -I so the files below
; are found there, and the programs' sizes (cmake/build_image.cmake).
; ================================================================

%include "layout.inc"

image_start:

incbin "boot.bin"
incbin "stage2.bin"
times BOOT_VOLUME_START * 512 - ($ - image_start) db 0

%include "boot_volume.inc"

times BOOT_IMAGE_SECTORS * 512 - ($ - image_start) db 0
