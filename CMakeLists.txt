
cmake_minimum_required(VERSION 3.21)

set(CMAKE_CXX_STANDARD 23)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

if ("${CMAKE_SYSTEM_NAME}" STREQUAL "iOS" OR IOS)
    set(CMAKE_OSX_ARCHITECTURES "arm64")
else()
    set(CMAKE_OSX_ARCHITECTURES "arm64;x86_64")
endif()

set(CMAKE_CXX_VISIBILITY_PRESET hidden)

project(Flux VERSION 0.1.0)

file(GLOB_RECURSE SOURCES CONFIGURE_DEPENDS src/*.cpp)

add_library(${PROJECT_NAME} SHARED ${SOURCES})

if (NOT DEFINED ENV{GEODE_SDK})
    message(FATAL_ERROR "Unable to find Geode SDK! Please define GEODE_SDK.")
endif()

add_subdirectory($ENV{GEODE_SDK} ${CMAKE_CURRENT_BINARY_DIR}/geode)

setup_geode_mod(${PROJECT_NAME})

# Shared replay format (.gdr2), pinned to one commit.
CPMAddPackage(
    NAME libGDR
    GITHUB_REPOSITORY maxnut/GDReplayFormat
    GIT_TAG a55d2bf7db6302499d5c26e7e228eefd6a8636dd
    OPTIONS "LIBGDR_BUILD_TESTS OFF"
)
target_link_libraries(${PROJECT_NAME} libGDR)

# JSON and msgpack reader for older .gdr replays.
CPMAddPackage(NAME nlohmann_json GITHUB_REPOSITORY nlohmann/json GIT_TAG v3.11.3)
target_link_libraries(${PROJECT_NAME} nlohmann_json::nlohmann_json)
