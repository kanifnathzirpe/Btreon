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
    // Rebuild the memtable by re-applying every valid WAL record in order.
    const std::vector<LogRecord> records = wal_.replay();

    std::uint64_t max_sequence = 0;
    for (const LogRecord& record : records) {
        switch (record.type) {
            case OperationType::PUT:
                memtable_.put(record.key, record.value);
                break;
            case OperationType::DELETE:
                memtable_.remove(record.key);
                break;
        }
        max_sequence = std::max(max_sequence, record.sequence_number);
    }

    // Continue numbering after the highest sequence number seen on disk.
    next_sequence_number_ = max_sequence + 1;
}

void DB::put(const std::string& key, const std::string& value) {
    // Write-ahead: the record must be durable before the memtable changes.
    const std::uint64_t seq = next_sequence_number_;
    wal_.appendPut(seq, key, value);
    wal_.sync();

    memtable_.put(key, value);
    ++next_sequence_number_;
}

std::optional<std::string> DB::get(const std::string& key) const {
    return memtable_.get(key);
}

bool DB::remove(const std::string& key) {
    // Nothing to log or delete if the key doesn't exist.
    if (!memtable_.get(key).has_value()) {
        return false;
    }

    const std::uint64_t seq = next_sequence_number_;
    wal_.appendDelete(seq, key);
    wal_.sync();

    memtable_.remove(key);
    ++next_sequence_number_;
    return true;
}

} // namespace btreon