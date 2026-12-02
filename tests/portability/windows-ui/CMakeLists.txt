cmake_minimum_required(VERSION 3.22)

project(nord-windows-ui-validation LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

get_filename_component(NORD_ROOT
    "${CMAKE_CURRENT_SOURCE_DIR}/../../.." ABSOLUTE)

include("${NORD_ROOT}/cmake/PortableWindows.cmake")
