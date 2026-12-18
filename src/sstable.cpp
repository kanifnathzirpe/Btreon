#include "btreon/sstable.hpp"
#include "btreon/checksum.hpp"

#include <algorithm>
#include <cstdint>
#include <filesystem>
#include <fstream>
#include <limits>
#include <stdexcept>
#include <vector>

#include <cerrno>
#include <cstring>
#include <fcntl.h>
#include <sys/stat.h>
#include <unistd.h>

namespace btreon {

namespace {

constexpr std::uint8_t MAGIC[] = {'B', 'T', 'R', 'N'};
constexpr std::uint32_t VERSION = 2;
constexpr std::size_t HEADER_SIZE = 16;
constexpr std::size_t CHECKSUM_SIZE = 4;
constexpr std::size_t RECORD_FIXED_SIZE = 17;

std::runtime_error sysError(const std::string& message) {
    return std::runtime_error(
        message + ": " + std::strerror(errno)
    );
}

// ---------------- Serialization helpers ----------------

void appendU32(std::vector<std::uint8_t>& out, std::uint32_t value) {
    for (int i = 0; i < 4; ++i) {
        out.push_back(static_cast<std::uint8_t>(
            (value >> (i * 8)) & 0xFF
        ));
    }
}

void appendU64(std::vector<std::uint8_t>& out, std::uint64_t value) {
    for (int i = 0; i < 8; ++i) {
        out.push_back(static_cast<std::uint8_t>(
            (value >> (i * 8)) & 0xFF
        ));
    }
}

std::uint32_t readU32(
    const std::vector<std::uint8_t>& data,
    std::size_t& pos,
    std::size_t limit
) {
    if (pos > limit || limit - pos < 4) {
        throw std::runtime_error("SSTable: truncated uint32");
    }

    std::uint32_t value = 0;

    for (int i = 0; i < 4; ++i) {
        value |= static_cast<std::uint32_t>(data[pos++]) << (i * 8);
    }

    return value;
}

std::uint64_t readU64(
    const std::vector<std::uint8_t>& data,
    std::size_t& pos,
    std::size_t limit
) {
    if (pos > limit || limit - pos < 8) {
        throw std::runtime_error("SSTable: truncated uint64");
    }

    std::uint64_t value = 0;

    for (int i = 0; i < 8; ++i) {
        value |= static_cast<std::uint64_t>(data[pos++]) << (i * 8);
    }

    return value;
}

void appendString(
    std::vector<std::uint8_t>& out,
    const std::string& value
) {
    out.insert(
        out.end(),
        value.begin(),
        value.end()
    );
}

std::string readString(
    const std::vector<std::uint8_t>& data,
    std::size_t& pos,
    std::size_t limit,
    std::uint32_t length
) {
    if (pos > limit || length > limit - pos) {
        throw std::runtime_error("SSTable: truncated string");
    }

    std::string value(
        reinterpret_cast<const char*>(data.data() + pos),
        length
    );

    pos += length;
    return value;
}

// ---------------- POSIX write helpers ----------------

void writeAll(
    int fd,
    const std::uint8_t* data,
    std::size_t length
) {
    std::size_t written = 0;

    while (written < length) {
        const ssize_t n = ::write(
            fd,
            data + written,
            length - written
        );

        if (n < 0) {
            if (errno == EINTR) {
                continue;
            }

            throw sysError("SSTable: write failed");
        }

        if (n == 0) {
            throw std::runtime_error(
                "SSTable: write returned zero"
            );
        }

        written += static_cast<std::size_t>(n);
    }
}

void syncDirectory(const std::filesystem::path& directory) {
    const int fd = ::open(
        directory.c_str(),
        O_RDONLY | O_DIRECTORY | O_CLOEXEC
    );

    if (fd < 0) {
        throw sysError("SSTable: cannot open directory");
    }

    if (::fsync(fd) != 0) {
        const int saved_errno = errno;
        ::close(fd);
        errno = saved_errno;
        throw sysError("SSTable: directory fsync failed");
    }

    if (::close(fd) != 0) {
        throw sysError("SSTable: directory close failed");
    }
}

std::vector<std::uint8_t> readFile(
    const std::string& file_path
) {
    namespace fs = std::filesystem;

    const std::uintmax_t file_size = fs::file_size(file_path);

    if (file_size > std::numeric_limits<std::size_t>::max() ||
        file_size > static_cast<std::uintmax_t>(
            std::numeric_limits<std::streamsize>::max()
        )) {
        throw std::runtime_error("SSTable: file too large");
    }

    std::ifstream in(file_path, std::ios::binary);

    if (!in) {
        throw std::runtime_error("SSTable: cannot open file");
    }

    std::vector<std::uint8_t> data(
        static_cast<std::size_t>(file_size)
    );

    if (!data.empty()) {
        in.read(
            reinterpret_cast<char*>(data.data()),
            static_cast<std::streamsize>(data.size())
        );
    }

    if (!in || in.peek() != std::char_traits<char>::eof()) {
        throw std::runtime_error("SSTable: file read failed or changed");
    }

    return data;
}

} // namespace

// ---------------- SSTable writer ----------------

void SSTable::write(
    const std::string& file_path,
    const Entries& entries
) {
    namespace fs = std::filesystem;

    if (fs::exists(file_path)) {
        throw std::runtime_error(
            "SSTable: refusing to overwrite existing file"
        );
    }

    // Validate entries before serializing.
    for (std::size_t i = 1; i < entries.size(); ++i) {
        if (entries[i - 1].first >= entries[i].first) {
            throw std::runtime_error(
                "SSTable: keys must be strictly sorted"
            );
        }
    }

    std::vector<std::uint8_t> data;

    // Header.
    data.insert(data.end(), std::begin(MAGIC), std::end(MAGIC));

    appendU32(data, VERSION);
    appendU64(data, static_cast<std::uint64_t>(entries.size()));

    // Records.
    for (const auto& [key, entry] : entries) {
        if (key.size() > std::numeric_limits<std::uint32_t>::max() ||
            entry.value.size() >
                std::numeric_limits<std::uint32_t>::max()) {
            throw std::runtime_error(
                "SSTable: key or value too large"
            );
        }

        if (entry.deleted && !entry.value.empty()) {
            throw std::runtime_error(
                "SSTable: tombstone must have empty value"
            );
        }

        appendU64(data, entry.sequence_number);
        appendU32(data, static_cast<std::uint32_t>(key.size()));
        appendU32(data, static_cast<std::uint32_t>(entry.value.size()));

        data.push_back(entry.deleted ? 1 : 0);

        appendString(data, key);
        appendString(data, entry.value);
    }

    // CRC32 covers header and all records.
    const std::uint32_t checksum = crc32(
        data.data(),
        data.size()
    );

    appendU32(data, checksum);

    const fs::path target(file_path);
    const fs::path temp(file_path + ".tmp");

    fs::path directory = target.parent_path();

    if (directory.empty()) {
        directory = ".";
    }

    fs::create_directories(directory);

    // O_EXCL prevents accidentally reusing an old temporary file.
    int fd = ::open(
        temp.c_str(),
        O_WRONLY | O_CREAT | O_EXCL | O_CLOEXEC,
        0644
    );

    if (fd < 0) {
        throw sysError("SSTable: cannot create temporary file");
    }

    try {
        writeAll(fd, data.data(), data.size());

        // Persist the complete file before publishing its final name.
        if (::fsync(fd) != 0) {
            throw sysError("SSTable: file fsync failed");
        }

        if (::close(fd) != 0) {
            fd = -1;
            throw sysError("SSTable: file close failed");
        }

        fd = -1;

        // Atomic publication on the same filesystem.
        // SSTable filenames must be unique.
        if (fs::exists(target)) {
            throw std::runtime_error(
                "SSTable: target file already exists"
            );
        }

        if (::rename(temp.c_str(), target.c_str()) != 0) {
            throw sysError("SSTable: rename failed");
        }

        // Persist the directory entry created by rename.
        syncDirectory(directory);

    } catch (...) {
        if (fd >= 0) {
            ::close(fd);
        }

        std::error_code ec;
        fs::remove(temp, ec);

        throw;
    }
}

// ---------------- SSTable reader ----------------

SSTable::Entries SSTable::read(const std::string& file_path) {
    const std::vector<std::uint8_t> data = readFile(file_path);

    if (data.size() < HEADER_SIZE + CHECKSUM_SIZE) {
        throw std::runtime_error("SSTable: file too small");
    }

    const std::size_t payload_limit =
        data.size() - CHECKSUM_SIZE;

    // Verify checksum before parsing any records.
    std::size_t checksum_pos = payload_limit;

    const std::uint32_t stored_checksum = readU32(
        data,
        checksum_pos,
        data.size()
    );

    const std::uint32_t actual_checksum = crc32(
        data.data(),
        payload_limit
    );

    if (stored_checksum != actual_checksum) {
        throw std::runtime_error(
            "SSTable: checksum mismatch; file may be corrupted"
        );
    }

    // Validate magic.
    for (std::size_t i = 0; i < 4; ++i) {
        if (data[i] != MAGIC[i]) {
            throw std::runtime_error(
                "SSTable: invalid magic number"
            );
        }
    }

    std::size_t pos = 4;

    const std::uint32_t version = readU32(
        data, pos, payload_limit
    );

    if (version != VERSION) {
        throw std::runtime_error(
            "SSTable: unsupported version"
        );
    }

    const std::uint64_t count = readU64(
        data, pos, payload_limit
    );

    const std::size_t remaining = payload_limit - pos;

    if (count > remaining / RECORD_FIXED_SIZE) {
        throw std::runtime_error(
            "SSTable: invalid entry count"
        );
    }

    if (count > std::numeric_limits<std::size_t>::max()) {
        throw std::runtime_error(
            "SSTable: entry count too large"
        );
    }

    Entries entries;
    entries.reserve(static_cast<std::size_t>(count));

    for (std::uint64_t i = 0; i < count; ++i) {
        const std::uint64_t sequence = readU64(
            data, pos, payload_limit
        );

        const std::uint32_t key_length = readU32(
            data, pos, payload_limit
        );

        const std::uint32_t value_length = readU32(
            data, pos, payload_limit
        );

        if (pos >= payload_limit) {
            throw std::runtime_error(
                "SSTable: missing deleted flag"
            );
        }

        const std::uint8_t flag = data[pos++];

        if (flag > 1) {
            throw std::runtime_error(
                "SSTable: invalid deleted flag"
            );
        }

        const std::uint64_t required =
            static_cast<std::uint64_t>(key_length) + value_length;

        if (required > payload_limit - pos) {
            throw std::runtime_error(
                "SSTable: record exceeds file boundary"
            );
        }

        std::string key = readString(
            data, pos, payload_limit, key_length
        );

        std::string value = readString(
            data, pos, payload_limit, value_length
        );

        const bool deleted = (flag == 1);

        if (deleted && !value.empty()) {
            throw std::runtime_error(
                "SSTable: tombstone has non-empty value"
            );
        }

        if (!entries.empty() && entries.back().first >= key) {
            throw std::runtime_error(
                "SSTable: keys are not strictly sorted"
            );
        }

        entries.emplace_back(
            std::move(key),
            MemTableEntry{
                sequence,
                std::move(value),
                deleted
            }
        );
    }

    if (pos != payload_limit) {
        throw std::runtime_error(
            "SSTable: unexpected trailing data"
        );
    }

    return entries;
}

// ---------------- SSTable lookup ----------------

std::optional<MemTableEntry> SSTable::get(
    const Entries& entries,
    const std::string& key
) {
    auto it = std::lower_bound(
        entries.begin(),
        entries.end(),
        key,
        [](const Entry& entry, const std::string& search_key) {
            return entry.first < search_key;
        }
    );

    if (it == entries.end() || it->first != key) {
        return std::nullopt;
    }

    return it->second;
}

} // namespace btreon