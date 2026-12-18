#pragma once

#include <cstddef>
#include <cstdint>

namespace btreon {

std::uint32_t crc32(
    const std::uint8_t* data,
    std::size_t length
) noexcept;

}