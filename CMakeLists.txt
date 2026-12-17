cmake_minimum_required(VERSION 3.20)

project(Btreon
    VERSION 0.1.0
    DESCRIPTION "A high-performance persistent key-value store"
    LANGUAGES CXX
)

# Require C++20
set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

# Main executable
add_executable(btreon
    src/main.cpp
    src/memtable.cpp
    src/wal.cpp
    src/db.cpp
)

# Header directory
target_include_directories(btreon
    PRIVATE
        ${PROJECT_SOURCE_DIR}/include
)

# Compiler warnings
target_compile_options(btreon
    PRIVATE
        -Wall
        -Wextra
        -Wpedantic
)
