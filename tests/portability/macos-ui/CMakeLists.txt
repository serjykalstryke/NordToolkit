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

# Link the exact Skia libraries from the validated SDK.
set(SKIA_LIBRARIES)

foreach(name
    svg
    skresources
    skparagraph
    skshaper
    skunicode_icu
    skunicode_core
    skia
    skcms
)
    file(GLOB_RECURSE candidates
        "${NORD_SKIA_SDK}/lib/lib${name}.a")

    list(LENGTH candidates count)

    if(NOT count EQUAL 1)
        message(FATAL_ERROR
            "Expected one lib${name}.a: ${candidates}")
    endif()

    list(APPEND SKIA_LIBRARIES ${candidates})
endforeach()

# Use the system frameworks reported by the validated GN
# build rather than guessing Skia's platform dependencies.
file(STRINGS
    "${NORD_SKIA_SDK}/metadata/frameworks.txt"
    NORD_SKIA_FRAMEWORKS)

set(NORD_PORTABLE_SYSTEM_LIBRARIES)

foreach(framework IN LISTS NORD_SKIA_FRAMEWORKS)
    string(STRIP "${framework}" framework)

    if(framework STREQUAL "")
        continue()
    endif()

    if(NOT framework MATCHES
        "^([A-Za-z0-9_]+)\\.framework$")
        message(FATAL_ERROR
            "Unexpected Skia framework: ${framework}")
    endif()

    set(name "${CMAKE_MATCH_1}")

    find_library(NORD_FRAMEWORK_${name}
        NAMES "${name}" REQUIRED)

    list(APPEND NORD_PORTABLE_SYSTEM_LIBRARIES
        "${NORD_FRAMEWORK_${name}}")
endforeach()

file(STRINGS
    "${NORD_SKIA_SDK}/metadata/system-libraries.txt"
    NORD_SKIA_SYSTEM_LIBRARIES)

foreach(library IN LISTS NORD_SKIA_SYSTEM_LIBRARIES)
    string(STRIP "${library}" library)

    if(NOT library STREQUAL "")
        list(APPEND NORD_PORTABLE_SYSTEM_LIBRARIES
            "${library}")
    endif()
endforeach()

message(STATUS
    "Skia native dependencies: ${NORD_PORTABLE_SYSTEM_LIBRARIES}")

set(NORD_GALLERY_TARGET nord-gallery-macos)

include("${NORD_ROOT}/cmake/PortableGallery.cmake")
