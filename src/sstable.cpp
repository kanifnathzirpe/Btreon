#include "btreon/sstable.hpp"

#include <algorithm>
#include <array>
#include <cstdint>
#include <filesystem>
#include <fstream>
#include <limits>
#include <stdexcept>

namespace btreon {

namespace {

    constexpr std::array<char, 4> MAGIC = {'B', 'T', 'R', 'N'};
    constexpr std::uint32_t VERSION = 1;

    void writeU32(std::ostream& out, std::uint32_t value) {
        for (int i = 0; i < 4; ++i) {
            out.put(static_cast<char>((value >> (i * 8)) & 0xFF));
        }

        if (!out) {
            throw std::runtime_error("SSTable: failed writing uint32");
        }
    }

    void writeU64(std::ostream& out, std::uint64_t value) {
        for (int i = 0; i < 8; ++i) {
            out.put(static_cast<char>((value >> (i * 8)) & 0xFF));
        }

        if (!out) {
            throw std::runtime_error("SSTable: failed writing uint64");
        }
    }

    std::uint32_t readU32(std::istream& in) {
        std::uint32_t value = 0;

        for (int i = 0; i < 4; ++i) {
            int byte = in.get();

            if (byte == std::char_traits<char>::eof()) {
                throw std::runtime_error("SSTable: truncated uint32");
            }

            value |= static_cast<std::uint32_t>(
                static_cast<unsigned char>(byte)
            ) << (i * 8);
        }

        return value;
    }

    std::uint64_t readU64(std::istream& in) {
        std::uint64_t value = 0;

        for (int i = 0; i < 8; ++i) {
            int byte = in.get();

            if (byte == std::char_traits<char>::eof()) {
                throw std::runtime_error("SSTable: truncated uint64");
            }

            value |= static_cast<std::uint64_t>(
                static_cast<unsigned char>(byte)
            ) << (i * 8);
        }

        return value;
    }

    void writeString(std::ostream& out, const std::string& value) {
        out.write(value.data(),
                static_cast<std::streamsize>(value.size()));

        if (!out) {
            throw std::runtime_error("SSTable: failed writing string");
        }
    }

    std::string readString(std::istream& in, std::uint32_t length) {
        std::string value(length, '\0');

        if (length > 0) {
            in.read(value.data(), static_cast<std::streamsize>(length));
        }

        if (!in) {
            throw std::runtime_error("SSTable: truncated string");
        }

        return value;
    }

    } // namespace

    void SSTable::write(const std::string& file_path,
                        const Entries& entries) {

        namespace fs = std::filesystem;

        if (entries.size() >
            std::numeric_limits<std::uint64_t>::max()) {
            throw std::runtime_error("SSTable: too many entries");
        }

        if (fs::exists(file_path)) {
            throw std::runtime_error(
                "SSTable: refusing to overwrite existing file"
            );
        }

        // Verify strictly increasing key order.
        for (std::size_t i = 1; i < entries.size(); ++i) {
            if (entries[i - 1].first >= entries[i].first) {
                throw std::runtime_error(
                    "SSTable: entries must have strictly sorted keys"
                );
            }
        }

        for (const auto& [key, entry] : entries) {
            if (key.size() > std::numeric_limits<std::uint32_t>::max() ||
                entry.value.size() >
                    std::numeric_limits<std::uint32_t>::max()) {
                throw std::runtime_error(
                    "SSTable: key or value exceeds maximum length"
                );
            }

            if (entry.deleted && !entry.value.empty()) {
                throw std::runtime_error(
                    "SSTable: tombstone must have an empty value"
                );
            }
        }

        const fs::path target(file_path);
        const fs::path temp(file_path + ".tmp");

        if (target.has_parent_path()) {
            fs::create_directories(target.parent_path());
        }

        if (fs::exists(temp)) {
            throw std::runtime_error(
                "SSTable: temporary file already exists"
            );
        }

        try {
            std::ofstream out(temp, std::ios::binary | std::ios::trunc);

            if (!out) {
                throw std::runtime_error(
                    "SSTable: cannot create temporary file"
                );
            }

            // Header.
            out.write(MAGIC.data(),
                    static_cast<std::streamsize>(MAGIC.size()));

            writeU32(out, VERSION);
            writeU64(out, static_cast<std::uint64_t>(entries.size()));

            // Records.
            for (const auto& [key, entry] : entries) {
                writeU64(out, entry.sequence_number);

                writeU32(out, static_cast<std::uint32_t>(key.size()));
                writeU32(out, static_cast<std::uint32_t>(
                    entry.value.size()
                ));

                out.put(entry.deleted ? 1 : 0);

                if (!out) {
                    throw std::runtime_error(
                        "SSTable: failed writing deleted flag"
                    );
                }

                writeString(out, key);
                writeString(out, entry.value);
            }

            out.flush();

            if (!out) {
                throw std::runtime_error(
                    "SSTable: failed flushing file"
                );
            }

            out.close();

            if (!out) {
                throw std::runtime_error(
                    "SSTable: failed closing file"
                );
            }

            // Publish the completed file under its final name.
            fs::rename(temp, target);

        } catch (...) {
            std::error_code ec;
            fs::remove(temp, ec);
            throw;
        }
    }

