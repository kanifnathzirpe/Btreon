#include "btreon/wal.hpp"

#include <fcntl.h>
#include <sys/stat.h>
#include <unistd.h>

#include <cerrno>
#include <cstring>
#include <stdexcept>

namespace btreon {

namespace {

// On-disk record layout (all integers little-endian):
//
//   [crc32   : u32]   CRC of the payload bytes
//   [length  : u32]   payload length in bytes
//   [payload]
//       [sequence_number : u64]
//       [type            : u8 ]
//       [key_len         : u32]
//       [value_len       : u32]
//       [key bytes]
//       [value bytes]

constexpr std::size_t kHeaderSize = 8;               // crc + length
constexpr std::size_t kPayloadFixedSize = 8 + 1 + 4 + 4;

std::runtime_error sysError(const std::string& what) {
    return std::runtime_error(what + ": " + std::strerror(errno));
}

uint32_t crc32(const uint8_t* data, std::size_t len) {
    uint32_t crc = 0xFFFFFFFFu;
    for (std::size_t i = 0; i < len; ++i) {
        crc ^= data[i];
        for (int b = 0; b < 8; ++b) {
            crc = (crc >> 1) ^ (0xEDB88320u & (~(crc & 1u) + 1u));
        }
    }
    return ~crc;
}

void putU8(std::string& out, uint8_t v) {
    out.push_back(static_cast<char>(v));
}

void putU32(std::string& out, uint32_t v) {
    for (int i = 0; i < 4; ++i) {
        out.push_back(static_cast<char>((v >> (8 * i)) & 0xFF));
    }
}

void putU64(std::string& out, uint64_t v) {
    for (int i = 0; i < 8; ++i) {
        out.push_back(static_cast<char>((v >> (8 * i)) & 0xFF));
    }
}

uint32_t getU32(const uint8_t* p) {
    uint32_t v = 0;
    for (int i = 0; i < 4; ++i) {
        v |= static_cast<uint32_t>(p[i]) << (8 * i);
    }
    return v;
}

uint64_t getU64(const uint8_t* p) {
    uint64_t v = 0;
    for (int i = 0; i < 8; ++i) {
        v |= static_cast<uint64_t>(p[i]) << (8 * i);
    }
    return v;
}

void writeAll(int fd, const char* data, std::size_t len) {
    std::size_t written = 0;
    while (written < len) {
        ssize_t n = ::write(fd, data + written, len - written);
        if (n < 0) {
            if (errno == EINTR) continue;
            throw sysError("WAL write failed");
        }
        if (n == 0) {
            throw std::runtime_error("WAL write returned zero");
        }
        written += static_cast<std::size_t>(n);
    }
}

std::string encodeRecord(
    uint64_t sequence_number,
    OperationType type,
    const std::string& key,
    const std::string& value
) {
    std::string payload;
    payload.reserve(kPayloadFixedSize + key.size() + value.size());
    putU64(payload, sequence_number);
    putU8(payload, static_cast<uint8_t>(type));
    putU32(payload, static_cast<uint32_t>(key.size()));
    putU32(payload, static_cast<uint32_t>(value.size()));
    payload.append(key);
    payload.append(value);

    const uint32_t crc = crc32(
        reinterpret_cast<const uint8_t*>(payload.data()), payload.size());

    std::string record;
    record.reserve(kHeaderSize + payload.size());
    putU32(record, crc);
    putU32(record, static_cast<uint32_t>(payload.size()));
    record.append(payload);
    return record;
}

} // namespace

WAL::WAL(const std::string& file_path) : file_path_(file_path) {}

WAL::~WAL() {
    close();
}

bool WAL::open() {
    if (fd_ >= 0) {
        return true;
    }
    fd_ = ::open(file_path_.c_str(), O_RDWR | O_CREAT | O_APPEND, 0644);
    return fd_ >= 0;
}

void WAL::appendPut(
    uint64_t sequence_number,
    const std::string& key,
    const std::string& value
) {
    if (fd_ < 0) {
        throw std::runtime_error("WAL is not open");
    }
    const std::string record =
        encodeRecord(sequence_number, OperationType::PUT, key, value);
    writeAll(fd_, record.data(), record.size());
}

void WAL::appendDelete(uint64_t sequence_number, const std::string& key) {
    if (fd_ < 0) {
        throw std::runtime_error("WAL is not open");
    }
    const std::string record =
        encodeRecord(sequence_number, OperationType::DELETE, key, "");
    writeAll(fd_, record.data(), record.size());
}

void WAL::sync() {
    if (fd_ < 0) {
        throw std::runtime_error("WAL is not open");
    }
    if (::fsync(fd_) != 0) {
        throw sysError("WAL fsync failed");
    }
}

std::vector<LogRecord> WAL::replay() {
    if (fd_ < 0) {
        throw std::runtime_error("WAL is not open");
    }

    struct stat st {};
    if (::fstat(fd_, &st) != 0) {
        throw sysError("WAL fstat failed");
    }
    const std::size_t file_size = static_cast<std::size_t>(st.st_size);

    // Read the whole file. pread() is used so the file offset is untouched.
    std::vector<uint8_t> buf(file_size);
    std::size_t total = 0;
    while (total < file_size) {
        ssize_t n = ::pread(fd_, buf.data() + total, file_size - total,
                            static_cast<off_t>(total));
        if (n < 0) {
            if (errno == EINTR) continue;
            throw sysError("WAL read failed");
        }
        if (n == 0) break;
        total += static_cast<std::size_t>(n);
    }

    std::vector<LogRecord> records;
    std::size_t pos = 0;
    std::size_t last_good = 0;

    while (pos + kHeaderSize <= total) {
        const uint32_t expected_crc = getU32(&buf[pos]);
        const uint32_t payload_len = getU32(&buf[pos + 4]);

        // Truncated or implausible record: stop here.
        if (payload_len < kPayloadFixedSize ||
            payload_len > total - pos - kHeaderSize) {
            break;
        }

        const uint8_t* payload = &buf[pos + kHeaderSize];
        if (crc32(payload, payload_len) != expected_crc) {
            break;  // corrupted / torn write
        }

        const uint64_t seq = getU64(payload);
        const uint8_t raw_type = payload[8];
        const uint64_t key_len = getU32(payload + 9);
        const uint64_t value_len = getU32(payload + 13);

        if ((raw_type != static_cast<uint8_t>(OperationType::PUT) &&
             raw_type != static_cast<uint8_t>(OperationType::DELETE)) ||
            kPayloadFixedSize + key_len + value_len != payload_len) {
            break;
        }

        LogRecord rec;
        rec.sequence_number = seq;
        rec.type = static_cast<OperationType>(raw_type);
        rec.key.assign(
            reinterpret_cast<const char*>(payload + kPayloadFixedSize),
            key_len);
        rec.value.assign(
            reinterpret_cast<const char*>(payload + kPayloadFixedSize + key_len),
            value_len);
        records.push_back(std::move(rec));

        pos += kHeaderSize + payload_len;
        last_good = pos;
    }

    // Drop any torn/corrupt tail so later appends stay readable.
    if (last_good < total) {
        if (::ftruncate(fd_, static_cast<off_t>(last_good)) != 0) {
            throw sysError("WAL truncate failed");
        }
    }

    return records;
}

void WAL::close() {
    if (fd_ >= 0) {
        ::close(fd_);
        fd_ = -1;
    }
}

} // namespace btreon