
#include "btreon/hash_ring.hpp"

#include <cassert>
#include <iostream>
#include <set>
#include <stdexcept>
#include <string>
#include <vector>

int main() {
    using namespace btreon;

    std::cout << "Running HashRing tests...\n";

    // Test 1: Create a ring with three nodes.
    std::vector<Node> nodes = {
        {"node1", "127.0.0.1", 9001},
        {"node2", "127.0.0.1", 9002},
        {"node3", "127.0.0.1", 9003}
    };

    HashRing ring(nodes);

    std::cout << "[PASS] HashRing creation\n";

    // Test 2: Same key must always map to the same node.
    const auto& first = ring.getNode("apple");

    for (int i = 0; i < 100; ++i) {
        assert(ring.getNode("apple").id == first.id);
    }

    std::cout << "[PASS] Deterministic key routing\n";

    // Test 3: Every selected node must belong to the cluster.
    for (const auto& key : {"apple", "banana", "orange", "grape"}) {
        const auto& node = ring.getNode(key);

        assert(
            node.id == "node1" ||
            node.id == "node2" ||
            node.id == "node3"
        );
    }

    std::cout << "[PASS] Valid node selection\n";

    // Test 4: Keys should be distributed across all three nodes.
    std::set<std::string> selected_nodes;

    for (int i = 0; i < 1000; ++i) {
        std::string key = "key-" + std::to_string(i);

        const auto& node = ring.getNode(key);
        selected_nodes.insert(node.id);
    }

    assert(selected_nodes.size() == 3);

    std::cout << "[PASS] Distribution across all three nodes\n";

    // Test 5: Empty cluster must be rejected.
    bool empty_cluster_threw = false;

    try {
        HashRing invalid({});
    } catch (const std::invalid_argument&) {
        empty_cluster_threw = true;
    }

    assert(empty_cluster_threw);

    std::cout << "[PASS] Empty cluster rejection\n";

    // Test 6: Zero virtual nodes must be rejected.
    bool zero_virtual_nodes_threw = false;

    try {
        HashRing invalid(nodes, 0);
    } catch (const std::invalid_argument&) {
        zero_virtual_nodes_threw = true;
    }

    assert(zero_virtual_nodes_threw);

    std::cout << "[PASS] Zero virtual-node rejection\n";

    std::cout << "\nAll HashRing tests passed!\n";

    return 0;
}
