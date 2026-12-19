#include "btreon/transport.hpp"

#include <array>
#include <cassert>
#include <cstdint>
#include <iostream>
#include <thread>
#include <sys/socket.h>
#include <unistd.h>
#include <vector>
#include <algorithm>

void test_fragmented_frame() {
    int sockets[2];
    assert(socketpair(AF_UNIX, SOCK_STREAM, 0, sockets) == 0);

    // Payload length = 5, followed by "HELLO".
    const std::array<std::uint8_t, 9> message = {
        0, 0, 0, 5, 'H', 'E', 'L', 'L', 'O'
    };

    std::thread sender([&]() {
        // Deliberately send the frame in fragments.
        for (std::size_t i = 0; i < message.size(); i += 2) {
            const std::size_t count =
                std::min<std::size_t>(2, message.size() - i);

            const ssize_t result = send(
                sockets[0],
                message.data() + i,
                count,
                0
            );

            assert(result == static_cast<ssize_t>(count));
        }

        shutdown(sockets[0], SHUT_WR);
    });

    std::vector<std::uint8_t> received;

    assert(btreon::recvFrame(sockets[1], received));
    assert(received.size() == message.size());

    for (std::size_t i = 0; i < message.size(); ++i) {
        assert(received[i] == message[i]);
    }

    sender.join();

    close(sockets[0]);
    close(sockets[1]);
}

int main() {
    test_fragmented_frame();

    std::cout << "TransportTests Passed\n";
    return 0;
}