#include "lablog/lablog.hpp"
#include "test_utils.hpp"

#include <iostream>

using namespace lablog;

void test_injected_failure(failure_mode mode) {
    temp_directory dir;

    {
        logger db(dir.path());

        db.record("a", "100");
        db.record("b", "200");
    }

    const auto path = dir.path() / "journal.bin";

    const auto original_size = std::filesystem::file_size(path);

    {
        config cfg;
        cfg.failure = mode;

        logger db(dir.path(), cfg);

        bool exception_received = false;

        try {
            db.record("c", "300");
        } catch (const io_error&) {
            exception_received = true;
        }

        check(exception_received, "Expected injected failure");

        check(db.size() == 2, "Memory state changed after failure");

        check(!db.read("c"), "Unconfirmed record is visible");

        check(db.read("a") == "100", "Original record a lost");

        check(db.read("b") == "200", "Original record b lost");

        check(db.journal_size() == original_size, "Journal rollback failed");
    }

    {
        logger reopened(dir.path());

        check(reopened.size() == 2, "Incorrect size after recovery");

        check(reopened.read("a") == "100", "Lost confirmed record a");

        check(reopened.read("b") == "200", "Lost confirmed record b");

        check(!reopened.read("c"), "Unconfirmed record recovered");

        reopened.record("d", "400");

        check(reopened.read("d") == "400", "Cannot write after recovery");
    }
}

void test_half_write() {
    test_injected_failure(failure_mode::half_write);
}

void test_before_sync() {
    test_injected_failure(failure_mode::before_sync);
}

void test_after_sync() {
    test_injected_failure(failure_mode::after_sync);
}

void run_crash_tests() {
    test_half_write();
    std::cout << "Half write test passed\n";

    test_before_sync();
    std::cout << "Before sync test passed\n";

    test_after_sync();
    std::cout << "After sync test passed\n";
}