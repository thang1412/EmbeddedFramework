# GNU Arm Embedded toolchain for STM32 targets.
#
# Usage:
#   cmake -S . -B build/nucleo_f446re -G Ninja \
#         -DCMAKE_TOOLCHAIN_FILE=cmake/toolchains/arm-none-eabi-gcc.cmake
#
# CPU flags, startup code, linker scripts, and floating-point options belong to
# the platform/project targets, not to this file.

set(CMAKE_SYSTEM_NAME Generic)
set(CMAKE_SYSTEM_PROCESSOR arm)

set(EF_TOOLCHAIN_PREFIX "arm-none-eabi-")

find_program(EF_GCC NAMES ${EF_TOOLCHAIN_PREFIX}gcc REQUIRED)
find_program(EF_AR NAMES ${EF_TOOLCHAIN_PREFIX}ar REQUIRED)
find_program(EF_RANLIB NAMES ${EF_TOOLCHAIN_PREFIX}ranlib REQUIRED)
find_program(EF_OBJCOPY NAMES ${EF_TOOLCHAIN_PREFIX}objcopy REQUIRED)
find_program(EF_SIZE NAMES ${EF_TOOLCHAIN_PREFIX}size REQUIRED)

set(CMAKE_C_COMPILER "${EF_GCC}")
set(CMAKE_ASM_COMPILER "${EF_GCC}")
set(CMAKE_AR "${EF_AR}")
set(CMAKE_RANLIB "${EF_RANLIB}")
set(CMAKE_OBJCOPY "${EF_OBJCOPY}")
set(CMAKE_SIZE "${EF_SIZE}")

# The compiler cannot link a bare-metal executable without a linker script.
# Use a static library for CMake's compiler check; real linking happens in the
# platform/project target with the correct script.
set(CMAKE_TRY_COMPILE_TARGET_TYPE STATIC_LIBRARY)

set(CMAKE_FIND_ROOT_PATH_MODE_PROGRAM NEVER)
set(CMAKE_FIND_ROOT_PATH_MODE_LIBRARY ONLY)
set(CMAKE_FIND_ROOT_PATH_MODE_INCLUDE ONLY)
set(CMAKE_FIND_ROOT_PATH_MODE_PACKAGE ONLY)
