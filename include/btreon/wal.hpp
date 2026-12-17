#pragma once

#include <cstdint>
#include <string>
#include <vector>

namespace btreon {

enum class OperationType : uint8_t {
    PUT = 1,
    DELETE = 2
};

struct LogRecord {
    uint64_t sequence_number;
    OperationType type;
    std::string key;
    std::string value;
};

class WAL {
    public:
        explicit WAL(const std::string& file_path);
        ~WAL();

        WAL(const WAL&) = delete;

        WAL& operator=(const WAL&) = delete;

        bool open();

        void appendPut(
            uint64_t sequence_number,
            const std::string& key,
            const std::string& value
        );

        void appendDelete(
            uint64_t sequence_number,
            const std::string& key
        );

        void sync();

        std::vector<LogRecord> replay();
        
        void close();

    private:
        std::string file_path_;
        int fd_ = -1;
};

} // namespace btreon
