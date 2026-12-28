# --------------------------------------------------
# Two 32-bit programs for the 64-bit kernel's tests. A second build of
# this source tree with the i686-elf tools makes them and copies them
# next to the 64-bit kernel as hello32.elf and libtest32.elf.
# --------------------------------------------------

# Only newer CMake knows this policy, and warns if it is not set.
if(POLICY CMP0225)
    cmake_policy(SET CMP0225 NEW)
endif()
include(ExternalProject)

set(USER32_BUILD ${MYOS_BUILD}/user32)

set(USER32_COPIES ${MYOS_BUILD}/hello32.elf ${MYOS_BUILD}/libtest32.elf)

# Every time: only the inner build knows what the programs are made of.
ExternalProject_Add(user32
    SOURCE_DIR ${MYOS_ROOT}
    BINARY_DIR ${USER32_BUILD}
    CMAKE_ARGS -DCMAKE_TOOLCHAIN_FILE=${MYOS_ROOT}/cmake/i686-elf-toolchain.cmake
    BUILD_COMMAND ${CMAKE_COMMAND} --build <BINARY_DIR> --target user_programs
    COMMAND ${CMAKE_COMMAND} -E copy_if_different
            ${USER32_BUILD}/hello.elf ${MYOS_BUILD}/hello32.elf
    COMMAND ${CMAKE_COMMAND} -E copy_if_different
            ${USER32_BUILD}/libtest.elf ${MYOS_BUILD}/libtest32.elf
    BUILD_ALWAYS ON
    INSTALL_COMMAND ""
    BUILD_BYPRODUCTS ${USER32_COPIES}
)
