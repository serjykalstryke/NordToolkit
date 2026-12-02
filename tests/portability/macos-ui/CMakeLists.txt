cmake_minimum_required(VERSION 3.22)

project(nord-macos-ui-validation LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

if(NOT APPLE)
    message(FATAL_ERROR "This validation requires macOS")
endif()

get_filename_component(NORD_ROOT
    "${CMAKE_CURRENT_SOURCE_DIR}/../../.." ABSOLUTE)

set(SKIA_ROOT "${NORD_ROOT}/third_party/skia")

set(NORD_SKIA_SDK "" CACHE PATH
    "Validated macOS Skia SDK directory")

if(NOT EXISTS "${SKIA_ROOT}/include/core/SkCanvas.h")
    message(FATAL_ERROR "Pinned Skia headers are missing")
endif()

file(READ
    "${NORD_SKIA_SDK}/metadata/skia-revision.txt"
    SDK_REVISION)

string(STRIP "${SDK_REVISION}" SDK_REVISION)

if(NOT SDK_REVISION STREQUAL
    "ea1e651d7a105f5ca327dfd65d28957957279e2e")
    message(FATAL_ERROR "Incompatible Skia revision")
endif()

file(READ
    "${NORD_SKIA_SDK}/metadata/architecture.txt"
    SDK_ARCHITECTURE)

string(STRIP "${SDK_ARCHITECTURE}" SDK_ARCHITECTURE)

if(NOT SDK_ARCHITECTURE STREQUAL
    "${CMAKE_OSX_ARCHITECTURES}")
    message(FATAL_ERROR "Incompatible Skia architecture")
endif()

set(NORD_PORTABLE_UI_TARGET nord-macos-ui)

include("${NORD_ROOT}/cmake/PortableUI.cmake")

# Compile the unchanged Gallery application independently.
# Do not include its main() in the reusable toolkit library.
add_library(nord-macos-gallery-compile OBJECT
    "${NORD_ROOT}/examples/gallery/main.cpp")

target_include_directories(
    nord-macos-gallery-compile PRIVATE
    "${NORD_ROOT}/src")

target_compile_definitions(
    nord-macos-gallery-compile PRIVATE
    NORD_TOOLKIT_PORTABLE_ONLY=1
    NORD_TOOLKIT_HAS_SDL3=1)
