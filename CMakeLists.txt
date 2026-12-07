cmake_minimum_required(VERSION 3.22)

project(nord-toolkit
    VERSION 1.0
    DESCRIPTION "Nord UI toolkit"
    LANGUAGES C CXX
)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

if(NOT CMAKE_BUILD_TYPE AND NOT CMAKE_CONFIGURATION_TYPES)
    set(CMAKE_BUILD_TYPE Release CACHE STRING "Build type" FORCE)
endif()

include(GNUInstallDirs)
include(CMakePackageConfigHelpers)
# The suite needs GoogleTest, so it is built on request (-DBUILD_TESTING=ON).
option(BUILD_TESTING "Build the tests" OFF)

# Native desktop integration is enabled by default on Linux.
set(NORD_NATIVE_DEFAULT OFF)
if(CMAKE_SYSTEM_NAME STREQUAL "Linux")
    set(NORD_NATIVE_DEFAULT ON)
endif()

option(NORD_ENABLE_NATIVE_BACKEND
    "Enable native NordOS desktop integration"
    ${NORD_NATIVE_DEFAULT})

option(NORD_ENABLE_SDL3
    "Enable the SDL3 application backend" OFF)

option(NORD_BUILD_GRAPHICS
    "Build the graphical toolkit and applications" ON)

find_package(Threads REQUIRED)

if(NORD_ENABLE_NATIVE_BACKEND)
    if(NOT CMAKE_SYSTEM_NAME STREQUAL "Linux")
        message(FATAL_ERROR
            "The native backend currently requires Linux")
    endif()

    set(NORD_BASE_CORE_ONLY OFF)

    find_package(PkgConfig REQUIRED)
    pkg_check_modules(Systemd REQUIRED IMPORTED_TARGET libsystemd)
    pkg_check_modules(Icu REQUIRED IMPORTED_TARGET icu-uc icu-i18n)
else()
    set(NORD_BASE_CORE_ONLY ON)

    find_package(ICU REQUIRED COMPONENTS uc i18n)
    find_package(Intl REQUIRED)
endif()

# Select the explicitly requested graphics backend.
if(NORD_BUILD_GRAPHICS AND NOT NORD_ENABLE_NATIVE_BACKEND)
    if(NOT NORD_ENABLE_SDL3)
        message(FATAL_ERROR
            "Portable graphics require NORD_ENABLE_SDL3=ON")
    endif()

    if(BUILD_TESTING)
        message(FATAL_ERROR
            "Use the portable validation suites for SDL3 testing")
    endif()

    set(NORD_ROOT "${CMAKE_CURRENT_SOURCE_DIR}")

    add_subdirectory(src/base)

    if(WIN32)
        set(NORD_BUILD_WINDOWS_GALLERY ON)
        include(cmake/PortableWindows.cmake)
    elseif(APPLE)
        include(cmake/PortableMacOS.cmake)
    elseif(CMAKE_SYSTEM_NAME STREQUAL "Linux")
        include(cmake/PortableLinux.cmake)
    else()
        message(FATAL_ERROR
            "Unsupported portable desktop platform")
    endif()

