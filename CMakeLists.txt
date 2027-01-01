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

if(EF_PROJECT STREQUAL "")
    message(FATAL_ERROR "EF_PROJECT is required (for example -DEF_PROJECT=HOST_TEST)")
endif()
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

file(STRINGS "${EF_PROJECT_DIR}/model_defines.h" EF_MODEL_ID_LINES
    REGEX "^[ \t]*#[ \t]*define[ \t]+MODEL_PROJECT_ID[ \t]+")
list(LENGTH EF_MODEL_ID_LINES EF_MODEL_ID_COUNT)
if(NOT EF_MODEL_ID_COUNT EQUAL 1)
    message(FATAL_ERROR
        "Projects/${EF_PROJECT}/Src/model_defines.h must define MODEL_PROJECT_ID exactly once")
endif()
string(REGEX REPLACE
    "^[ \t]*#[ \t]*define[ \t]+MODEL_PROJECT_ID[ \t]+([^ \t/]+).*$"
    "\\1" EF_EXPECTED_PROJECT_ID "${EF_MODEL_ID_LINES}")
if(NOT EF_EXPECTED_PROJECT_ID MATCHES "^(0[xX][0-9A-Fa-f]+|[0-9]+)[uU]?$")
    message(FATAL_ERROR
        "Projects/${EF_PROJECT}/Src/model_defines.h has a malformed MODEL_PROJECT_ID")
endif()

include("${CMAKE_CURRENT_LIST_DIR}/cmake/ef_warnings.cmake")

# Model configuration is consumed only by framework/test targets. Do not put
# this include directory or EF_EXPECTED_PROJECT_ID on framework_headers,
# platform, or BSP targets.
add_library(framework_model_config INTERFACE)
target_include_directories(framework_model_config
    INTERFACE
        "${EF_PROJECT_DIR}")
target_compile_definitions(framework_model_config
    INTERFACE
        "EF_EXPECTED_PROJECT_ID=${EF_EXPECTED_PROJECT_ID}")

add_subdirectory(Framework)

if(EF_BUILD_TESTS AND NOT CMAKE_CROSSCOMPILING)
    enable_testing()
    add_subdirectory(Tests/Unit)
    add_subdirectory(Tests/Contract)
    add_subdirectory(Tests/Platform)
endif()