    SSTable::Entries SSTable::read(const std::string& file_path) {
        namespace fs = std::filesystem;

        const auto file_size = fs::file_size(file_path);

        // Header is at least 16 bytes.
        if (file_size < 16) {
            throw std::runtime_error("SSTable: file too small");
        }

        std::ifstream in(file_path, std::ios::binary);

        if (!in) {
            throw std::runtime_error("SSTable: cannot open file");
        }

        std::array<char, 4> magic{};

        in.read(magic.data(),
                static_cast<std::streamsize>(magic.size()));

        if (!in || magic != MAGIC) {
            throw std::runtime_error("SSTable: invalid magic number");
        }

        const std::uint32_t version = readU32(in);

        if (version != VERSION) {
            throw std::runtime_error("SSTable: unsupported version");
        }

        const std::uint64_t count = readU64(in);

        // Every record needs at least 17 bytes:
        // 8 sequence + 4 key length + 4 value length + 1 flag.
        if (count > (file_size - 16) / 17) {
            throw std::runtime_error("SSTable: invalid entry count");
        }

        Entries entries;
        entries.reserve(static_cast<std::size_t>(count));

        for (std::uint64_t i = 0; i < count; ++i) {
            const std::uint64_t sequence = readU64(in);

            const std::uint32_t key_length = readU32(in);
            const std::uint32_t value_length = readU32(in);

            int flag = in.get();

            if (flag != 0 && flag != 1) {
                throw std::runtime_error(
                    "SSTable: invalid deleted flag"
                );
            }

            const std::uint64_t remaining =
                file_size - static_cast<std::uint64_t>(in.tellg());

            const std::uint64_t required =
                static_cast<std::uint64_t>(key_length) + value_length;

            if (required > remaining) {
                throw std::runtime_error(
                    "SSTable: record exceeds file boundary"
                );
            }

            std::string key = readString(in, key_length);
            std::string value = readString(in, value_length);

            const bool deleted = (flag == 1);

            if (deleted && !value.empty()) {
                throw std::runtime_error(
                    "SSTable: tombstone has a non-empty value"
                );
            }

            if (!entries.empty() && entries.back().first >= key) {
                throw std::runtime_error(
                    "SSTable: keys are not strictly sorted"
                );
            }

            entries.emplace_back(
                std::move(key),
                MemTableEntry{sequence, std::move(value), deleted}
            );
        }

        // Reject unexpected trailing bytes.
        if (in.peek() != std::char_traits<char>::eof()) {
            throw std::runtime_error(
                "SSTable: unexpected trailing bytes"
            );
        }

        if (in.bad()) {
            throw std::runtime_error(
                "SSTable: I/O error while reading file"
            );
        }

        return entries;
    }

    std::optional<MemTableEntry> SSTable::get(
        const Entries& entries,
        const std::string& key) {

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