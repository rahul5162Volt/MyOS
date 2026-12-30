# --------------------------------------------------
# What the 64-bit build takes from the 32-bit one: the 32-bit kernel and
# programs for os.bin, and the 32-bit kernel's scratch disk. A second
# build of this source tree with the i686-elf tools makes them in i386/.
# hello and libtest are also copied next to the 64-bit kernel, which
# runs them in its tests.
# --------------------------------------------------

# Only newer CMake knows this policy, and warns if it is not set.
if(POLICY CMP0225)
    cmake_policy(SET CMP0225 NEW)
endif()
include(ExternalProject)

set(I386_BUILD ${MYOS_BUILD}/i386)

set(I386_KERNEL ${I386_BUILD}/kernel.bin)
list(TRANSFORM MYOS_PROGRAMS REPLACE "(.+)" "${I386_BUILD}/\\1.elf"
    OUTPUT_VARIABLE I386_PROGRAMS)
set(I386_COPIES ${MYOS_BUILD}/hello32.elf ${MYOS_BUILD}/libtest32.elf)

# Every time: only the inner build knows what its files are made of.
ExternalProject_Add(i386
    SOURCE_DIR ${MYOS_ROOT}
    BINARY_DIR ${I386_BUILD}
    CMAKE_ARGS -DCMAKE_TOOLCHAIN_FILE=${MYOS_ROOT}/cmake/i686-elf-toolchain.cmake
    BUILD_COMMAND ${CMAKE_COMMAND} --build <BINARY_DIR>
            --target kernel_bin user_programs scratch_disk
    COMMAND ${CMAKE_COMMAND} -E copy_if_different
            ${I386_BUILD}/hello.elf ${MYOS_BUILD}/hello32.elf
    COMMAND ${CMAKE_COMMAND} -E copy_if_different
            ${I386_BUILD}/libtest.elf ${MYOS_BUILD}/libtest32.elf
    BUILD_ALWAYS ON
    INSTALL_COMMAND ""
    BUILD_BYPRODUCTS ${I386_KERNEL} ${I386_PROGRAMS} ${I386_COPIES}
)
