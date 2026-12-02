cmake_minimum_required(VERSION 3.22)

project(nord-windows-ui-validation LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

get_filename_component(NORD_ROOT
    "${CMAKE_CURRENT_SOURCE_DIR}/../../.." ABSOLUTE)

set(SKIA_ROOT "${NORD_ROOT}/third_party/skia")

if(NOT EXISTS "${SKIA_ROOT}/include/core/SkCanvas.h")
    message(FATAL_ERROR "Pinned Skia headers are missing")
endif()

set(NORD_PORTABLE_UI_TARGET nord-windows-ui)
include("${NORD_ROOT}/cmake/PortableUI.cmake")

# Link the actual portable Gallery using the validated Skia SDK.
option(NORD_BUILD_WINDOWS_GALLERY
    "Link the Windows Gallery executable" OFF)

if(NORD_BUILD_WINDOWS_GALLERY)

    set(NORD_SKIA_SDK "" CACHE PATH
        "Validated Windows Skia SDK directory")

    file(READ "${NORD_SKIA_SDK}/metadata/runtime.txt"
        SDK_RUNTIME)

    string(STRIP "${SDK_RUNTIME}" SDK_RUNTIME)

    if(NOT SDK_RUNTIME STREQUAL "MD_DynamicRelease")
        message(FATAL_ERROR "Incompatible Skia CRT")
    endif()

    file(READ "${NORD_SKIA_SDK}/metadata/skia-revision.txt"
        SDK_REVISION)

    string(STRIP "${SDK_REVISION}" SDK_REVISION)

    if(NOT SDK_REVISION STREQUAL
        "ea1e651d7a105f5ca327dfd65d28957957279e2e")
        message(FATAL_ERROR "Incompatible Skia revision")
    endif()

    # Libraries from the validated GN linker response.
    set(SKIA_LIBRARIES)

    foreach(name
        skia
        skparagraph
        skshaper
        svg
        skresources
        skunicode_core
        skunicode_icu
        skcms
    )
        file(GLOB_RECURSE candidates
            "${NORD_SKIA_SDK}/lib/${name}.lib")

        list(LENGTH candidates count)

        if(NOT count EQUAL 1)
            message(FATAL_ERROR
                "Expected one ${name}.lib: ${candidates}")
        endif()

        list(APPEND SKIA_LIBRARIES ${candidates})
    endforeach()

    set(NORD_GALLERY_TARGET nord-gallery-windows)

    set(NORD_PORTABLE_SYSTEM_LIBRARIES
        Ole32 OleAut32 FontSub User32 Usp10
        Gdi32 Advapi32 uuid)

    include("${NORD_ROOT}/cmake/PortableGallery.cmake")

endif()
