#include "btreon/db.hpp"

#include <algorithm>
#include <filesystem>
#include <stdexcept>

namespace btreon {

namespace {

// Ensures the DB directory exists and returns the path of the WAL file in it.
// Runs before wal_ is constructed (see the member initializer list).
std::string prepareWalPath(const std::string& directory) {
    std::filesystem::create_directories(directory);
    return (std::filesystem::path(directory) / "wal.log").string();
}

} // namespace

DB::DB(const std::string& directory)
    : wal_(prepareWalPath(directory)) {
    if (!wal_.open()) {
        throw std::runtime_error("DB: failed to open WAL in " + directory);
    }
    recover();
}

void DB::recover() {
    const std::vector<LogRecord> records = wal_.replay();
    std::uint64_t max_sequence = 0;

    for (const LogRecord& record : records) {
        switch (record.type) {
            case OperationType::PUT:
                memtable_.put(
                    record.sequence_number,
                    record.key,
                    record.value
                );
                break;

            case OperationType::DELETE:
                memtable_.erase(
                    record.sequence_number,
                    record.key
                );
                break;
        }

        max_sequence = std::max(max_sequence, record.sequence_number);
    }

    next_sequence_number_ = max_sequence + 1;
}

void DB::put(const std::string& key, const std::string& value) {
    const std::uint64_t seq = next_sequence_number_;

    wal_.appendPut(seq, key, value);
    wal_.sync();

    memtable_.put(seq, key, value);
    ++next_sequence_number_;
}

std::optional<std::string> DB::get(const std::string& key) const {
    auto entry = memtable_.get(key);

    if (!entry.has_value() || entry->deleted) {
        return std::nullopt;
    }

    return entry->value;
}

bool DB::remove(const std::string& key) {
    auto entry = memtable_.get(key);

    if (!entry.has_value() || entry->deleted) {
        return false;
    }

    const std::uint64_t seq = next_sequence_number_;

    wal_.appendDelete(seq, key);
    wal_.sync();

    memtable_.erase(seq, key);

    ++next_sequence_number_;

    return true;
}

} // namespace btreon