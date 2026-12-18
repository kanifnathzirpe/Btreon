#include "btreon/db.hpp"

#include <cassert>
#include <filesystem>
#include <iostream>
#include <string>

using namespace btreon;

static void test_basic_db_operations() {
    const std::string directory = "data/db_basic_test";

    std::filesystem::remove_all(directory);

    {
        DB db(directory);

        db.put("name", "Btreon");
        db.put("language", "C++");

        assert(db.get("name") == "Btreon");
        assert(db.get("language") == "C++");

        // Update existing key.
        db.put("name", "BtreonDB");

        assert(db.get("name") == "BtreonDB");
    }

    std::filesystem::remove_all(directory);
}

static void test_delete() {
    const std::string directory = "data/db_delete_test";

    std::filesystem::remove_all(directory);

    {
        DB db(directory);

        db.put("key", "value");

        assert(db.get("key") == "value");

        assert(db.remove("key"));
        assert(!db.get("key").has_value());

        // Removing an already deleted key should return false.
        assert(!db.remove("key"));
    }

    std::filesystem::remove_all(directory);
}

static void test_recovery_after_restart() {
    const std::string directory = "data/db_recovery_test";

    std::filesystem::remove_all(directory);

    // First DB instance: write data.
    {
        DB db(directory);

        db.put("apple", "red");
        db.put("banana", "yellow");
        db.put("apple", "green");

        db.remove("banana");
    }

    // Second DB instance: recover data from WAL.
    {
        DB db(directory);

        assert(db.get("apple") == "green");
        assert(!db.get("banana").has_value());

        db.put("orange", "orange");
    }

    // Third DB instance: ensure subsequent writes also recover.
    {
        DB db(directory);

        assert(db.get("apple") == "green");
        assert(!db.get("banana").has_value());
        assert(db.get("orange") == "orange");
    }

    std::filesystem::remove_all(directory);
}

int main() {
    test_basic_db_operations();
    test_delete();
    test_recovery_after_restart();

    std::cout << "All DB integration checks passed!\n";

    return 0;
}