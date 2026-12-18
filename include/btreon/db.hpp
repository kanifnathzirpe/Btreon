#pragma once

#include "btreon/memtable.hpp"
#include "btreon/sstable.hpp"
#include "btreon/wal.hpp"

#include <cstdint>
#include <optional>
#include <string>
#include <vector>

namespace btreon {

class DB {
public:
    explicit DB(const std::string& directory);
    ~DB() = default;

    DB(const DB&) = delete;
    DB& operator=(const DB&) = delete;

    void put(const std::string& key, const std::string& value);

    std::optional<std::string> get(const std::string& key) const;

    bool remove(const std::string& key);

    // Persist the current MemTable as a new SSTable.
    void flush();

    void compact();

private:
    void loadSSTables();
    void recover();

    std::string directory_;

    MemTable memtable_;
    WAL wal_;

    // Each element represents one immutable SSTable loaded in memory.
    std::vector<SSTable::Entries> sstables_;

    std::uint64_t next_sequence_number_ = 1;
    std::uint64_t max_persisted_sequence_ = 0;
};

}