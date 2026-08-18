cmake_minimum_required(VERSION 4.4)
project(seaboy)

set(CMAKE_CXX_STANDARD 20)

set(CMAKE_EXPORT_COMPILE_COMMANDS ON)
set(CMAKE_RUNTIME_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR})

include(FetchContent)
FetchContent_Declare(SFML
        GIT_REPOSITORY https://github.com/SFML/SFML.git
        GIT_TAG 3.1.0
        GIT_SHALLOW ON
        EXCLUDE_FROM_ALL
        SYSTEM)
FetchContent_MakeAvailable(SFML)

add_executable(seaboy main.cpp
        emulator.cpp
        emulator.h
        emulator.cpp
        bus.cpp
        ppu.h
        ppu.cpp)
target_compile_features(seaboy PRIVATE cxx_std_20)
target_link_libraries(seaboy PRIVATE SFML::Graphics)

set_property(DIRECTORY ${CMAKE_CURRENT_SOURCE_DIR} PROPERTY VS_STARTUP_PROJECT seaboy)
