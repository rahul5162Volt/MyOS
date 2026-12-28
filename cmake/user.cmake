# --------------------------------------------------
# Programs that are loaded from disk (user/)
# --------------------------------------------------

set(USER_LINKER_SCRIPT ${MYOS_ROOT}/user/program.ld)

# myos_add_program(name sources...) builds <build>/<name>.elf
function(myos_add_program NAME)
    add_executable(${NAME}.elf
        ${MYOS_ROOT}/user/crt0.asm
        ${ARGN}
    )

    set_target_properties(${NAME}.elf PROPERTIES
        RUNTIME_OUTPUT_DIRECTORY ${MYOS_BUILD}
        SUFFIX ""
        LINK_DEPENDS ${USER_LINKER_SCRIPT}
    )

    target_compile_options(${NAME}.elf PRIVATE
        $<$<COMPILE_LANGUAGE:C>:-m32>
        $<$<COMPILE_LANGUAGE:C>:-ffreestanding>
        $<$<COMPILE_LANGUAGE:C>:-fno-stack-protector>
        $<$<COMPILE_LANGUAGE:C>:-fno-pie>
        $<$<COMPILE_LANGUAGE:C>:-fno-asynchronous-unwind-tables>
        $<$<COMPILE_LANGUAGE:C>:${MYOS_C_FLAGS}>
    )

    # Stripped: only what the loader reads goes to the disk.
    target_link_options(${NAME}.elf PRIVATE
        -nostdlib
        -nostartfiles
        -static
        -Wl,-m,elf_i386
        -T${USER_LINKER_SCRIPT}
        -Wl,-s
        -Wl,-z,max-page-size=0x1000
        -Wl,-z,noexecstack
    )

    target_link_libraries(${NAME}.elf PRIVATE gcc)
endfunction()

myos_add_program(hello ${MYOS_ROOT}/user/hello.c)
