# --------------------------------------------------
# Programs that are loaded from disk (user/)
# --------------------------------------------------

set(USER_LINKER_SCRIPT ${MYOS_ROOT}/user/program.ld)

# Compiler options for code that runs in ring 3.
set(USER_C_OPTIONS
    ${MYOS_USER_C_FLAGS}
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

# Programs have floating point, so their printf does %f.
target_compile_definitions(myos_libc PRIVATE FORMAT_FLOAT)
target_include_directories(myos_libc PUBLIC ${MYOS_ROOT}/user/lib)
target_compile_options(myos_libc PRIVATE "$<$<COMPILE_LANGUAGE:C>:${USER_C_OPTIONS}>")

# myos_add_program(name sources...) builds <build>/<name>.elf
function(myos_add_program NAME)
    add_executable(${NAME}.elf
        ${MYOS_USER_CRT0}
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
        ${MYOS_USER_LINK_FLAGS}
        -T${USER_LINKER_SCRIPT}
        -Wl,-s
        -Wl,-z,max-page-size=0x1000
        -Wl,-z,noexecstack
    )

    target_link_libraries(${NAME}.elf PRIVATE myos_libc gcc)
endfunction()

# Screens for programs: the kernel's own screen kit over the drawing calls.
add_library(myos_ui STATIC
    ${MYOS_ROOT}/os/screen_kit.c
    ${MYOS_ROOT}/user/lib/screen.c
)

set(USER_UI_INCLUDE_DIRS
    ${MYOS_ROOT}/os
    ${MYOS_ROOT}/kernel
    ${MYOS_ROOT}/drivers/input
    ${MYOS_ROOT}/drivers/rtc
    ${MYOS_ROOT}/drivers/video
    ${MYOS_ROOT}/gui/font
)

target_include_directories(myos_ui PUBLIC ${USER_UI_INCLUDE_DIRS})
target_link_libraries(myos_ui PUBLIC myos_libc gcc)
target_compile_options(myos_ui PRIVATE "$<$<COMPILE_LANGUAGE:C>:${USER_C_OPTIONS}>")

myos_add_program(menu ${MYOS_ROOT}/user/menu.c)
myos_add_program(edit
    ${MYOS_ROOT}/apps/editor/editor.c
    ${MYOS_ROOT}/apps/editor/editor_app.c
    ${MYOS_ROOT}/apps/editor/editor_document.c
    ${MYOS_ROOT}/apps/editor/editor_file.c
    ${MYOS_ROOT}/apps/editor/editor_selftest.c
)
target_link_libraries(menu.elf PRIVATE myos_ui)
target_link_libraries(edit.elf PRIVATE myos_ui)

myos_add_program(hello ${MYOS_ROOT}/user/hello.c)
myos_add_program(sh ${MYOS_ROOT}/user/sh.c)
myos_add_program(display
    ${MYOS_ROOT}/user/display/apps.c
    ${MYOS_ROOT}/user/display/display.c
    ${MYOS_ROOT}/user/display/paint.c
    ${MYOS_ROOT}/user/display/selftest.c
    ${MYOS_ROOT}/user/display/window.c
    ${MYOS_ROOT}/gui/font/font_layout.c
    ${MYOS_ROOT}/gui/font/font_render.c
)
target_include_directories(display.elf PRIVATE ${USER_UI_INCLUDE_DIRS})
myos_add_program(libtest ${MYOS_ROOT}/user/libtest.c)

# What the 64-bit build asks of the 32-bit one (cmake/i386_build.cmake).
add_custom_target(user_programs)
add_dependencies(user_programs menu.elf sh.elf edit.elf hello.elf display.elf libtest.elf)
