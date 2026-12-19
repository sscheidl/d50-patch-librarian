cmake_minimum_required(VERSION 3.25)

project(D50PatchLibrarian VERSION 1.0.0 LANGUAGES CXX)
set(D50_VERSION "${PROJECT_VERSION}-alpha.1")

option(D50_BUILD_APP "Build the Qt storage layer, user interface and application" ON)
option(D50_WITH_WMS "Include the Windows MIDI Services transport of the engine" OFF)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)
set(CMAKE_RUNTIME_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}/bin")

include(CTest)
include(cmake/D50Engine.cmake)

# Warning policy shared by every own target; third-party headers are external.
add_library(d50_build_options INTERFACE)
if(MSVC)
    target_compile_options(d50_build_options INTERFACE
        /W4 /WX /permissive- /utf-8 /EHsc /external:anglebrackets /external:W0 /Zc:__cplusplus)
else()
    target_compile_options(d50_build_options INTERFACE -Wall -Wextra -Wpedantic -Werror)
endif()

add_subdirectory(src)
if(BUILD_TESTING)
    add_subdirectory(tests)
endif()
