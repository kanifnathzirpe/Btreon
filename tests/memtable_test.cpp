#include "btreon/memtable.hpp"

#include <cassert>
#include <iostream>

using namespace btreon;

static void test_clear() {
    MemTable mt;

    mt.put(1, "apple", "red");
    mt.erase(2, "banana");

    assert(mt.size() == 2);

    mt.clear();

    assert(mt.empty());
    assert(mt.size() == 0);
    assert(!mt.get("apple").has_value());
    assert(!mt.get("banana").has_value());
}

static void test_basic() {
    MemTable mt;

    assert(mt.empty());
    assert(mt.size() == 0);
    assert(!mt.get("a").has_value());

    mt.put(1, "a", "one");

    assert(mt.get("a")->value == "one");
    assert(mt.get("a")->sequence_number == 1);

    mt.put(2, "a", "two");

    assert(mt.get("a")->value == "two");
    assert(mt.size() == 1);
}

static void test_older_put_rejected() {
    MemTable mt;

    mt.put(10, "k", "new");
    mt.put(5, "k", "old");

    auto entry = mt.get("k");

    assert(entry.has_value());
    assert(entry->value == "new");
    assert(entry->sequence_number == 10);
}

static void test_older_erase_rejected() {
    MemTable mt;

    mt.put(10, "k", "value");
    mt.erase(5, "k");

    auto entry = mt.get("k");

    assert(entry.has_value());
    assert(!entry->deleted);
    assert(entry->value == "value");
}

static void test_older_put_after_erase_rejected() {
    MemTable mt;

    mt.erase(10, "k");
    mt.put(5, "k", "stale");

    auto entry = mt.get("k");

    assert(entry.has_value());
    assert(entry->deleted);
    assert(entry->sequence_number == 10);
}

static void test_newer_erase() {
    MemTable mt;

    mt.put(10, "k", "value");
    mt.erase(11, "k");

    auto entry = mt.get("k");

    assert(entry.has_value());
    assert(entry->deleted);
    assert(entry->sequence_number == 11);
}

static void test_tombstone_visibility() {
    MemTable mt;

    mt.put(1, "apple", "red");
    mt.erase(2, "apple");

    auto entry = mt.get("apple");

    // MemTable must expose tombstones.
    assert(entry.has_value());
    assert(entry->deleted);
    assert(entry->sequence_number == 2);

    // Tombstone must remain in entries().
    auto entries = mt.entries();

    assert(entries.size() == 1);
    assert(entries[0].first == "apple");
    assert(entries[0].second.deleted);
}

static void test_erase_missing_key() {
    MemTable mt;

    mt.erase(1, "ghost");

    auto entry = mt.get("ghost");

    assert(entry.has_value());
    assert(entry->deleted);
}

static void test_equal_sequence_rejected() {
    MemTable mt;

    mt.put(7, "k", "first");
    mt.put(7, "k", "second");

    assert(mt.get("k")->value == "first");

    mt.erase(7, "k");

    assert(!mt.get("k")->deleted);
}

static void test_sorted_entries() {
    MemTable mt;

    mt.put(1, "b", "two");
    mt.put(2, "a", "one");
    mt.erase(3, "b");

    auto entries = mt.entries();

    assert(entries.size() == 2);
    assert(entries[0].first == "a");
    assert(entries[1].first == "b");
    assert(entries[1].second.deleted);
}

int main() {
    test_basic();
    test_older_put_rejected();
    test_older_erase_rejected();
    test_older_put_after_erase_rejected();
    test_newer_erase();
    test_tombstone_visibility();
    test_erase_missing_key();
    test_equal_sequence_rejected();
    test_sorted_entries();
    test_clear();

    std::cout << "All MemTable checks passed!\n";

    return 0;
}