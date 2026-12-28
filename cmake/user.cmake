# --------------------------------------------------
# Programs that are loaded from disk (user/)
# --------------------------------------------------

set(USER_LINKER_SCRIPT ${MYOS_ROOT}/user/program.ld)

# Compiler options for code that runs in ring 3.
set(USER_C_OPTIONS
    -m32
    -ffreestanding
    -fno-stack-protector
    -fno-pie
    -fno-asynchronous-unwind-tables
    ${MYOS_C_FLAGS}
)

# The C library every program is linked with. The string functions and
# printf formatting are the kernel's own sources, built a second time.
add_library(myos_libc STATIC
    ${MYOS_ROOT}/user/lib/stdio.c
    ${MYOS_ROOT}/user/lib/stdlib.c
    ${MYOS_ROOT}/kernel/lib/format.c
    ${MYOS_ROOT}/kernel/lib/string.c
)

target_include_directories(myos_libc PUBLIC ${MYOS_ROOT}/user/lib)
target_compile_options(myos_libc PRIVATE "$<$<COMPILE_LANGUAGE:C>:${USER_C_OPTIONS}>")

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

    target_compile_options(${NAME}.elf PRIVATE "$<$<COMPILE_LANGUAGE:C>:${USER_C_OPTIONS}>")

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

    target_link_libraries(${NAME}.elf PRIVATE myos_libc gcc)
endfunction()

myos_add_program(hello ${MYOS_ROOT}/user/hello.c)
myos_add_program(sh ${MYOS_ROOT}/user/sh.c)
myos_add_program(libtest ${MYOS_ROOT}/user/libtest.c)
