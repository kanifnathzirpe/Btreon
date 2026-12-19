#include "btreon/hash_ring.hpp"

#include <stdexcept>

namespace btreon {

    std::uint64_t HashRing::hash(const std::string& value) {
        constexpr std::uint64_t OFFSET_BASIS = 14695981039346656037ULL;
        constexpr std::uint64_t PRIME = 1099511628211ULL;

        std::uint64_t result = OFFSET_BASIS;

        for (unsigned char byte : value) {
            result ^= byte;
            result *= PRIME;
        }

        return result;
    }

    HashRing::HashRing(
        const std::vector<Node>& nodes,
        std::size_t virtual_nodes
    ) {
        if (nodes.empty()) {
            throw std::invalid_argument("HashRing requires at least one node");
        }

        if (virtual_nodes == 0) {
            throw std::invalid_argument("Virtual node count must be positive");
        }

        for (const auto& node : nodes) {
            if (node.id.empty()) {
                throw std::invalid_argument("Node ID cannot be empty");
            }

            for (std::size_t i = 0; i < virtual_nodes; ++i) {
                std::string virtual_id =
                    node.id + "#" + std::to_string(i);

                ring_.emplace(hash(virtual_id), node);
            }
        }
    }

    const Node& HashRing::getNode(const std::string& key) const {
        if (ring_.empty()) {
            throw std::runtime_error("Hash ring is empty");
        }

        auto it = ring_.lower_bound(hash(key));

        if (it == ring_.end()) {
            it = ring_.begin();
        }

        return it->second;
    }

}