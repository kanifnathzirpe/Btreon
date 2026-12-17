#pragma once

#include "btreon/memtable.hpp"
#include "btreon/wal.hpp"

#include <cstdint>
#include <optional>
#include <string>

namespace btreon {

class DB {
public:
    explicit DB(const std::string& directory);

    ~DB() = default;

    // Disable copying: DB owns a WAL file descriptor.
    DB(const DB&) = delete;
    DB& operator=(const DB&) = delete;

    void put(const std::string& key, const std::string& value);

    std::optional<std::string> get(const std::string& key) const;

    bool remove(const std::string& key);

private:
    void recover();

    MemTable memtable_;
    WAL wal_;

    std::uint64_t next_sequence_number_ = 1;
};

} // namespace btreon
