#include "btreon/db.hpp"

#include <cassert>
#include <filesystem>
#include <iostream>
#include <string>

using namespace btreon;

static void test_flush_and_read() {
    const std::string directory = "data/db_flush_test";

    std::filesystem::remove_all(directory);

    {
        DB db(directory);

        db.put("apple", "red");
        db.put("banana", "yellow");

        db.flush();

        // Values must remain readable after MemTable is cleared.
        assert(db.get("apple") == "red");
        assert(db.get("banana") == "yellow");
    }

    {
        DB db(directory);

        // Values must recover from SSTables after restart.
        assert(db.get("apple") == "red");
        assert(db.get("banana") == "yellow");
    }

    std::filesystem::remove_all(directory);
}

static void test_flush_then_update() {
    const std::string directory = "data/db_flush_update_test";

    std::filesystem::remove_all(directory);

    {
        DB db(directory);

        db.put("apple", "red");
        db.flush();

        db.put("apple", "green");

        assert(db.get("apple") == "green");
    }

    {
        DB db(directory);

        assert(db.get("apple") == "green");
    }

    std::filesystem::remove_all(directory);
}

static void test_delete_after_flush() {
    const std::string directory = "data/db_delete_flush_test";

    std::filesystem::remove_all(directory);

    {
        DB db(directory);

        db.put("apple", "red");
        db.flush();

        assert(db.get("apple") == "red");

        assert(db.remove("apple"));
        assert(!db.get("apple").has_value());

        db.flush();
    }

    {
        DB db(directory);

        assert(!db.get("apple").has_value());
    }

    std::filesystem::remove_all(directory);
}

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

void test_compaction_preserves_latest_value() {
    const std::string dir = "test_compaction_latest";
    std::filesystem::remove_all(dir);

    {
        btreon::DB db(dir);

        db.put("apple", "red");
        db.flush();

        db.put("apple", "green");
        db.flush();

        db.put("apple", "blue");
        db.flush();

        db.compact();

        assert(db.get("apple") == "blue");
    }

    {
        btreon::DB db(dir);
        assert(db.get("apple") == "blue");
    }

    std::filesystem::remove_all(dir);
}

void test_compaction_preserves_tombstones() {
    const std::string dir = "test_compaction_delete";
    std::filesystem::remove_all(dir);

    {
        btreon::DB db(dir);

        db.put("apple", "red");
        db.flush();

        assert(db.remove("apple"));
        db.flush();

        db.compact();

        assert(!db.get("apple").has_value());
    }

    {
        btreon::DB db(dir);
        assert(!db.get("apple").has_value());
    }

    std::filesystem::remove_all(dir);
}

void test_compaction_recovery_with_multiple_keys() {
    const std::string dir = "test_compaction_recovery";
    std::filesystem::remove_all(dir);

    {
        btreon::DB db(dir);

        db.put("apple", "red");
        db.put("banana", "yellow");
        db.flush();

        db.put("apple", "green");
        db.flush();

        db.remove("banana");
        db.put("mango", "orange");
        db.flush();

        db.compact();
    }

    {
        btreon::DB db(dir);

        assert(db.get("apple") == "green");
        assert(!db.get("banana").has_value());
        assert(db.get("mango") == "orange");
    }

    std::filesystem::remove_all(dir);
}

int main() {
    test_basic_db_operations();
    test_delete();
    test_recovery_after_restart();

    test_flush_and_read();
    test_flush_then_update();
    test_delete_after_flush();

    test_compaction_preserves_latest_value();
    test_compaction_preserves_tombstones();

    test_compaction_recovery_with_multiple_keys();
    std::cout << "All DB integration checks passed!\n";

    return 0;
}