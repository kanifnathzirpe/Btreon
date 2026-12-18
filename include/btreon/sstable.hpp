#pragma once

#include "btreon/memtable.hpp"

#include <optional>
#include <string>
#include <utility>
#include <vector>

namespace btreon {

class SSTable {
    public:
        using Entry = std::pair<std::string, MemTableEntry>;
        using Entries = std::vector<Entry>;

        static void write(const std::string& file_path,
                        const Entries& entries);

        static Entries read(const std::string& file_path);

        static std::optional<MemTableEntry> get(
            const Entries& entries,
            const std::string& key);
};

}