elseif(NORD_BUILD_GRAPHICS)
    if(NORD_ENABLE_SDL3)
        find_package(SDL3 CONFIG REQUIRED)
    endif()

    pkg_check_modules(WaylandClient REQUIRED IMPORTED_TARGET wayland-client>=1.23 wayland-egl)
    pkg_check_modules(Egl REQUIRED IMPORTED_TARGET egl)
    pkg_check_modules(GlesV2 REQUIRED IMPORTED_TARGET glesv2)
    pkg_check_modules(Fontconfig REQUIRED IMPORTED_TARGET fontconfig)
    pkg_check_modules(Xkbcommon REQUIRED IMPORTED_TARGET xkbcommon)
    # Decoders for the image formats Skia leaves out.
    pkg_check_modules(ImageCodecs REQUIRED IMPORTED_TARGET
        libpng libwebp libwebpdemux libtiff-4 libheif zlib)
    # JPEG XL is opened on first use (src/ui/jxl_library.cpp), by the names the
    # libraries give themselves.
    pkg_check_modules(Jxl REQUIRED libjxl libjxl_threads)
    foreach(library jxl jxl_threads)
        find_library(CUTEFISH_${library}_PATH NAMES ${library} HINTS ${Jxl_LIBRARY_DIRS} REQUIRED)
        execute_process(COMMAND ${CMAKE_OBJDUMP} -p ${CUTEFISH_${library}_PATH} OUTPUT_VARIABLE dynamic)
        if(NOT dynamic MATCHES "SONAME +([^\n]+)")
            message(FATAL_ERROR "No SONAME in ${CUTEFISH_${library}_PATH}")
        endif()
        set(CUTEFISH_${library}_SONAME ${CMAKE_MATCH_1})
    endforeach()
    pkg_check_modules(SkiaDependencies REQUIRED IMPORTED_TARGET
        freetype2 harfbuzz icu-uc libpng libjpeg zlib expat)
    pkg_check_modules(WaylandProtocols REQUIRED wayland-protocols>=1.39)
    if(NOT WAYLAND_PROTOCOLS_DATADIR)
        pkg_get_variable(WAYLAND_PROTOCOLS_DATADIR wayland-protocols pkgdatadir)
    endif()
    if(NOT WAYLAND_SCANNER)
        pkg_get_variable(WAYLAND_SCANNER wayland-scanner wayland_scanner)
    endif()

    include(cmake/Skia.cmake)
    include(cmake/NordTranslations.cmake)

    add_subdirectory(src)
    add_subdirectory(examples)
    if(BUILD_TESTING)
        enable_testing()
        add_subdirectory(tests)
    endif()

    nord_add_translations(nord-toolkit SOURCES src/base src/ui)

else()
    add_subdirectory(src/base)
endif()

# Common SDK redistribution notices.
install(FILES
    "${CMAKE_CURRENT_SOURCE_DIR}/LICENSE"
    DESTINATION
        "${CMAKE_INSTALL_DATADIR}/licenses/nord-toolkit"
)

if(NORD_BUILD_GRAPHICS)
    install(FILES
        "${CMAKE_CURRENT_SOURCE_DIR}/third_party/skia/LICENSE"
        DESTINATION
            "${CMAKE_INSTALL_DATADIR}/licenses/nord-toolkit/skia"
    )

    install(FILES
        "${CMAKE_CURRENT_SOURCE_DIR}/third_party/skia/modules/skcms/LICENSE"
        DESTINATION
            "${CMAKE_INSTALL_DATADIR}/licenses/nord-toolkit/skcms"
    )
endif()

# Notices for bundled cross-platform Skia dependencies.
if(NORD_BUILD_GRAPHICS AND (WIN32 OR APPLE))
    install(DIRECTORY
        "${CMAKE_CURRENT_SOURCE_DIR}/third_party/skia-notices/"
        DESTINATION
            "${CMAKE_INSTALL_DATADIR}/licenses/nord-toolkit/skia-dependencies"
    )
endif()

install(EXPORT NordToolkitTargets
    NAMESPACE Nord::
    DESTINATION ${CMAKE_INSTALL_LIBDIR}/cmake/NordToolkit
)


configure_package_config_file(cmake/NordToolkitConfig.cmake.in
    ${CMAKE_CURRENT_BINARY_DIR}/NordToolkitConfig.cmake
    INSTALL_DESTINATION ${CMAKE_INSTALL_LIBDIR}/cmake/NordToolkit
)
write_basic_package_version_file(${CMAKE_CURRENT_BINARY_DIR}/NordToolkitConfigVersion.cmake
    COMPATIBILITY SameMajorVersion
)
install(FILES
    ${CMAKE_CURRENT_BINARY_DIR}/NordToolkitConfig.cmake
    ${CMAKE_CURRENT_BINARY_DIR}/NordToolkitConfigVersion.cmake
    cmake/NordTranslations.cmake
    cmake/NordTranslationsUpdate.cmake
    cmake/NordTranslationsCheck.cmake
    DESTINATION ${CMAKE_INSTALL_LIBDIR}/cmake/NordToolkit
)
