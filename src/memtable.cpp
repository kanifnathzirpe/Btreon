#include "btreon/memtable.hpp"

namespace btreon {
    void MemTable::put(const std::string& key, const std::string&value) {
        data_[key] = value;
    }
    std::optional<std::string> MemTable::get(const std::string& key) const {
        auto it = data_.find(key);
        if(it == data_.end()) {
            return std::nullopt;
        }
        return it->second;
    }
    bool MemTable::remove(const std::string& key) {
        return data_.erase(key) > 0; //returns no. of elements removed > 0
    }
    std::size_t MemTable::size() const {
        return data_.size();
    }
    bool MemTable::empty() const {
        return data_.empty();
    }
} 