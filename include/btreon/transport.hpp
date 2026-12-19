#pragma once

#include <cstdint>
#include <vector>

namespace btreon {

// Returns false only when the peer closes before sending any bytes.
// Throws if the connection closes halfway through the requested data.
bool recvAll(int socket_fd, void* buffer, std::uint32_t size);

void sendAll(
    int socket_fd,
    const void* buffer,
    std::uint32_t size
);

// Sends or receives a complete length-prefixed frame.
void sendFrame(
    int socket_fd,
    const std::vector<std::uint8_t>& frame
);

bool recvFrame(
    int socket_fd,
    std::vector<std::uint8_t>& frame
);

} // namespace btreon