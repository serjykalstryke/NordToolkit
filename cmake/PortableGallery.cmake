# Shared portable graphics library and Gallery build.
# Platform entry points supply validated Skia libraries
# and their native system dependencies.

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

# Reuse the production base when configured from the root.
# Legacy validation entry points remain supported.
if(NOT TARGET nord-toolkit-base)
    set(NORD_ENABLE_NATIVE_BACKEND OFF)
    set(NORD_ENABLE_SDL3 OFF)
    set(NORD_BUILD_GRAPHICS OFF)
    set(BUILD_TESTING OFF)

    add_subdirectory(
        "${NORD_ROOT}"
        "${CMAKE_CURRENT_BINARY_DIR}/production-base"
    )
endif()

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
)

if(WIN32)
    target_compile_definitions(nord-toolkit PUBLIC
        NOMINMAX
        WIN32_LEAN_AND_MEAN)
endif()

target_compile_features(nord-toolkit PUBLIC cxx_std_20)

add_executable(${NORD_GALLERY_TARGET}
    "${NORD_ROOT}/examples/gallery/main.cpp"
)

if(MSVC)
    target_compile_options(${NORD_GALLERY_TARGET} PRIVATE
        /utf-8
        /bigobj
    )

    set_target_properties(
        ${NORD_PORTABLE_UI_TARGET}
        nord-toolkit
        ${NORD_GALLERY_TARGET}
        PROPERTIES
        MSVC_RUNTIME_LIBRARY "MultiThreadedDLL"
    )
endif()

target_link_libraries(nord-toolkit
    PUBLIC
        Nord::ToolkitBase
    PRIVATE
        ${NORD_PORTABLE_UI_TARGET}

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

    ${NORD_PORTABLE_SYSTEM_LIBRARIES}
)


# Install the portable graphics SDK alongside ToolkitBase.
include(GNUInstallDirs)

if(APPLE)
    set_target_properties(
        nord-toolkit
        nord-toolkit-base
        PROPERTIES
        INSTALL_RPATH "@loader_path"
        INSTALL_RPATH_USE_LINK_PATH FALSE
    )

    set_target_properties(
        ${NORD_GALLERY_TARGET}
        PROPERTIES
        INSTALL_RPATH
            "@loader_path/../${CMAKE_INSTALL_LIBDIR}"
        INSTALL_RPATH_USE_LINK_PATH FALSE
    )
elseif(CMAKE_SYSTEM_NAME STREQUAL "Linux")
    set_target_properties(
        nord-toolkit
        nord-toolkit-base
        PROPERTIES
        INSTALL_RPATH "$ORIGIN"
        INSTALL_RPATH_USE_LINK_PATH FALSE
    )

    set_target_properties(
        ${NORD_GALLERY_TARGET}
        PROPERTIES
        INSTALL_RPATH "$ORIGIN/../${CMAKE_INSTALL_LIBDIR}"
        INSTALL_RPATH_USE_LINK_PATH FALSE
    )
endif()

install(TARGETS ${NORD_GALLERY_TARGET}
    RUNTIME DESTINATION ${CMAKE_INSTALL_BINDIR}
)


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
target_link_libraries(${NORD_GALLERY_TARGET} PRIVATE
    Nord::Toolkit
)

if(WIN32)
    add_custom_command(
        TARGET ${NORD_GALLERY_TARGET} POST_BUILD
        COMMAND ${CMAKE_COMMAND} -E copy_if_different
            $<TARGET_FILE:nord-toolkit-base>
            $<TARGET_FILE_DIR:${NORD_GALLERY_TARGET}>
    )
endif()

add_custom_command(
    TARGET ${NORD_GALLERY_TARGET} POST_BUILD
    COMMAND ${CMAKE_COMMAND} -E copy_directory
        "${NORD_ROOT}/data/fonts/lora"
        "$<TARGET_FILE_DIR:${NORD_GALLERY_TARGET}>/nord-fonts"
)
