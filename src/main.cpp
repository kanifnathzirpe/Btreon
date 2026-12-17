
#include "btreon/db.hpp"

#include <cassert>
#include <filesystem>
#include <iostream>

int main() {
    const std::string test_dir = "data/db_test";

    std::filesystem::remove_all(test_dir);

    // First database session.
    {
        btreon::DB db(test_dir);

        db.put("name", "Btreon");
        db.put("language", "C++");

        assert(db.get("name") == "Btreon");
        assert(db.get("language") == "C++");

        db.put("name", "Btreon DB");

        assert(db.get("name") == "Btreon DB");

        assert(db.remove("language"));
        assert(!db.get("language").has_value());

        assert(!db.remove("missing"));
    }

    // Second session: simulate a clean process restart.
    {
        btreon::DB db(test_dir);

        assert(db.get("name") == "Btreon DB");
        assert(!db.get("language").has_value());

        db.put("after_restart", "recovered");
        assert(db.get("after_restart") == "recovered");
    }

    // Third session: verify the new write also survives restart.
    {
        btreon::DB db(test_dir);

        assert(db.get("name") == "Btreon DB");
        assert(db.get("after_restart") == "recovered");
        assert(!db.get("language").has_value());
    }

    std::filesystem::remove_all(test_dir);

    std::cout << "All DB integration checks passed!\n";
    return 0;
}
