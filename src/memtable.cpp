#include "btreon/memtable.hpp"

namespace btreon {

    void MemTable::clear() {
        data_.clear();
    }

    void MemTable::put(std::uint64_t sequence_number,
                    const std::string& key,
                    const std::string& value) {
        auto it = data_.find(key);

        // Never allow an older or duplicate sequence number to overwrite
        // the current version.
        if (it != data_.end() &&
            it->second.sequence_number >= sequence_number) {
            return;
        }

        data_[key] = MemTableEntry{
            sequence_number,
            value,
            false
        };
    }

    void MemTable::erase(std::uint64_t sequence_number,
                        const std::string& key) {
        auto it = data_.find(key);

        if (it != data_.end() &&
            it->second.sequence_number >= sequence_number) {
            return;
        }

        // Keep the tombstone instead of physically removing the key.
        data_[key] = MemTableEntry{
            sequence_number,
            "",
            true
        };
    }

    std::optional<MemTableEntry> MemTable::get(
        const std::string& key) const {

        auto it = data_.find(key);

        if (it == data_.end()) {
            return std::nullopt;
        }

        // Return tombstones too. DB::get() decides whether a value is visible.
        return it->second;
    }

    std::vector<std::pair<std::string, MemTableEntry>>
    MemTable::entries() const {
        return {
            data_.begin(),
            data_.end()
        };
    }

    std::size_t MemTable::size() const {
        return data_.size();
    }

    bool MemTable::empty() const {
        return data_.empty();
    }

} // namespace btreon