cmake_minimum_required(VERSION 3.21)
project(TruePBR-Manager VERSION 1.3.1 LANGUAGES CXX)

# Releases of this fork are versioned `0P<major>.<minor>.<patch>`. CMake needs plain integers, so the prefix lives here and
# is prepended only when the string is built (Version.h, the pack name). The numbers follow SemVer and start at the fork
# point: upstream v0.7.0, as forked, is this line's 0P1.0.0.
set(TPBR_VERSION_PREFIX "0P")

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

# vcpkg x64-windows ships only release libraries (/MD).
# Force release CRT in all configurations to avoid CRT mismatch heap corruption.
set(CMAKE_MSVC_RUNTIME_LIBRARY "MultiThreadedDLL")

# NOTE: Qt auto-processing (AUTOMOC/AUTORCC/AUTOUIC) is set per-target
# in src/CMakeLists.txt rather than globally, to prevent Qt's
# INTERFACE_COMPILE_OPTIONS (-utf-8) from leaking into non-Qt targets.

# --- Version info: git hash + build timestamp ---
execute_process(
    COMMAND git rev-parse --short HEAD
    WORKING_DIRECTORY "${CMAKE_SOURCE_DIR}"
    OUTPUT_VARIABLE GIT_HASH
    OUTPUT_STRIP_TRAILING_WHITESPACE
    ERROR_QUIET
)
if(NOT GIT_HASH)
    set(GIT_HASH "unknown")
endif()

string(TIMESTAMP BUILD_TIMESTAMP "%Y-%m-%d %H:%M:%S" UTC)

configure_file(
    "${CMAKE_SOURCE_DIR}/src/Version.h.in"
    "${CMAKE_BINARY_DIR}/generated/Version.h"
    @ONLY
)

add_subdirectory(src)

# --- Optional: unit tests ---
option(TRUEPBR_BUILD_TESTS "Build unit tests" OFF)
if(TRUEPBR_BUILD_TESTS)
    enable_testing()
    add_subdirectory(tests)
endif()

# Windows version resource, generated so the number can never drift from project(VERSION ...).
# The release convention keeps the 0P prefix in the product string and plain numbers in the
# numeric fields, which Windows requires to be four parts.
set(TPBR_PRODUCTVERSION "0P${PROJECT_VERSION}")
set(TPBR_FILEVERSION_STR "${PROJECT_VERSION}.0")
string(REPLACE "." "," TPBR_FV_COMMA "${PROJECT_VERSION}.0")
set(TPBR_FILEVERSION "${TPBR_FV_COMMA}")
if(MSVC)
    configure_file("${CMAKE_CURRENT_SOURCE_DIR}/cmake/version.rc.in" "${CMAKE_CURRENT_BINARY_DIR}/version.rc" @ONLY)
endif()
