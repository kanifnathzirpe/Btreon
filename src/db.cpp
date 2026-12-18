#include "btreon/db.hpp"

#include <algorithm>
#include <filesystem>
#include <limits>
#include <stdexcept>
#include <map>
#include <utility>


namespace btreon {

namespace fs = std::filesystem;

namespace {

    std::string prepareDirectory(const std::string& directory) {
        fs::create_directories(directory);
        return directory;
    }

    std::string prepareWalPath(const std::string& directory) {
        return (fs::path(directory) / "wal.log").string();
    }

    std::uint64_t maxSequence(const SSTable::Entries& entries) {
        std::uint64_t result = 0;

        for (const auto& [key, entry] : entries) {
            (void)key;
            result = std::max(result, entry.sequence_number);
        }

        return result;
    }

    } // namespace

    DB::DB(const std::string& directory)
        : directory_(prepareDirectory(directory)),
        wal_(prepareWalPath(directory_)) {

        if (!wal_.open()) {
            throw std::runtime_error(
                "DB: failed to open WAL in " + directory_
            );
        }

        loadSSTables();
        recover();
    }

    void DB::loadSSTables() {
        for (const auto& item : fs::directory_iterator(directory_)) {
            if (!item.is_regular_file() ||
                item.path().extension() != ".sst") {
                continue;
            }

            SSTable::Entries entries = SSTable::read(
                item.path().string()
            );

            max_persisted_sequence_ = std::max(
                max_persisted_sequence_,
                maxSequence(entries)
            );

            sstables_.push_back(std::move(entries));
        }
    }

    void DB::recover() {
        const std::vector<LogRecord> records = wal_.replay();

        std::uint64_t max_sequence = max_persisted_sequence_;

        for (const LogRecord& record : records) {
            max_sequence = std::max(
                max_sequence,
                record.sequence_number
            );

            // SSTables already contain the state represented by these records.
            if (record.sequence_number <= max_persisted_sequence_) {
                continue;
            }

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

                default:
                    throw std::runtime_error(
                        "DB: invalid WAL operation type"
                    );
            }
        }

        if (max_sequence == std::numeric_limits<std::uint64_t>::max()) {
            throw std::runtime_error(
                "DB: sequence number space exhausted"
            );
        }

        next_sequence_number_ = max_sequence + 1;
    }

    void DB::put(
        const std::string& key,
        const std::string& value
    ) {
        if (next_sequence_number_ ==
            std::numeric_limits<std::uint64_t>::max()) {
            throw std::runtime_error("DB: sequence number exhausted");
        }

        const std::uint64_t seq = next_sequence_number_;

        // WAL must be durable before acknowledging the write.
        wal_.appendPut(seq, key, value);
        wal_.sync();

        memtable_.put(seq, key, value);

        ++next_sequence_number_;
    }

    std::optional<std::string> DB::get(
        const std::string& key
    ) const {

        std::optional<MemTableEntry> latest = memtable_.get(key);

        for (const auto& table : sstables_) {
            auto candidate = SSTable::get(table, key);

            if (candidate.has_value() &&
                (!latest.has_value() ||
                candidate->sequence_number > latest->sequence_number)) {
                latest = candidate;
            }
        }

        if (!latest.has_value() || latest->deleted) {
            return std::nullopt;
        }

        return latest->value;
    }

    bool DB::remove(const std::string& key) {
        // Check both MemTable and SSTables.
        if (!get(key).has_value()) {
            return false;
        }

        if (next_sequence_number_ ==
            std::numeric_limits<std::uint64_t>::max()) {
            throw std::runtime_error("DB: sequence number exhausted");
        }

        const std::uint64_t seq = next_sequence_number_;

        wal_.appendDelete(seq, key);
        wal_.sync();

        memtable_.erase(seq, key);

        ++next_sequence_number_;

        return true;
    }

    void DB::flush() {
        if (memtable_.empty()) {
            return;
        }

        const SSTable::Entries entries = memtable_.entries();

        const std::uint64_t highest_sequence = maxSequence(entries);

        const std::string filename =
            "table_" + std::to_string(highest_sequence) + ".sst";

        const fs::path path = fs::path(directory_) / filename;

        // SSTable::write completes file and directory synchronization
        // before returning successfully.
        SSTable::write(path.string(), entries);

        // Only clear memory after the SSTable is durably published.
        sstables_.push_back(entries);

        max_persisted_sequence_ = std::max(
            max_persisted_sequence_,
            highest_sequence
        );

        memtable_.clear();
    }

    void DB::compact() {
        // First flush pending MemTable data.
        flush();

        if (sstables_.size() <= 1) {
            return;
        }

        // key -> latest version
        std::map<std::string, MemTableEntry> merged;

        // Merge every SSTable.
        for (const auto& table : sstables_) {
            for (const auto& [key, entry] : table) {
                auto it = merged.find(key);

                if (it == merged.end() ||
                    entry.sequence_number > it->second.sequence_number) {
                    merged[key] = entry;
                }
            }
        }

        SSTable::Entries compacted_entries(
            merged.begin(),
            merged.end()
        );

        const std::uint64_t highest_sequence =
            maxSequence(compacted_entries);

        const std::string filename =
            "compacted_" + std::to_string(highest_sequence) + ".sst";

        const fs::path compacted_path =
            fs::path(directory_) / filename;

        // Publish the compacted SSTable before deleting old ones.
        SSTable::write(compacted_path.string(), compacted_entries);

        // Remove old SSTable files.
        for (const auto& item : fs::directory_iterator(directory_)) {
            if (item.is_regular_file() &&
                item.path().extension() == ".sst" &&
                item.path() != compacted_path) {
                fs::remove(item.path());
            }
        }

        // Update in-memory state.
        sstables_.clear();
        sstables_.push_back(std::move(compacted_entries));

        max_persisted_sequence_ = highest_sequence;
    }

} // namespace btreon