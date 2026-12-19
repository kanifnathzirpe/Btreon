#include "btreon/hash_ring.hpp"
#include "btreon/protocol.hpp"
#include "btreon/transport.hpp"

#include <arpa/inet.h>
#include <netinet/in.h>
#include <sys/socket.h>
#include <unistd.h>

#include <iostream>
#include <sstream>
#include <stdexcept>
#include <string>
#include <vector>

using namespace btreon;

int connectToNode(const Node& node) {
    int fd = socket(AF_INET, SOCK_STREAM, 0);

    if (fd < 0) {
        throw std::runtime_error("Socket creation failed");
    }

    sockaddr_in address{};
    address.sin_family = AF_INET;
    address.sin_port = htons(node.port);

    if (inet_pton(AF_INET, node.host.c_str(),
                  &address.sin_addr) <= 0) {
        close(fd);
        throw std::runtime_error("Invalid node IP address");
    }

    if (connect(fd, reinterpret_cast<sockaddr*>(&address),
                sizeof(address)) < 0) {
        close(fd);
        throw std::runtime_error("Connection to " + node.id + " failed");
    }

    return fd;
}

Response sendRequest(const Node& node, const Request& request) {
    int fd = connectToNode(node);

    try {
        auto frame = encodeRequest(request);
        sendFrame(fd, frame);

        std::vector<std::uint8_t> responseFrame;

        if (!recvFrame(fd, responseFrame)) {
            throw std::runtime_error("Server closed connection");
        }

        Response response = decodeResponse(responseFrame);
        close(fd);
        return response;
    } catch (...) {
        close(fd);
        throw;
    }
}

int main() {
    std::vector<Node> nodes = {
        {"node1", "127.0.0.1", 9001},
        {"node2", "127.0.0.1", 9002},
        {"node3", "127.0.0.1", 9003}
    };

    HashRing ring(nodes);

    std::cout << "Btreon Cluster Client\n";
    std::cout << "Commands: PUT, GET, DELETE, EXIT\n";

    std::string line;

    while (true) {
        std::cout << "btreon-cluster> ";

        if (!std::getline(std::cin, line)) {
            break;
        }

        std::istringstream input(line);

        std::string command;
        std::string key;

        input >> command;

        if (command == "EXIT") {
            break;
        }

        if (command != "PUT" &&
            command != "GET" &&
            command != "DELETE") {
            std::cout << "Unknown command\n";
            continue;
        }

        if (!(input >> key)) {
            std::cout << "Key is required\n";
            continue;
        }

        Request request{};

        request.key = key;

        if (command == "PUT") {
            std::string value;
            std::getline(input >> std::ws, value);

            request.operation = Operation::PUT;
            request.value = value;
        } else if (command == "GET") {
            request.operation = Operation::GET;
        } else {
            request.operation = Operation::DELETE_KEY;
        }

        try {
            const Node& node = ring.getNode(key);

            std::cout << "Routing key '" << key
                      << "' to " << node.id
                      << " (" << node.host << ":"
                      << node.port << ")\n";

            Response response = sendRequest(node, request);

            switch (response.status) {
                case Status::OK:
                    if (command == "GET") {
                        std::cout << "VALUE: "
                                  << response.value << '\n';
                    } else {
                        std::cout << "OK\n";
                    }
                    break;

                case Status::NOT_FOUND:
                    std::cout << "NOT FOUND\n";
                    break;

                case Status::ERROR:
                    std::cout << "Server returned an error\n";
                    break;
            }
        } catch (const std::exception& e) {
            std::cerr << "Request failed: " << e.what() << '\n';
        }
    }

    return 0;
}