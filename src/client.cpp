
#include "btreon/protocol.hpp"
#include "btreon/transport.hpp"

#include <arpa/inet.h>
#include <cerrno>
#include <cstring>
#include <iostream>
#include <sstream>
#include <stdexcept>
#include <string>

#include <sys/socket.h>
#include <unistd.h>

namespace {

int connectToServer(const std::string& ip, int port) {
    const int socket_fd = socket(AF_INET, SOCK_STREAM, 0);

    if (socket_fd < 0) {
        throw std::runtime_error(
            std::string("socket failed: ") + std::strerror(errno)
        );
    }

    sockaddr_in address{};
    address.sin_family = AF_INET;
    address.sin_port = htons(static_cast<std::uint16_t>(port));

    if (inet_pton(AF_INET, ip.c_str(), &address.sin_addr) != 1) {
        close(socket_fd);
        throw std::runtime_error("Invalid IPv4 address");
    }

    if (connect(
            socket_fd,
            reinterpret_cast<sockaddr*>(&address),
            sizeof(address)) < 0) {
        const std::string error =
            std::string("connect failed: ") + std::strerror(errno);
        close(socket_fd);
        throw std::runtime_error(error);
    }

    return socket_fd;
}

bool processCommand(int socket_fd, const std::string& line) {
    std::istringstream input(line);

    std::string command;
    std::string key;

    input >> command;

    if (command.empty()) {
        return true;
    }

    btreon::Request request{};

    if (command == "PUT") {
        input >> key;

        if (key.empty()) {
            std::cout << "Usage: PUT <key> <value>\n";
            return true;
        }

        std::string value;
        std::getline(input, value);

        // Remove leading spaces before the value.
        const auto first = value.find_first_not_of(" \t");

        if (first == std::string::npos) {
            std::cout << "Usage: PUT <key> <value>\n";
            return true;
        }

        value.erase(0, first);

        request = {
            btreon::Operation::PUT,
            key,
            value
        };
    }
    else if (command == "GET") {
        input >> key;

        if (key.empty()) {
            std::cout << "Usage: GET <key>\n";
            return true;
        }

        std::string extra;
        if (input >> extra) {
            std::cout << "Usage: GET <key>\n";
            return true;
        }

        request = {
            btreon::Operation::GET,
            key,
            ""
        };
    }
    else if (command == "DELETE") {
        input >> key;

        if (key.empty()) {
            std::cout << "Usage: DELETE <key>\n";
            return true;
        }

        std::string extra;
        if (input >> extra) {
            std::cout << "Usage: DELETE <key>\n";
            return true;
        }

        request = {
            btreon::Operation::DELETE_KEY,
            key,
            ""
        };
    }
    else if (command == "EXIT") {
        return false;
    }
    else {
        std::cout << "Unknown command. Use PUT, GET, DELETE or EXIT.\n";
        return true;
    }

    const auto encoded_request = btreon::encodeRequest(request);

    btreon::sendFrame(socket_fd, encoded_request);

    std::vector<std::uint8_t> response_frame;

    if (!btreon::recvFrame(socket_fd, response_frame)) {
        throw std::runtime_error("Server closed the connection");
    }

    const btreon::Response response =
        btreon::decodeResponse(response_frame);

    switch (response.status) {
        case btreon::Status::OK:
            if (request.operation == btreon::Operation::GET) {
                std::cout << "VALUE: " << response.value << '\n';
            } else {
                std::cout << "OK\n";
            }
            break;

        case btreon::Status::NOT_FOUND:
            std::cout << "NOT_FOUND\n";
            break;

        case btreon::Status::ERROR:
            std::cout << "SERVER_ERROR\n";
            break;
    }

    return true;
}

} // namespace

int main(int argc, char* argv[]) {
    std::string ip = "127.0.0.1";
    int port = 9000;

    if (argc >= 2) {
        ip = argv[1];
    }

    if (argc >= 3) {
        try {
            std::size_t parsed = 0;
            port = std::stoi(argv[2], &parsed);

            if (parsed != std::string(argv[2]).size() ||
                port < 1 || port > 65535) {
                throw std::runtime_error("Invalid port");
            }
        } catch (...) {
            std::cerr << "Invalid port\n";
            return 1;
        }
    }

    int socket_fd = -1;

    try {
        socket_fd = connectToServer(ip, port);

        std::cout << "Connected to Btreon at "
                  << ip << ":" << port << '\n';

        std::cout << "Commands: PUT, GET, DELETE, EXIT\n";

        std::string line;

        while (true) {
            std::cout << "btreon> " << std::flush;

            if (!std::getline(std::cin, line)) {
                break;
            }

            if (!processCommand(socket_fd, line)) {
                break;
            }
        }

        close(socket_fd);
        return 0;

    } catch (const std::exception& error) {
        std::cerr << "Client error: "
                  << error.what() << '\n';

        if (socket_fd >= 0) {
            close(socket_fd);
        }

        return 1;
    }
}
