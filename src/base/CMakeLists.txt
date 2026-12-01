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

add_library(nord-toolkit-base SHARED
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
    $<$<NOT:$<PLATFORM_ID:Windows>>:file_watcher.cpp>
    geometry.cpp
    hash.cpp
    i18n.cpp
    json.cpp
    $<$<PLATFORM_ID:Windows>:local_socket_windows.cpp>
    $<$<NOT:$<PLATFORM_ID:Windows>>:local_socket.cpp>
    locale.cpp
    logging.cpp
    mime_apps.cpp
    mime_database.cpp
    mime_detection.cpp
    paths.cpp
    $<$<PLATFORM_ID:Windows>:paths_windows.cpp>
    $<$<PLATFORM_ID:Windows>:process_windows.cpp>
    $<$<PLATFORM_ID:Windows>:process_windows_spawn.cpp>
    $<$<NOT:$<PLATFORM_ID:Windows>>:process.cpp>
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

add_library(Nord::ToolkitBase ALIAS nord-toolkit-base)

set_target_properties(nord-toolkit-base PROPERTIES
    VERSION ${PROJECT_VERSION}
    SOVERSION ${PROJECT_VERSION_MAJOR}
    EXPORT_NAME ToolkitBase
)

target_include_directories(nord-toolkit-base
    PUBLIC
        $<BUILD_INTERFACE:${PROJECT_SOURCE_DIR}/src>
        $<INSTALL_INTERFACE:${CMAKE_INSTALL_INCLUDEDIR}/nord-toolkit>
)

target_compile_definitions(nord-toolkit-base PRIVATE
    CUTEFISH_LOCALE_DIR="${CMAKE_INSTALL_FULL_LOCALEDIR}"
)

target_link_libraries(nord-toolkit-base
    PRIVATE
        PkgConfig::Icu
        PkgConfig::Systemd
        $<$<PLATFORM_ID:Windows>:bcrypt>
        $<$<PLATFORM_ID:Windows>:advapi32>
        $<$<PLATFORM_ID:Windows>:shell32>
        $<$<PLATFORM_ID:Windows>:ole32>
        $<$<PLATFORM_ID:Windows>:uuid>
        Threads::Threads
)

install(TARGETS nord-toolkit-base EXPORT NordToolkitTargets
    LIBRARY DESTINATION ${CMAKE_INSTALL_LIBDIR}
)

install(FILES ${CUTEFISH_TOOLKIT_BASE_PUBLIC_HEADERS}
    DESTINATION ${CMAKE_INSTALL_INCLUDEDIR}/nord-toolkit/base
)
