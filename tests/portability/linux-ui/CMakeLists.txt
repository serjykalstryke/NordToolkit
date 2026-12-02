cmake_minimum_required(VERSION 3.22)

project(nord-linux-ui-validation LANGUAGES C CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

if(NOT CMAKE_SYSTEM_NAME STREQUAL "Linux")
    message(FATAL_ERROR "This validation requires Linux")
endif()

get_filename_component(NORD_ROOT
    "${CMAKE_CURRENT_SOURCE_DIR}/../../.." ABSOLUTE)

set(SKIA_ROOT "${NORD_ROOT}/third_party/skia")
set(SKIA_SOURCE_DIR "${SKIA_ROOT}")
set(NORD_SKIA_RASTER_ONLY ON)

find_package(PkgConfig REQUIRED)

pkg_check_modules(SkiaDependencies REQUIRED IMPORTED_TARGET
    freetype2 harfbuzz icu-uc libpng libjpeg zlib expat)

pkg_check_modules(Fontconfig REQUIRED IMPORTED_TARGET
    fontconfig)

include("${NORD_ROOT}/cmake/Skia.cmake")

set(NORD_PORTABLE_UI_TARGET nord-linux-ui)
include("${NORD_ROOT}/cmake/PortableUI.cmake")

set(SKIA_LIBRARIES skia)
set(NORD_GALLERY_TARGET nord-gallery-linux)

include("${NORD_ROOT}/cmake/PortableGallery.cmake")
