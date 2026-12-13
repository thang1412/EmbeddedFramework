# Arm Compiler 6 (ARMClang) toolchain file — EXPERIMENTAL PLACEHOLDER.
#
# This file has not been validated against this project and is provided only
# so ARMClang parity can be evaluated in milestone M4. ARMClang is normally
# driven by Keil µVision together with its device support, C library, scatter
# file, and startup configuration. A CMake build must supply all of those
# explicitly from the platform/project target.
#
# Do not treat GCC and ARMClang builds as interchangeable until both have been
# built, flashed, and tested. See Documents/04-build-system.md.

set(CMAKE_SYSTEM_NAME Generic)
set(CMAKE_SYSTEM_PROCESSOR arm)

find_program(EF_ARMCLANG NAMES armclang REQUIRED)
find_program(EF_ARMAR NAMES armar REQUIRED)

set(CMAKE_C_COMPILER "${EF_ARMCLANG}")
set(CMAKE_ASM_COMPILER "${EF_ARMCLANG}")
set(CMAKE_AR "${EF_ARMAR}")

set(CMAKE_C_FLAGS_INIT "--target=arm-arm-none-eabi")
set(CMAKE_ASM_FLAGS_INIT "--target=arm-arm-none-eabi")

set(CMAKE_TRY_COMPILE_TARGET_TYPE STATIC_LIBRARY)

set(CMAKE_FIND_ROOT_PATH_MODE_PROGRAM NEVER)
set(CMAKE_FIND_ROOT_PATH_MODE_LIBRARY ONLY)
set(CMAKE_FIND_ROOT_PATH_MODE_INCLUDE ONLY)
set(CMAKE_FIND_ROOT_PATH_MODE_PACKAGE ONLY)

message(STATUS "EmbeddedFramework: using experimental ARMClang toolchain")
