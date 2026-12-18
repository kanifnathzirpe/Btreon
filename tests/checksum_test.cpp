#include "btreon/checksum.hpp"

#include <cassert>
#include <cstdint>
#include <iostream>
#include <string>

using namespace btreon;

int main() {
    const std::string input = "123456789";

    const auto checksum = crc32(
        reinterpret_cast<const std::uint8_t*>(input.data()),
        input.size()
    );

    // Standard CRC32/ISO-HDLC test vector.
    assert(checksum == 0xCBF43926u);

    std::cout << "All checksum tests passed!\n";

    return 0;
}