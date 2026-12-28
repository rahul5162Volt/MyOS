# --------------------------------------------------
# Kernel
# --------------------------------------------------

set(KERNEL_SOURCES

# Kernel--------------------------------------------
${MYOS_ROOT}/kernel/kernel.c
${MYOS_ROOT}/kernel/kernel_panic.c

${MYOS_ROOT}/kernel/cpu/fpu.c
${MYOS_ROOT}/kernel/cpu/gdt.c
${MYOS_ROOT}/kernel/cpu/gdt_flush.asm
${MYOS_ROOT}/kernel/cpu/usermode.asm
${MYOS_ROOT}/kernel/cpu/io.c
${MYOS_ROOT}/kernel/cpu/reboot.c

${MYOS_ROOT}/kernel/lib/format.c
${MYOS_ROOT}/kernel/lib/string.c

${MYOS_ROOT}/kernel/log/kprintf.c

${MYOS_ROOT}/kernel/sched/thread.c
${MYOS_ROOT}/kernel/sched/switch.asm

${MYOS_ROOT}/kernel/process/process.c
${MYOS_ROOT}/kernel/process/program.c

${MYOS_ROOT}/kernel/sync/sync.c

${MYOS_ROOT}/kernel/time/timer.c

${MYOS_ROOT}/kernel/syscall/syscall.c
${MYOS_ROOT}/kernel/console/app_window.c
${MYOS_ROOT}/kernel/console/console.c
${MYOS_ROOT}/kernel/console/screen.c

${MYOS_ROOT}/kernel/diagnostics/kernel_test.c

${MYOS_ROOT}/kernel/diagnostics/tests/kernel_test_apps.c
${MYOS_ROOT}/kernel/diagnostics/tests/kernel_test_clock.c
${MYOS_ROOT}/kernel/diagnostics/tests/kernel_test_console.c
${MYOS_ROOT}/kernel/diagnostics/tests/kernel_test_disk.c
${MYOS_ROOT}/kernel/diagnostics/tests/kernel_test_display.c
${MYOS_ROOT}/kernel/diagnostics/tests/kernel_test_boot.c
${MYOS_ROOT}/kernel/diagnostics/tests/kernel_test_editor.c
${MYOS_ROOT}/kernel/diagnostics/tests/kernel_test_fat.c
${MYOS_ROOT}/kernel/diagnostics/tests/kernel_test_fat_write.c

${MYOS_ROOT}/kernel/diagnostics/tests/kernel_test_heap.c

${MYOS_ROOT}/kernel/diagnostics/tests/kernel_test_input.c
${MYOS_ROOT}/kernel/diagnostics/tests/kernel_test_interrupts.c
${MYOS_ROOT}/kernel/diagnostics/tests/kernel_test_paging.c
${MYOS_ROOT}/kernel/diagnostics/tests/kernel_test_pci.c
    ${MYOS_ROOT}/kernel/diagnostics/tests/kernel_test_usb.c
${MYOS_ROOT}/kernel/diagnostics/tests/kernel_test_process.c
${MYOS_ROOT}/kernel/diagnostics/tests/kernel_test_program.c
${MYOS_ROOT}/kernel/diagnostics/tests/kernel_test_scheduler.c
${MYOS_ROOT}/kernel/diagnostics/tests/kernel_test_shell.c
${MYOS_ROOT}/kernel/diagnostics/tests/kernel_test_menu.c
${MYOS_ROOT}/kernel/diagnostics/tests/kernel_test_session.c
${MYOS_ROOT}/kernel/diagnostics/tests/kernel_test_sync.c
${MYOS_ROOT}/kernel/diagnostics/tests/kernel_test_user.c
${MYOS_ROOT}/kernel/diagnostics/tests/kernel_test_vfs.c
${MYOS_ROOT}/kernel/diagnostics/tests/user_programs.asm

${MYOS_ROOT}/kernel/diagnostics/tests/kernel_test_memory.c

${MYOS_ROOT}/kernel/diagnostics/tests/kernel_test_pmm_advanced.c
${MYOS_ROOT}/kernel/diagnostics/tests/kernel_test_pmm_basic.c
${MYOS_ROOT}/kernel/diagnostics/tests/kernel_test_pmm_helpers.c

${MYOS_ROOT}/kernel/diagnostics/ui/kernel_test_ui.c
${MYOS_ROOT}/kernel/diagnostics/ui/kernel_test_ui_format.c

${MYOS_ROOT}/kernel/interrupts/apic.c
${MYOS_ROOT}/kernel/interrupts/exception.c
${MYOS_ROOT}/kernel/interrupts/exception_format.c
${MYOS_ROOT}/kernel/interrupts/exception_handler.c

${MYOS_ROOT}/kernel/interrupts/idt.c
${MYOS_ROOT}/kernel/interrupts/irq.c
${MYOS_ROOT}/kernel/interrupts/isr.asm

${MYOS_ROOT}/kernel/interrupts/pic.c
${MYOS_ROOT}/kernel/interrupts/pit.c

${MYOS_ROOT}/kernel/memory/memory.c
${MYOS_ROOT}/kernel/memory/memory_bitmap.c
${MYOS_ROOT}/kernel/memory/memory_boot.c
${MYOS_ROOT}/kernel/memory/memory_pmm.c
${MYOS_ROOT}/kernel/memory/memory_region.c
${MYOS_ROOT}/kernel/memory/paging.c

${MYOS_ROOT}/kernel/memory/heap/heap.c

${MYOS_ROOT}/fs/fat.c
${MYOS_ROOT}/fs/fat_dir.c
${MYOS_ROOT}/fs/fat_write.c
${MYOS_ROOT}/fs/vfs.c
${MYOS_ROOT}/fs/vfs_fat.c

${DRIVER_SOURCES}
)

