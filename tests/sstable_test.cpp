#include "btreon/sstable.hpp"

#include <cassert>
#include <filesystem>
#include <fstream>
#include <stdexcept>
#include <iostream>

using namespace btreon;

static void test_corrupted_sstable_rejected() {
    const std::string path = "data/corrupt.sst";

    std::filesystem::remove(path);

    MemTable mt;
    mt.put(1, "apple", "red");
    mt.put(2, "banana", "yellow");

    SSTable::write(path, mt.entries());

    // Change one byte in the file.
    {
        std::fstream file(
            path,
            std::ios::in | std::ios::out | std::ios::binary
        );

        assert(file.is_open());

        file.seekp(20);
        char byte = 'X';
        file.write(&byte, 1);

        assert(file.good());
    }

    bool rejected = false;

    try {
        SSTable::read(path);
    } catch (const std::runtime_error&) {
        rejected = true;
    }

    assert(rejected);

    std::filesystem::remove(path);
}

static void test_valid_sstable_checksum() {
    const std::string path = "data/valid_checksum.sst";

    std::filesystem::remove(path);

    MemTable mt;

    mt.put(1, "apple", "red");
    mt.put(2, "banana", "yellow");
    mt.erase(3, "banana");

    SSTable::write(path, mt.entries());

    auto entries = SSTable::read(path);

    assert(entries.size() == 2);
    assert(entries[0].first == "apple");
    assert(entries[1].first == "banana");
    assert(entries[1].second.deleted);

    std::filesystem::remove(path);
}

static void test_write_and_read() {
    const std::string path = "data/test.sst";

    std::filesystem::remove("data/test.sst");

    MemTable mt;

    mt.put(1, "apple", "red");
    mt.put(2, "banana", "yellow");
    mt.put(3, "mango", "green");
    mt.erase(4, "banana");

    SSTable::write(path, mt.entries());

    auto entries = SSTable::read(path);

    assert(entries.size() == 3);

    assert(entries[0].first == "apple");
    assert(entries[0].second.value == "red");
    assert(entries[0].second.sequence_number == 1);

    assert(entries[1].first == "banana");
    assert(entries[1].second.deleted);
    assert(entries[1].second.sequence_number == 4);

    assert(entries[2].first == "mango");
    assert(entries[2].second.value == "green");

    std::filesystem::remove(path);
}

static void test_lookup() {
    const std::string path = "data/test_lookup.sst";

    MemTable mt;

    mt.put(1, "apple", "red");
    mt.put(2, "banana", "yellow");
    mt.erase(3, "banana");

    SSTable::write(path, mt.entries());

    auto entries = SSTable::read(path);

    auto apple = SSTable::get(entries, "apple");
    auto banana = SSTable::get(entries, "banana");
    auto missing = SSTable::get(entries, "orange");

    assert(apple.has_value());
    assert(apple->value == "red");
    assert(!apple->deleted);

    assert(banana.has_value());
    assert(banana->deleted);

    assert(!missing.has_value());

    std::filesystem::remove(path);
}

static void test_empty_sstable() {
    const std::string path = "data/empty.sst";

    SSTable::write(path, {});

    auto entries = SSTable::read(path);

    assert(entries.empty());

    std::filesystem::remove(path);
}

static void test_existing_file_rejected() {
    const std::string path = "data/existing.sst";

    {
        SSTable::write(path, {});
    }

    bool threw = false;

    try {
        SSTable::write(path, {});
    } catch (const std::runtime_error&) {
        threw = true;
    }

    assert(threw);

    std::filesystem::remove(path);
}

int main() {
    test_write_and_read();
    test_lookup();
    test_empty_sstable();
    test_existing_file_rejected();
    test_corrupted_sstable_rejected();
    test_valid_sstable_checksum();

    std::cout << "All SSTable checks passed!\n";

    return 0;
}