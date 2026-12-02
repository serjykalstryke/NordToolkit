cmake_minimum_required(VERSION 3.22)

project(nord-portability-tests VERSION 1.0 LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

find_package(Threads REQUIRED)

add_executable(nord-portability-tests
    smoke.cpp
    ../../src/base/event_loop.cpp
    ../../src/base/uuid.cpp
    ../../src/base/paths.cpp
)

if(WIN32)
    target_sources(nord-portability-tests PRIVATE
        ../../src/base/file_windows.cpp
        ../../src/base/paths_windows.cpp
        ../../src/base/file_watcher_windows.cpp)
    target_link_libraries(nord-portability-tests PRIVATE
        bcrypt shell32 ole32 uuid)
else()
    target_sources(nord-portability-tests PRIVATE
        ../../src/base/file.cpp)
endif()

if(APPLE)
    find_library(NORD_CORESERVICES CoreServices REQUIRED)
    find_library(NORD_COREFOUNDATION CoreFoundation REQUIRED)

    target_sources(nord-portability-tests PRIVATE
        ../../src/base/file_watcher_macos.cpp)

    target_link_libraries(nord-portability-tests PRIVATE
        ${NORD_CORESERVICES}
        ${NORD_COREFOUNDATION})
endif()

target_include_directories(nord-portability-tests PRIVATE
    ../../src)

target_compile_definitions(nord-portability-tests PRIVATE
    NORD_TEST_PORTABLE_EVENT_LOOP)

target_link_libraries(nord-portability-tests PRIVATE
    Threads::Threads)

enable_testing()

add_test(
    NAME nord-portability
    COMMAND nord-portability-tests
)

set_tests_properties(nord-portability PROPERTIES
    TIMEOUT 45)

if(WIN32)
    add_executable(nord-process-spawn-tests
        process_spawn.cpp
        ../../src/base/process_windows_spawn.cpp
        ../../src/base/file_windows.cpp
        ../../src/base/uuid.cpp
        ../../src/base/paths.cpp
        ../../src/base/paths_windows.cpp
    )

    target_include_directories(
        nord-process-spawn-tests PRIVATE ../../src)

    target_link_libraries(
        nord-process-spawn-tests PRIVATE
        bcrypt shell32 ole32 uuid)

    if(MINGW)
        target_link_options(
            nord-process-spawn-tests PRIVATE -municode)
    endif()

    add_test(
        NAME nord-process-spawn
        COMMAND nord-process-spawn-tests)

    set_tests_properties(
        nord-process-spawn PROPERTIES TIMEOUT 30)
endif()

if(WIN32)
    add_executable(nord-process-managed-tests
        process_managed.cpp
        ../../src/base/process_windows.cpp
        ../../src/base/process_windows_spawn.cpp
        ../../src/base/event_loop.cpp
        ../../src/base/file_windows.cpp
        ../../src/base/uuid.cpp
        ../../src/base/paths.cpp
        ../../src/base/paths_windows.cpp
    )

    target_include_directories(
        nord-process-managed-tests PRIVATE ../../src)

    target_link_libraries(
        nord-process-managed-tests PRIVATE
        bcrypt shell32 ole32 uuid Threads::Threads)

    if(MINGW)
        target_link_options(
            nord-process-managed-tests PRIVATE -municode)
    endif()

    add_test(
        NAME nord-process-managed
        COMMAND nord-process-managed-tests)

    set_tests_properties(
        nord-process-managed PROPERTIES TIMEOUT 60)
endif()

if(WIN32)
    add_executable(nord-local-socket-tests
        local_socket.cpp
        ../../src/base/local_socket_windows.cpp
        ../../src/base/event_loop.cpp
        ../../src/base/uuid.cpp
    )

    target_include_directories(
        nord-local-socket-tests PRIVATE ../../src)

    target_link_libraries(
        nord-local-socket-tests PRIVATE
        bcrypt advapi32 Threads::Threads)

    add_test(
        NAME nord-local-socket
        COMMAND nord-local-socket-tests)

    set_tests_properties(
        nord-local-socket PROPERTIES TIMEOUT 60)
endif()


if(APPLE)
    add_executable(nord-macos-process-spawn-tests
        process_spawn_macos.cpp
        ../../src/base/process_macos_spawn.cpp
    )

    target_include_directories(
        nord-macos-process-spawn-tests PRIVATE ../../src)

    add_test(
        NAME nord-macos-process-spawn
        COMMAND nord-macos-process-spawn-tests)

    set_tests_properties(
        nord-macos-process-spawn PROPERTIES TIMEOUT 30)
endif()

if(APPLE)
    add_executable(nord-macos-process-managed-tests
        process_managed_macos.cpp
        ../../src/base/process_macos.cpp
        ../../src/base/process_macos_spawn.cpp
        ../../src/base/event_loop.cpp
        ../../src/base/file.cpp
    )

    target_include_directories(
        nord-macos-process-managed-tests PRIVATE
        ../../src)

    target_link_libraries(
        nord-macos-process-managed-tests PRIVATE
        Threads::Threads)

    add_test(
        NAME nord-macos-process-managed
        COMMAND nord-macos-process-managed-tests)

    set_tests_properties(
        nord-macos-process-managed PROPERTIES TIMEOUT 60)
endif()

if(APPLE)
    add_executable(nord-macos-local-socket-tests
        local_socket_macos.cpp
        ../../src/base/local_socket_macos.cpp
        ../../src/base/event_loop.cpp
        ../../src/base/file.cpp
    )

    target_include_directories(
        nord-macos-local-socket-tests PRIVATE
        ../../src)

    target_link_libraries(
        nord-macos-local-socket-tests PRIVATE
        Threads::Threads)

    add_test(
        NAME nord-macos-local-socket
        COMMAND nord-macos-local-socket-tests)

    set_tests_properties(
        nord-macos-local-socket PROPERTIES TIMEOUT 60)
endif()

add_executable(nord-json-number-tests
    json_numbers.cpp
    ../../src/base/json.cpp
)

target_include_directories(nord-json-number-tests
    PRIVATE
        ../../src
        ../../third_party/fast_float/include)

add_test(
    NAME nord-json-numbers
    COMMAND nord-json-number-tests)

set_tests_properties(nord-json-numbers
    PROPERTIES TIMEOUT 30)

option(NORD_TEST_BASE_LIBRARY
    "Build and validate the production portable base library" OFF)

if(NORD_TEST_BASE_LIBRARY)
    set(NORD_ENABLE_NATIVE_BACKEND OFF)
    set(NORD_ENABLE_SDL3 OFF)
    set(NORD_BUILD_GRAPHICS OFF)
    set(BUILD_TESTING OFF)

    add_subdirectory(
        ../..
        ${CMAKE_CURRENT_BINARY_DIR}/production-base
    )

    add_executable(nord-base-library-tests smoke.cpp)

    target_compile_definitions(
        nord-base-library-tests PRIVATE
        NORD_TEST_BASE_LOCALE=1)

    target_link_libraries(nord-base-library-tests PRIVATE
        Nord::ToolkitBase
        Threads::Threads
    )

    if(WIN32)
        add_custom_command(TARGET nord-base-library-tests
            POST_BUILD
            COMMAND ${CMAKE_COMMAND} -E copy_if_different
                $<TARGET_FILE:nord-toolkit-base>
                $<TARGET_FILE_DIR:nord-base-library-tests>
        )
    endif()

    if(APPLE)
        add_executable(nord-macos-base-process-tests
            process_managed_macos.cpp)

        target_link_libraries(nord-macos-base-process-tests
            PRIVATE Nord::ToolkitBase Threads::Threads)

        add_test(
            NAME nord-macos-base-process
            COMMAND nord-macos-base-process-tests)

        add_executable(nord-macos-base-ipc-tests
            local_socket_macos.cpp)

        target_link_libraries(nord-macos-base-ipc-tests
            PRIVATE Nord::ToolkitBase Threads::Threads)

        add_test(
            NAME nord-macos-base-ipc
            COMMAND nord-macos-base-ipc-tests)

        set_tests_properties(
            nord-macos-base-process
            nord-macos-base-ipc
            PROPERTIES TIMEOUT 60)
    endif()

    add_test(
        NAME nord-base-library
        COMMAND nord-base-library-tests
    )

    set_tests_properties(
        nord-base-library PROPERTIES TIMEOUT 30)
endif()
