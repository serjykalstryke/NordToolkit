# The part of the toolkit that needs neither a display nor Skia, for
# services and daemons as well as applications.
set(CUTEFISH_TOOLKIT_BASE_PUBLIC_HEADERS
    application_bundle.h
    application_registry.h
    auto_reset.h
    byte_stream.h
    collator.h
    command_line.h
    dbus.h
    dbus_types.h
    elapsed_timer.h
    desktop_entry.h
    event_loop.h
    file.h
    file_watcher.h
    geometry.h
    hash.h
    i18n.h
    json.h
    local_socket.h
    locale.h
    logging.h
    lru_cache.h
    mime_apps.h
    mime_database.h
    paths.h
    process.h
    property_list.h
    region.h
    session_language.h
    settings.h
    signal.h
    strings.h
    thread_pool.h
    timer.h
    transform.h
    url.h
    uuid.h
    user_api.h
    weak_ptr.h
)

set(NORD_TOOLKIT_BASE_SOURCES
    application_bundle.cpp
    application_registry.cpp
    collator.cpp
    command_line.cpp
    dbus.cpp
    desktop_entry.cpp
    event_loop.cpp
    $<$<PLATFORM_ID:Windows>:file_windows.cpp>
    $<$<NOT:$<PLATFORM_ID:Windows>>:file.cpp>
    $<$<PLATFORM_ID:Windows>:file_watcher_windows.cpp>
    $<$<PLATFORM_ID:Darwin>:file_watcher_macos.cpp>
    $<$<PLATFORM_ID:Linux>:file_watcher.cpp>
    geometry.cpp
    hash.cpp
    i18n.cpp
    json.cpp
    $<$<PLATFORM_ID:Windows>:local_socket_windows.cpp>
    $<$<PLATFORM_ID:Linux>:local_socket.cpp>
    $<$<PLATFORM_ID:Darwin>:local_socket_macos.cpp>
    locale.cpp
    logging.cpp
    mime_apps.cpp
    mime_database.cpp
    mime_detection.cpp
    paths.cpp
    $<$<PLATFORM_ID:Windows>:paths_windows.cpp>
    $<$<PLATFORM_ID:Windows>:process_windows.cpp>
    $<$<PLATFORM_ID:Windows>:process_windows_spawn.cpp>
    $<$<PLATFORM_ID:Linux>:process.cpp>
    $<$<PLATFORM_ID:Darwin>:process_macos.cpp>
    $<$<PLATFORM_ID:Darwin>:process_macos_spawn.cpp>
    property_list.cpp
    region.cpp
    session_language.cpp
    settings.cpp
    strings.cpp
    thread_pool.cpp
    timer.cpp
    transform.cpp
    url.cpp
    uuid.cpp
    user_api.cpp
)

# Transitional portable-core validation.
if(NORD_BASE_CORE_ONLY)
    list(REMOVE_ITEM NORD_TOOLKIT_BASE_SOURCES
        application_bundle.cpp
        application_registry.cpp
        dbus.cpp
        desktop_entry.cpp
        mime_apps.cpp
        mime_database.cpp
        mime_detection.cpp
        session_language.cpp
        user_api.cpp
    )

    list(REMOVE_ITEM CUTEFISH_TOOLKIT_BASE_PUBLIC_HEADERS
        application_bundle.h
        application_registry.h
        dbus.h
        dbus_types.h
        desktop_entry.h
        mime_apps.h
        mime_database.h
        session_language.h
        user_api.h
    )
endif()

add_library(nord-toolkit-base SHARED
    ${NORD_TOOLKIT_BASE_SOURCES}
)

if(WIN32)
    set_target_properties(nord-toolkit-base PROPERTIES
        WINDOWS_EXPORT_ALL_SYMBOLS ON
    )
endif()

add_library(Nord::ToolkitBase ALIAS nord-toolkit-base)

set_target_properties(nord-toolkit-base PROPERTIES
    VERSION ${PROJECT_VERSION}
    SOVERSION ${PROJECT_VERSION_MAJOR}
    EXPORT_NAME ToolkitBase
)

target_include_directories(nord-toolkit-base
    PRIVATE
        ${CMAKE_CURRENT_SOURCE_DIR}/../../third_party/fast_float/include
    PUBLIC
        $<BUILD_INTERFACE:${CMAKE_CURRENT_SOURCE_DIR}/..>
        $<INSTALL_INTERFACE:${CMAKE_INSTALL_INCLUDEDIR}/nord-toolkit>
)

target_compile_definitions(nord-toolkit-base PRIVATE
    CUTEFISH_LOCALE_DIR="${CMAKE_INSTALL_FULL_LOCALEDIR}"
)

target_link_libraries(nord-toolkit-base
    PRIVATE
        $<$<PLATFORM_ID:Windows>:bcrypt>
        $<$<PLATFORM_ID:Windows>:advapi32>
        $<$<PLATFORM_ID:Windows>:shell32>
        $<$<PLATFORM_ID:Windows>:ole32>
        $<$<PLATFORM_ID:Windows>:uuid>
        Threads::Threads
)

if(APPLE)
    find_library(NORD_CORESERVICES CoreServices REQUIRED)
    find_library(NORD_COREFOUNDATION CoreFoundation REQUIRED)
    target_link_libraries(nord-toolkit-base PRIVATE
        ${NORD_CORESERVICES}
        ${NORD_COREFOUNDATION})
endif()

if(NORD_BASE_CORE_ONLY)
    target_link_libraries(nord-toolkit-base PRIVATE
        ICU::uc ICU::i18n Intl::Intl
    )
else()
    target_link_libraries(nord-toolkit-base PRIVATE
        PkgConfig::Icu
        PkgConfig::Systemd
    )
endif()

install(TARGETS nord-toolkit-base EXPORT NordToolkitTargets
    LIBRARY DESTINATION ${CMAKE_INSTALL_LIBDIR}
    RUNTIME DESTINATION ${CMAKE_INSTALL_BINDIR}
    ARCHIVE DESTINATION ${CMAKE_INSTALL_LIBDIR}
)

install(FILES ${CUTEFISH_TOOLKIT_BASE_PUBLIC_HEADERS}
    DESTINATION ${CMAKE_INSTALL_INCLUDEDIR}/nord-toolkit/base
)


# Bundled numeric conversion dependency notices.
file(GLOB NORD_FAST_FLOAT_LICENSES
    "${CMAKE_CURRENT_SOURCE_DIR}/../../third_party/fast_float/LICENSE*")

install(FILES
    ${NORD_FAST_FLOAT_LICENSES}
    "${CMAKE_CURRENT_SOURCE_DIR}/../../third_party/fast_float/UPSTREAM.txt"
    DESTINATION
        ${CMAKE_INSTALL_DATADIR}/licenses/nord-toolkit/fast_float
)
