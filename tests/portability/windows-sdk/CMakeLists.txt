cmake_minimum_required(VERSION 3.22)

project(nord-sdk-consumer LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)
set(CMAKE_MSVC_RUNTIME_LIBRARY "MultiThreadedDLL")

find_package(NordToolkit CONFIG REQUIRED)

add_executable(nord-sdk-gallery main.cpp)

target_compile_options(nord-sdk-gallery PRIVATE
    /utf-8
    /bigobj
)

target_link_libraries(nord-sdk-gallery PRIVATE
    Nord::Toolkit
)
