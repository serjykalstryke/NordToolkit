# Shared portable SDL3 toolkit compilation.
# Native NordOS graphics are configured separately.

find_package(SDL3 CONFIG REQUIRED)
find_package(ICU REQUIRED COMPONENTS uc i18n)
find_package(Intl REQUIRED)
find_package(Threads REQUIRED)
find_package(Freetype REQUIRED)
find_package(TIFF REQUIRED)
find_package(ZLIB REQUIRED)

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

add_library(${NORD_PORTABLE_UI_TARGET} OBJECT
    ${UI_SOURCES}
)

target_include_directories(${NORD_PORTABLE_UI_TARGET} PRIVATE
    "${NORD_ROOT}/src"
    "${SKIA_ROOT}"
    "${NORD_WEBP_INCLUDE_DIR}"
    "${NORD_HEIF_INCLUDE_DIR}"
    "${NORD_JXL_INCLUDE_DIR}"
)

target_compile_definitions(${NORD_PORTABLE_UI_TARGET} PRIVATE
    NORD_TOOLKIT_PORTABLE_ONLY=1
    NORD_TOOLKIT_HAS_SDL3=1
)

if(WIN32)
target_compile_definitions(${NORD_PORTABLE_UI_TARGET} PRIVATE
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

target_compile_options(${NORD_PORTABLE_UI_TARGET} PRIVATE
    /utf-8
    /bigobj
    /MP4
)

elseif(APPLE)
    # Import the actual definitions from the validated
    # Skia build for this architecture.
    file(STRINGS
        "${NORD_SKIA_SDK}/metadata/compile-definitions.txt"
        NORD_SKIA_DEFINITIONS
        REGEX "^SK_[A-Za-z0-9_]+(=.*)?$")

    list(FIND NORD_SKIA_DEFINITIONS
        "SK_FONTMGR_CORETEXT_AVAILABLE"
        CORETEXT_INDEX)

    if(CORETEXT_INDEX EQUAL -1)
        message(FATAL_ERROR
            "Skia CoreText configuration is missing")
    endif()

    target_compile_definitions(${NORD_PORTABLE_UI_TARGET}
        PRIVATE ${NORD_SKIA_DEFINITIONS})

elseif(CMAKE_SYSTEM_NAME STREQUAL "Linux")
    target_link_libraries(${NORD_PORTABLE_UI_TARGET}
        PRIVATE skia)
else()
    message(FATAL_ERROR
        "Portable desktop build configuration unavailable")
endif()

set_target_properties(${NORD_PORTABLE_UI_TARGET}
    PROPERTIES POSITION_INDEPENDENT_CODE ON)

target_link_libraries(${NORD_PORTABLE_UI_TARGET} PRIVATE
    SDL3::SDL3
    ICU::uc
    ICU::i18n
    Intl::Intl
    Threads::Threads
    Freetype::Freetype
    TIFF::TIFF
    ZLIB::ZLIB
)
