cmake_minimum_required(VERSION 3.16)

project(Btreon LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

add_library(btreon_core
    src/memtable.cpp
    src/wal.cpp
    src/db.cpp
    src/sstable.cpp
    src/checksum.cpp
    src/protocol.cpp
    src/transport.cpp
    src/hash_ring.cpp
)

target_include_directories(btreon_core
    PUBLIC ${PROJECT_SOURCE_DIR}/include
)

target_compile_options(btreon_core PRIVATE
    -Wall
    -Wextra
    -Wpedantic
)

enable_testing()

add_executable(memtable_test
    tests/memtable_test.cpp
)

target_link_libraries(memtable_test PRIVATE btreon_core)

add_executable(db_test
    tests/db_test.cpp
)

target_link_libraries(db_test PRIVATE btreon_core)

add_executable(sstable_test
    tests/sstable_test.cpp
)

target_link_libraries(sstable_test PRIVATE btreon_core)

add_test(NAME MemTableTests COMMAND memtable_test)
add_test(NAME DBTests COMMAND db_test)
add_test(NAME SSTableTests COMMAND sstable_test)

# Checksum tests
add_executable(checksum_test
    tests/checksum_test.cpp
)

target_link_libraries(checksum_test PRIVATE btreon_core)

add_test(NAME ChecksumTests COMMAND checksum_test)


add_executable(btreon_server
    src/server.cpp
)

target_link_libraries(btreon_server PRIVATE btreon_core)

target_compile_options(btreon_server PRIVATE
    -Wall
    -Wextra
    -Wpedantic
)

add_executable(protocol_test
    tests/protocol_test.cpp
)

target_link_libraries(protocol_test PRIVATE btreon_core)

add_test(NAME ProtocolTests COMMAND protocol_test)


add_executable(transport_test tests/transport_test.cpp)
target_link_libraries(transport_test PRIVATE btreon_core)
add_test(NAME TransportTests COMMAND transport_test)


add_executable(btreon_client
    src/client.cpp
)

target_link_libraries(btreon_client PRIVATE btreon_core)

target_compile_options(btreon_client PRIVATE
    -Wall
    -Wextra
    -Wpedantic
)


add_executable(hash_ring_test tests/hash_ring_test.cpp)

target_link_libraries(hash_ring_test PRIVATE btreon_core)

add_test(NAME HashRingTests COMMAND hash_ring_test)


add_executable(btreon_cluster_client src/cluster_client.cpp)

target_link_libraries(
    btreon_cluster_client
    PRIVATE btreon_core
)

target_compile_options(
    btreon_cluster_client
    PRIVATE -Wall -Wextra -Wpedantic
)