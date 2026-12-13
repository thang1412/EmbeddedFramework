cmake_minimum_required(VERSION 3.22)

project(EmbeddedFramework
        VERSION 0.1.0
        DESCRIPTION "Portable embedded firmware framework"
        LANGUAGES C)

set(CMAKE_C_STANDARD 11)
set(CMAKE_C_STANDARD_REQUIRED ON)
set(CMAKE_C_EXTENSIONS OFF)

option(EF_BUILD_TESTS "Build host unit tests" OFF)

# Targets are added as each layer is implemented. Keep platform selection out
# of this file: pick a toolchain at configure time, then add the matching
# platform and project subdirectories.
#
# Cross build (once targets exist):
#   cmake -S . -B build/nucleo_f446re -G Ninja \
#         -DCMAKE_TOOLCHAIN_FILE=cmake/toolchains/arm-none-eabi-gcc.cmake
#
# Host tests:
#   cmake -S . -B build/host -DEF_BUILD_TESTS=ON
#
# add_subdirectory(Framework)
# add_subdirectory(Platform/STM32/STM32F4)
# add_subdirectory(BSP/NUCLEO_F446RE)
# add_subdirectory(Projects/NUCLEO_F446RE/CMake)

if(EF_BUILD_TESTS)
    enable_testing()
    # add_subdirectory(Tests/Unit)
endif()
