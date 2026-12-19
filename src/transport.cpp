#include "btreon/transport.hpp"

#include <array>
#include <cerrno>
#include <cstring>
#include <stdexcept>
#include <string>
#include <sys/socket.h>

namespace btreon {

namespace {
constexpr std::uint32_t MAX_FRAME_SIZE = 2 * 1024 * 1024 + 9;
}

bool recvAll(int socket_fd, void* buffer, std::uint32_t size) {
    auto* bytes = static_cast<std::uint8_t*>(buffer);
    std::uint32_t received = 0;

    while (received < size) {
        const ssize_t result = recv(
            socket_fd,
            bytes + received,
            size - received,
            0
        );

        if (result < 0) {
            if (errno == EINTR) {
                continue;
            }

            throw std::runtime_error(
                std::string("recv failed: ") + std::strerror(errno)
            );
        }

        if (result == 0) {
            if (received == 0) {
                return false;
            }

            throw std::runtime_error("Connection closed during frame");
        }

        received += static_cast<std::uint32_t>(result);
    }

    return true;
}

void sendAll(
    int socket_fd,
    const void* buffer,
    std::uint32_t size
) {
    const auto* bytes = static_cast<const std::uint8_t*>(buffer);
    std::uint32_t sent = 0;

    while (sent < size) {
        const ssize_t result = send(
            socket_fd,
            bytes + sent,
            size - sent,
            MSG_NOSIGNAL
        );

        if (result < 0) {
            if (errno == EINTR) {
                continue;
            }

            throw std::runtime_error(
                std::string("send failed: ") + std::strerror(errno)
            );
        }

        if (result == 0) {
            throw std::runtime_error("send returned zero");
        }

        sent += static_cast<std::uint32_t>(result);
    }
}

void sendFrame(
    int socket_fd,
    const std::vector<std::uint8_t>& frame
) {
    if (frame.size() < 4 ||
        frame.size() > MAX_FRAME_SIZE + 4ULL) {
        throw std::runtime_error("Invalid outgoing frame size");
    }

    sendAll(
        socket_fd,
        frame.data(),
        static_cast<std::uint32_t>(frame.size())
    );
}

bool recvFrame(
    int socket_fd,
    std::vector<std::uint8_t>& frame
) {
    std::array<std::uint8_t, 4> header{};

    if (!recvAll(socket_fd, header.data(), 4)) {
        return false;
    }

    const std::uint32_t payload_size =
        (static_cast<std::uint32_t>(header[0]) << 24) |
        (static_cast<std::uint32_t>(header[1]) << 16) |
        (static_cast<std::uint32_t>(header[2]) << 8) |
        static_cast<std::uint32_t>(header[3]);

    if (payload_size == 0 || payload_size > MAX_FRAME_SIZE) {
        throw std::runtime_error("Invalid incoming frame size");
    }

    frame.resize(4ULL + payload_size);

    for (std::size_t i = 0; i < 4; ++i) {
        frame[i] = header[i];
    }

    if (!recvAll(
            socket_fd,
            frame.data() + 4,
            payload_size)) {
        throw std::runtime_error("Connection closed before frame completed");
    }

    return true;
}

} // namespace btreon