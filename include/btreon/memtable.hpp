#pragma once

#include <map>
#include <optional>
#include <string>

namespace btreon {

class MemTable {
    public:
        void put(const std::string& key, const std::string& value);
        std::optional<std::string> get(const std::string& key) const;
        bool remove(const std::string& key);
        std::size_t size() const;
        bool empty() const;

    private:
        std::map<std::string, std::string> data_;
};

} // namespace btreon
