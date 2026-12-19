#pragma once

#include <cstdint>
#include <map>
#include <string>
#include <vector>

namespace btreon {

    struct Node {
        std::string id;
        std::string host;
        std::uint16_t port;
    };

    class HashRing {
    public:
        explicit HashRing(
            const std::vector<Node>& nodes,
            std::size_t virtual_nodes = 64
        );

        const Node& getNode(const std::string& key) const;

    private:
        std::map<std::uint64_t, Node> ring_;

        static std::uint64_t hash(const std::string& value);
    };

}