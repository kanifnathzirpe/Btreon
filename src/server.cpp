
#include "btreon/db.hpp"
#include "btreon/protocol.hpp"
#include "btreon/transport.hpp"

#include <arpa/inet.h>
#include <cerrno>
#include <cstdlib>
#include <cstring>
#include <iostream>
#include <stdexcept>
#include <string>

#include <sys/socket.h>
#include <unistd.h>

namespace {

constexpr int DEFAULT_PORT = 9000;
constexpr int BACKLOG = 10;

btreon::Response processRequest(
    btreon::DB& db,
    const btreon::Request& request
) {
    using namespace btreon;

    switch (request.operation) {
        case Operation::PUT:
            db.put(request.key, request.value);
            return {Status::OK, ""};

        case Operation::GET: {
            auto value = db.get(request.key);

            if (!value.has_value()) {
                return {Status::NOT_FOUND, ""};
            }

            return {Status::OK, *value};
        }

        case Operation::DELETE_KEY:
            if (!db.remove(request.key)) {
                return {Status::NOT_FOUND, ""};
            }

            return {Status::OK, ""};

        default:
            return {Status::ERROR, ""};
    }
}

void handleClient(int client_fd, btreon::DB& db) {
    std::cout << "Client connected\n";

    try {
        while (true) {
            std::vector<std::uint8_t> frame;

            // Clean EOF means the client closed the connection.
            if (!btreon::recvFrame(client_fd, frame)) {
                break;
            }

            btreon::Response response;

            try {
                const btreon::Request request =
                    btreon::decodeRequest(frame);

                response = processRequest(db, request);

            } catch (const std::exception& error) {
                std::cerr << "Request error: "
                          << error.what() << '\n';

                response = {btreon::Status::ERROR, ""};
            }

            const auto encoded =
                btreon::encodeResponse(response);

            btreon::sendFrame(client_fd, encoded);
        }

    } catch (const std::exception& error) {
        std::cerr << "Client connection error: "
                  << error.what() << '\n';
    }

    std::cout << "Client disconnected\n";
}

} // namespace

int main(int argc, char* argv[]) {
    int port = DEFAULT_PORT;
    std::string data_directory = "./btreon_data";

    if (argc >= 2) {
        char* end = nullptr;
        const long parsed = std::strtol(argv[1], &end, 10);

        if (*argv[1] == '\0' || *end != '\0' ||
            parsed < 1 || parsed > 65535) {
            std::cerr << "Invalid port\n";
            return 1;
        }

        port = static_cast<int>(parsed);
    }

    if (argc >= 3) {
        data_directory = argv[2];
    }

    try {
        // One DB instance for this server process.
        btreon::DB db(data_directory);

        const int server_fd = socket(
            AF_INET,
            SOCK_STREAM,
            0
        );

        if (server_fd < 0) {
            throw std::runtime_error(
                std::string("socket failed: ") +
                std::strerror(errno)
            );
        }

        int reuse = 1;

        if (setsockopt(
                server_fd,
                SOL_SOCKET,
                SO_REUSEADDR,
                &reuse,
                sizeof(reuse)) < 0) {
            close(server_fd);
            throw std::runtime_error("setsockopt failed");
        }

        sockaddr_in address{};

        address.sin_family = AF_INET;
        address.sin_addr.s_addr = INADDR_ANY;
        address.sin_port = htons(
            static_cast<std::uint16_t>(port)
        );

        if (bind(
                server_fd,
                reinterpret_cast<sockaddr*>(&address),
                sizeof(address)) < 0) {
            close(server_fd);

            throw std::runtime_error(
                std::string("bind failed: ") +
                std::strerror(errno)
            );
        }

        if (listen(server_fd, BACKLOG) < 0) {
            close(server_fd);
            throw std::runtime_error("listen failed");
        }

        std::cout << "Btreon server listening on port "
                  << port << '\n';

        std::cout << "Data directory: "
                  << data_directory << '\n';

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

            handleClient(client_fd, db);
            close(client_fd);
        }

        close(server_fd);

    } catch (const std::exception& error) {
        std::cerr << "Server error: "
                  << error.what() << '\n';
        return 1;
    }

    return 0;
}