# --------------------------------------------------
# Kernel objects
# --------------------------------------------------

add_library(kernel_objects OBJECT
    ${KERNEL_SOURCES}
    ${GUI_SOURCES}
    ${OS_SOURCES}
)

# --------------------------------------------------
# Common C compiler options
# --------------------------------------------------

target_compile_options(
    kernel_objects
    PRIVATE
        $<$<COMPILE_LANGUAGE:C>:-m32>
        $<$<COMPILE_LANGUAGE:C>:-ffreestanding>
        $<$<COMPILE_LANGUAGE:C>:-fno-stack-protector>
        $<$<COMPILE_LANGUAGE:C>:-fno-pie>
        $<$<COMPILE_LANGUAGE:C>:-fno-asynchronous-unwind-tables>
        # Floating-point registers belong to programs (cpu/fpu.h).
        $<$<COMPILE_LANGUAGE:C>:-mgeneral-regs-only>
        $<$<COMPILE_LANGUAGE:C>:${MYOS_C_FLAGS}>
)

# --------------------------------------------------
# Kernel entry
# --------------------------------------------------

add_library(kernel_entry OBJECT
    ${MYOS_ROOT}/kernel/kernel_entry.asm
)

# --------------------------------------------------
# Kernel ELF
# --------------------------------------------------

add_executable(kernel.elf
    $<TARGET_OBJECTS:kernel_entry>
    $<TARGET_OBJECTS:kernel_objects>
    $<TARGET_OBJECTS:app_objects>
)

set_target_properties(kernel.elf PROPERTIES
    RUNTIME_OUTPUT_DIRECTORY ${MYOS_BUILD}
    SUFFIX ""
)

target_link_options(kernel.elf PRIVATE
    -nostdlib
    -nodefaultlibs
    -nostartfiles
    -Wl,-m,elf_i386
    -T${MYOS_ROOT}/linker/linker.ld
    # A kernel has no "executable stack" notion; silence the ld notes.
    -Wl,-z,noexecstack
    -Wl,--no-warn-rwx-segments
)

# libgcc provides helpers GCC may call for operations the CPU lacks
# (e.g. 64-bit division). It has no OS dependencies.
target_link_libraries(kernel.elf PRIVATE gcc)

set(KERNEL_ELF ${MYOS_BUILD}/kernel.elf)

add_custom_target(kernel_elf
    DEPENDS kernel.elf
)

# --------------------------------------------------
# Kernel binary
# --------------------------------------------------

set(KERNEL_BIN ${MYOS_BUILD}/kernel.bin)

add_custom_command(
    OUTPUT ${KERNEL_BIN}

    COMMAND i686-elf-objcopy
            -O binary
            ${KERNEL_ELF}
            ${KERNEL_BIN}

    DEPENDS ${KERNEL_ELF}

    COMMENT "Creating kernel binary..."
)

add_custom_target(kernel_bin
    DEPENDS ${KERNEL_BIN}
)