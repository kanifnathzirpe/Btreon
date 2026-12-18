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

        // Write sorted entries into a new SSTable file.
        static void write(const std::string& file_path,
                        const Entries& entries);

        // Load and validate an SSTable file.
        static Entries read(const std::string& file_path);

        // Look up a key in the sorted entries.
        static std::optional<MemTableEntry> get(
            const Entries& entries,
            const std::string& key);
};

}