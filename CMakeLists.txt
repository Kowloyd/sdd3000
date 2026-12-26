cmake_minimum_required(VERSION 3.22)

set(CMAKE_OSX_DEPLOYMENT_TARGET "10.15" CACHE STRING "Oldest supported macOS")

project(RackDelay VERSION 0.8.0 LANGUAGES C CXX)

# Working title. Change these before release; the bundle ID and codes identify
# the plugin to hosts, so they must not change after that.
set(PRODUCT_TITLE "RackDelay 64" CACHE STRING "Name shown in hosts")

option(RACKDELAY_BUILD_PLUGIN "Build the JUCE plugin (OFF = DSP library only)" ON)
option(RACKDELAY_BUILD_TESTS "Build the automated tests" ON)
option(RACKDELAY_INSTALL_PLUGIN "Copy the plugin to the user's plugin folder after building" OFF)
set(RACKDELAY_JUCE_PATH "" CACHE PATH "Existing JUCE checkout; empty = download the pinned version")

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)
set(CMAKE_POSITION_INDEPENDENT_CODE ON)
# Windows: no separate Visual C++ runtime for users to install.
set(CMAKE_MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>")
set_property(GLOBAL PROPERTY USE_FOLDERS ON)

if(NOT CMAKE_BUILD_TYPE AND NOT CMAKE_CONFIGURATION_TYPES)
    set(CMAKE_BUILD_TYPE Release CACHE STRING "" FORCE)
endif()

add_library(rackdelay_warnings INTERFACE)
if(MSVC)
    target_compile_options(rackdelay_warnings INTERFACE /W4)
else()
    target_compile_options(rackdelay_warnings INTERFACE -Wall -Wextra -Wconversion -Wshadow)
endif()

add_subdirectory(dsp)

if(RACKDELAY_BUILD_PLUGIN)
    include(cmake/Juce.cmake)
    add_subdirectory(plugin)
endif()

if(RACKDELAY_BUILD_TESTS)
    enable_testing()
    add_subdirectory(tests)
endif()
