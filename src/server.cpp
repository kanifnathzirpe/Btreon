#include <arpa/inet.h>
#include <cerrno>
#include <cstring>
#include <iostream>
#include <stdexcept>
#include <string>

#include <sys/socket.h>
#include <unistd.h>

namespace {

constexpr int PORT = 9000;
constexpr int BACKLOG = 10;

void sendAll(int socket_fd, const std::string& message) {
    std::size_t sent = 0;

    while (sent < message.size()) {
        const ssize_t result = send(
            socket_fd,
            message.data() + sent,
            message.size() - sent,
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

        sent += static_cast<std::size_t>(result);
    }
}

} // namespace

int main() {
    const int server_fd = socket(
        AF_INET,
        SOCK_STREAM,
        0
    );

    if (server_fd < 0) {
        std::cerr << "socket failed: "
                  << std::strerror(errno) << '\n';
        return 1;
    }

    int reuse = 1;

    if (setsockopt(
            server_fd,
            SOL_SOCKET,
            SO_REUSEADDR,
            &reuse,
            sizeof(reuse)) < 0) {
        std::cerr << "setsockopt failed\n";
        close(server_fd);
        return 1;
    }

    sockaddr_in server_address{};

    server_address.sin_family = AF_INET;
    server_address.sin_addr.s_addr = INADDR_ANY;
    server_address.sin_port = htons(PORT);

    if (bind(
            server_fd,
            reinterpret_cast<sockaddr*>(&server_address),
            sizeof(server_address)) < 0) {
        std::cerr << "bind failed: "
                  << std::strerror(errno) << '\n';
        close(server_fd);
        return 1;
    }

    if (listen(server_fd, BACKLOG) < 0) {
        std::cerr << "listen failed\n";
        close(server_fd);
        return 1;
    }

    std::cout << "Btreon TCP server listening on port "
              << PORT << '\n';

    while (true) {
        sockaddr_in client_address{};
        socklen_t client_length = sizeof(client_address);

        const int client_fd = accept(
            server_fd,
            reinterpret_cast<sockaddr*>(&client_address),
            &client_length
        );

        if (client_fd < 0) {
            if (errno == EINTR) {
                continue;
            }

            std::cerr << "accept failed: "
                      << std::strerror(errno) << '\n';
            continue;
        }

        std::cout << "Client connected\n";

        try {
            sendAll(client_fd, "BTREON/1 READY\n");
        } catch (const std::exception& error) {
            std::cerr << error.what() << '\n';
        }

        close(client_fd);
    }

    close(server_fd);
    return 0;
}