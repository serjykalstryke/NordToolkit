# Shared linux portable build configuration.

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
