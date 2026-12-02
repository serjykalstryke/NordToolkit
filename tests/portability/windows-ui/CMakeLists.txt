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

    find_library(NORD_WEBP_LIBRARY
        NAMES webp libwebp REQUIRED)

    find_library(NORD_WEBP_DEMUX_LIBRARY
        NAMES webpdemux libwebpdemux REQUIRED)

    find_library(NORD_HEIF_LIBRARY
        NAMES heif libheif REQUIRED)

    find_library(NORD_JXL_LIBRARY
        NAMES jxl libjxl REQUIRED)

    find_library(NORD_JXL_THREADS_LIBRARY
        NAMES jxl_threads libjxl_threads REQUIRED)

    # Build the already validated production base DLL.
    set(NORD_ENABLE_NATIVE_BACKEND OFF)
    set(NORD_ENABLE_SDL3 OFF)
    set(NORD_BUILD_GRAPHICS OFF)
    set(BUILD_TESTING OFF)

    add_subdirectory(
        "${NORD_ROOT}"
        "${CMAKE_CURRENT_BINARY_DIR}/production-base"
    )

    # Generate the same embedded icons as the native toolkit.
    file(GLOB NORD_ICONS CONFIGURE_DEPENDS
        "${NORD_ROOT}/data/icons/*.svg")

    string(REPLACE ";" "|" NORD_ICON_LIST "${NORD_ICONS}")

    set(NORD_EMBEDDED_ICONS
        "${CMAKE_CURRENT_BINARY_DIR}/embedded_files.cpp")

    add_custom_command(
        OUTPUT "${NORD_EMBEDDED_ICONS}"
        COMMAND ${CMAKE_COMMAND}
            "-DOUTPUT=${NORD_EMBEDDED_ICONS}"
            "-DFILES=${NORD_ICON_LIST}"
            -P "${NORD_ROOT}/cmake/EmbedFiles.cmake"
        DEPENDS
            ${NORD_ICONS}
            "${NORD_ROOT}/cmake/EmbedFiles.cmake"
        VERBATIM
    )

    add_library(nord-toolkit SHARED
        "${NORD_EMBEDDED_ICONS}"
    )

    add_library(Nord::Toolkit ALIAS nord-toolkit)

    set_target_properties(nord-toolkit PROPERTIES
        WINDOWS_EXPORT_ALL_SYMBOLS ON
        VERSION 1.0
        SOVERSION 1
        EXPORT_NAME Toolkit
    )

    target_include_directories(nord-toolkit
        PUBLIC
            $<BUILD_INTERFACE:${NORD_ROOT}/src>
            $<INSTALL_INTERFACE:include/nord-toolkit>
        PRIVATE
            "${SKIA_ROOT}"
    )

    # Consumers must use the same public class layouts.
    target_compile_definitions(nord-toolkit PUBLIC
        NORD_TOOLKIT_PORTABLE_ONLY=1
        NORD_TOOLKIT_HAS_SDL3=1
        NOMINMAX
        WIN32_LEAN_AND_MEAN
    )

    target_compile_features(nord-toolkit PUBLIC cxx_std_20)

    add_executable(nord-gallery-windows
        "${NORD_ROOT}/examples/gallery/main.cpp"
    )

    target_compile_options(nord-gallery-windows PRIVATE
        /utf-8
        /bigobj
    )

    set_target_properties(
        nord-windows-ui
        nord-toolkit
        nord-gallery-windows
        PROPERTIES
        MSVC_RUNTIME_LIBRARY "MultiThreadedDLL"
    )

    target_link_libraries(nord-toolkit
        PUBLIC
            Nord::ToolkitBase
        PRIVATE
            nord-windows-ui

        ${SKIA_LIBRARIES}

        SDL3::SDL3
        ICU::uc
        ICU::i18n
        Intl::Intl
        Threads::Threads
        Freetype::Freetype
        TIFF::TIFF

        ${NORD_WEBP_LIBRARY}
        ${NORD_WEBP_DEMUX_LIBRARY}
        ${NORD_HEIF_LIBRARY}
        ${NORD_JXL_LIBRARY}
        ${NORD_JXL_THREADS_LIBRARY}

        Ole32
        OleAut32
        FontSub
        User32
        Usp10
        Gdi32
        Advapi32
        uuid
    )


    # Install the portable graphics SDK alongside ToolkitBase.
    include(GNUInstallDirs)

    install(TARGETS nord-toolkit
        EXPORT NordToolkitTargets
        RUNTIME DESTINATION ${CMAKE_INSTALL_BINDIR}
        LIBRARY DESTINATION ${CMAKE_INSTALL_LIBDIR}
        ARCHIVE DESTINATION ${CMAKE_INSTALL_LIBDIR}
    )

    file(STRINGS "${NORD_ROOT}/src/CMakeLists.txt"
        SDK_HEADERS
        REGEX "^    ui/[^ ]+\\.h$")

    list(TRANSFORM SDK_HEADERS STRIP)
    list(REMOVE_DUPLICATES SDK_HEADERS)

    list(REMOVE_ITEM SDK_HEADERS
        ui/embedded_gpu.h
        ui/embedded_host.h
        ui/embedded_window.h
        ui/subsurface.h
        ui/trusted_connection.h
    )

    foreach(header IN LISTS SDK_HEADERS)
        install(FILES "${NORD_ROOT}/src/${header}"
            DESTINATION
                "${CMAKE_INSTALL_INCLUDEDIR}/nord-toolkit/ui"
        )
    endforeach()

    install(DIRECTORY "${NORD_ROOT}/data/fonts/lora/"
        DESTINATION
            "${CMAKE_INSTALL_DATADIR}/fonts/truetype/nord-lora"
    )

    # The Gallery now consumes the toolkit as an application.
    target_link_libraries(nord-gallery-windows PRIVATE
        Nord::Toolkit
    )

    add_custom_command(
        TARGET nord-gallery-windows POST_BUILD
        COMMAND ${CMAKE_COMMAND} -E copy_if_different
            $<TARGET_FILE:nord-toolkit-base>
            $<TARGET_FILE_DIR:nord-gallery-windows>
        COMMAND ${CMAKE_COMMAND} -E copy_directory
            "${NORD_ROOT}/data/fonts/lora"
            "$<TARGET_FILE_DIR:nord-gallery-windows>/nord-fonts"
    )

endif()
