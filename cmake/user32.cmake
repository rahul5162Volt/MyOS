# --------------------------------------------------
# The programs, for the 64-bit build. They are the 32-bit ones, so a
# second build of this source tree with the i686-elf tools makes them
# and copies them next to the 64-bit kernel.
# --------------------------------------------------

# Only newer CMake knows this policy, and warns if it is not set.
if(POLICY CMP0225)
    cmake_policy(SET CMP0225 NEW)
endif()
include(ExternalProject)

set(USER32_BUILD ${MYOS_BUILD}/user32)
set(USER32_BUILT)
set(USER32_COPIES)

foreach(NAME ${MYOS_PROGRAMS} libtest)
    list(APPEND USER32_BUILT ${USER32_BUILD}/${NAME}.elf)
    list(APPEND USER32_COPIES ${MYOS_BUILD}/${NAME}.elf)
endforeach()

# Every time: only the inner build knows what the programs are made of.
ExternalProject_Add(user32
    SOURCE_DIR ${MYOS_ROOT}
    BINARY_DIR ${USER32_BUILD}
    CMAKE_ARGS -DCMAKE_TOOLCHAIN_FILE=${MYOS_ROOT}/cmake/i686-elf-toolchain.cmake
    BUILD_COMMAND ${CMAKE_COMMAND} --build <BINARY_DIR> --target user_programs
    COMMAND ${CMAKE_COMMAND} -E copy_if_different ${USER32_BUILT} ${MYOS_BUILD}
    BUILD_ALWAYS ON
    INSTALL_COMMAND ""
    BUILD_BYPRODUCTS ${USER32_COPIES}
)
