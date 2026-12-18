#include "btreon/checksum.hpp"

namespace btreon {

std::uint32_t crc32(
    const std::uint8_t* data,
    std::size_t length
) noexcept {

    std::uint32_t crc = 0xFFFFFFFFu;

    for (std::size_t i = 0; i < length; ++i) {
        crc ^= data[i];

        for (int bit = 0; bit < 8; ++bit) {
            crc = (crc >> 1) ^
                (0xEDB88320u & (~(crc & 1u) + 1u));
        }
    }

    return ~crc;
}

}