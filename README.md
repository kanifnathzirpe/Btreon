# Btreon

**Btreon** is a C++20 key-value storage engine built from scratch to explore database internals, storage systems, and distributed systems concepts.

The project follows an LSM-tree-inspired storage architecture, using an in-memory MemTable, a Write-Ahead Log (WAL), and immutable Sorted String Tables (SSTables).

> **Project status:** Core single-node storage engine implemented. Distributed networking, sharding, and replication are under development.

## Features

### Implemented
- In-memory MemTable using an ordered map.
- Sequence numbers for version management.
- Tombstones for representing deletions.
- Write-Ahead Log (WAL) for durable writes.
- WAL replay for crash recovery.
- CRC32 checksums for corruption detection.
- Sorted String Tables (SSTables) for persistent storage.
- MemTable flushing to SSTables.
- Reads across MemTable and SSTables.
- Basic SSTable compaction with latest-version preservation.

### Planned
- TCP-based client-server communication.
- Multi-node database deployment.
- Consistent-hashing-based sharding.
- Primary-replica replication.
- Integration testing and performance benchmarks.

## Architecture

```text
              Client
                |
                v
           Btreon DB API
                |
        +-------+-------+
        |               |
        v               v
     MemTable          WAL
        |
        v
      Flush
        |
        v
     SSTables
        |
        v
    Compaction
```

### Write Path
1. Assign a monotonically increasing sequence number.
2. Append the operation to the WAL.
3. Synchronize the WAL to disk.
4. Apply the operation to the MemTable.
5. Flush MemTable entries into an SSTable when requested.

### Read Path
1. Search the MemTable.
2. Search available SSTables.
3. Select the entry with the highest sequence number.
4. Return the value unless the latest entry is a tombstone.

### Recovery
On startup, Btreon loads available SSTables and replays WAL records newer than the persisted SSTable state.

## Tech Stack

- **Language:** C++20
- **Build System:** CMake
- **Storage:** Filesystem-based persistence
- **Testing:** CTest
- **Checksums:** CRC32
- **Platform:** Linux

## Getting Started

### Prerequisites
- GCC or Clang with C++20 support
- CMake 3.16+
- Git

### Clone the Repository

```bash
git clone https://github.com/kanifnathzirpe/Btreon.git
cd Btreon
```

### Build

```bash
cmake -S . -B build
cmake --build build
```

### Run Tests

```bash
ctest --test-dir build --output-on-failure
```

## Project Structure

```text
Btreon/
├── include/
│   └── btreon/
│       ├── checksum.hpp
│       ├── db.hpp
│       ├── memtable.hpp
│       ├── sstable.hpp
│       └── wal.hpp
├── src/
│   ├── checksum.cpp
│   ├── db.cpp
│   ├── main.cpp
│   ├── memtable.cpp
│   ├── sstable.cpp
│   └── wal.cpp
├── tests/
│   ├── checksum_test.cpp
│   ├── db_test.cpp
│   ├── memtable_test.cpp
│   └── sstable_test.cpp
├── CMakeLists.txt
└── README.md
```

## Current Limitations

Btreon is an educational systems project and is not production-ready.

- Assumes a single database writer.
- SSTables are loaded into memory during startup.
- WAL rotation is not yet implemented.
- Compaction is currently a basic implementation.
- Distributed consensus and full fault tolerance are not implemented.
- CRC32 detects accidental corruption but does not provide cryptographic integrity.

## Future Development

- TCP networking and request-response protocol.
- Distributed nodes and consistent-hashing-based sharding.
- Basic replication between nodes.
- Improved crash recovery and storage management.
- Performance benchmarking and optimization.

## Motivation

Btreon aims to explore how storage engines work internally, including memory management, disk persistence, crash recovery, checksums, compaction, networking, and distributed data placement.

The project is built incrementally in modern C++, with an emphasis on understanding systems-level engineering rather than relying on an existing database engine.

## License

This project is licensed under the MIT License. See [LICENSE](LICENSE).