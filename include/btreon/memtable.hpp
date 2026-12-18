#pragma once

#include <map>
#include <optional>
#include <string>
#include <vector>
#include <cstdint>
#include <utility>


namespace btreon {

struct MemTableEntry {
    std::uint64_t sequence_number;
    std::string value;
    bool deleted;
};

class MemTable {
    public:
        void put(std::uint64_t sequence_number, 
                 const std::string& key, 
                 const std::string& value);
        
        void erase(std::uint64_t sequence_number, const std::string& key);

        std::optional<MemTableEntry> get(const std::string& key) const;
        
        std::vector<std::pair<std::string, MemTableEntry>> entries() const;

        std::size_t size() const;
        bool empty() const;
        
        void clear();
        
    private:
        std::map<std::string, MemTableEntry> data_;
};

} // namespace btreon
