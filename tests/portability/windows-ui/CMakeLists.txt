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

find_package(SDL3 CONFIG REQUIRED)
find_package(ICU REQUIRED COMPONENTS uc i18n)
find_package(Intl REQUIRED)
find_package(Threads REQUIRED)
find_package(Freetype REQUIRED)
find_package(TIFF REQUIRED)

find_path(NORD_HEIF_INCLUDE_DIR
    NAMES libheif/heif.h REQUIRED)

find_path(NORD_JXL_INCLUDE_DIR
    NAMES jxl/decode.h REQUIRED)
find_path(NORD_WEBP_INCLUDE_DIR
    NAMES webp/demux.h
    REQUIRED)

# Derive the source inventory from the production toolkit.
file(STRINGS "${NORD_ROOT}/src/CMakeLists.txt"
    UI_SOURCES
    REGEX "^    ui/[^ ]+\\.cpp$")

list(TRANSFORM UI_SOURCES STRIP)
list(REMOVE_DUPLICATES UI_SOURCES)

# Explicitly deferred platform-specific implementations.
list(REMOVE_ITEM UI_SOURCES
    ui/embedded_gpu.cpp
    ui/embedded_window.cpp
    ui/dmabuf_image.cpp
    ui/subsurface.cpp
    ui/trusted_connection.cpp
    ui/jxl_library.cpp
    ui/thumbnail_cache.cpp
)

list(APPEND UI_SOURCES
    ui/sdl_platform_window.cpp
    ui/thumbnail_cache_portable.cpp
)

list(TRANSFORM UI_SOURCES
    PREPEND "${NORD_ROOT}/src/")

list(LENGTH UI_SOURCES UI_SOURCE_COUNT)

message(STATUS
    "Checking ${UI_SOURCE_COUNT} production UI sources")

add_library(nord-windows-ui OBJECT
    ${UI_SOURCES}
    "${NORD_ROOT}/examples/gallery/main.cpp"
)

target_include_directories(nord-windows-ui PRIVATE
    "${NORD_ROOT}/src"
    "${SKIA_ROOT}"
    "${NORD_WEBP_INCLUDE_DIR}"
    "${NORD_HEIF_INCLUDE_DIR}"
    "${NORD_JXL_INCLUDE_DIR}"
)

target_compile_definitions(nord-windows-ui PRIVATE
    NORD_TOOLKIT_PORTABLE_ONLY=1
    NORD_TOOLKIT_HAS_SDL3=1

    NOMINMAX
    WIN32_LEAN_AND_MEAN
    _USE_MATH_DEFINES

    # Public Skia definitions from the successful Windows GN build.
    SK_TYPEFACE_FACTORY_DIRECTWRITE
    SK_FONTMGR_DIRECTWRITE_AVAILABLE
    SK_FONTMGR_GDI_AVAILABLE
    SK_ENABLE_PRECOMPILE
    SK_DISABLE_TRACING
    SK_ENABLE_PARAGRAPH
    SK_UNICODE_AVAILABLE
    SK_UNICODE_ICU_IMPLEMENTATION
    SK_SHAPER_PRIMITIVE_AVAILABLE
    SK_SHAPER_HARFBUZZ_AVAILABLE
    SK_SHAPER_UNICODE_AVAILABLE
    SK_CODEC_DECODES_ICO
    SK_CODEC_DECODES_PNG
    SK_CODEC_DECODES_PNG_WITH_LIBPNG
    SK_CODEC_ENCODES_PNG
    SK_CODEC_ENCODES_PNG_WITH_LIBPNG
    SK_CODEC_ENCODES_JPEG
    SK_CODEC_DECODES_JPEG
    SK_CODEC_DECODES_BMP
    SK_CODEC_DECODES_WBMP
    SK_SUPPORT_XPS
    SK_XML
)

target_compile_options(nord-windows-ui PRIVATE
    /utf-8
    /bigobj
    /MP4
)

target_link_libraries(nord-windows-ui PRIVATE
    SDL3::SDL3
    ICU::uc
    ICU::i18n
    Intl::Intl
    Threads::Threads
    Freetype::Freetype
    TIFF::TIFF
)
