cmake_minimum_required(VERSION 3.22)

project(EmbeddedFramework
        VERSION 0.1.0
        DESCRIPTION "Portable embedded firmware framework"
        LANGUAGES C)

set(CMAKE_C_STANDARD 11)
set(CMAKE_C_STANDARD_REQUIRED ON)
set(CMAKE_C_EXTENSIONS OFF)

option(EF_BUILD_TESTS "Build host unit tests" OFF)
set(EF_PROJECT "" CACHE STRING
    "Selected project under Projects/ that provides Src/model_defines.h and Src/model_features.h")

if(NOT EF_PROJECT STREQUAL "")
    if(NOT EF_PROJECT MATCHES "^[A-Za-z0-9_]+$")
        message(FATAL_ERROR "EF_PROJECT must name one Projects/<PROJECT> directory")
    endif()
    set(EF_PROJECT_DIR "${CMAKE_CURRENT_SOURCE_DIR}/Projects/${EF_PROJECT}/Src")
    if(NOT EXISTS "${EF_PROJECT_DIR}/model_defines.h")
        message(FATAL_ERROR "EF_PROJECT '${EF_PROJECT}' is missing Src/model_defines.h in ${EF_PROJECT_DIR}")
    endif()
    if(NOT EXISTS "${EF_PROJECT_DIR}/model_features.h")
        message(FATAL_ERROR "EF_PROJECT '${EF_PROJECT}' is missing Src/model_features.h in ${EF_PROJECT_DIR}")
    endif()
endif()

# Targets are added as each layer is implemented. Keep platform selection out
# of this file: pick a toolchain at configure time, then add the matching
# platform and project subdirectories.
#
# Cross build (once targets exist):
#   cmake -S . -B build/nucleo_f446re -G Ninja \
#         -DEF_PROJECT=NUCLEO_F446RE \
#         -DCMAKE_TOOLCHAIN_FILE=cmake/toolchains/arm-none-eabi-gcc.cmake
#
# Host tests:
#   cmake -S . -B build/host -DEF_BUILD_TESTS=ON -DEF_PROJECT=HOST_TEST
#
# add_subdirectory(Framework)
# add_subdirectory(Platform/STM32/STM32F4)
# add_subdirectory(BSP/NUCLEO_F446RE)
# add_subdirectory(Projects/NUCLEO_F446RE/CMake)

if(EF_BUILD_TESTS)
    enable_testing()
    # add_subdirectory(Tests/Unit)
endif()
