#include "lablog/lablog.hpp"
#include "test_utils.hpp"

#include <fstream>
#include <random>
#include <string>

using namespace lablog;

void test_empty_journal() {
    temp_directory dir;

    const auto path = dir.path() / "journal.bin";

    {
        std::ofstream file(path, std::ios::binary);
        check(file.good(), "Cannot create empty journal");
    }

    logger db(dir.path());

    check(db.size() == 0, "Empty database expected");
    check(db.journal_size() == 16, "Header missing");
}

void test_truncated_journal() {
    for (std::uint64_t cut : {1U, 12U, 25U}) {
        temp_directory dir;

        {
            logger db(dir.path());

            db.record("a", "1");
            db.record("b", "2");
            db.record("c", "3");
        }

        const auto path = dir.path() / "journal.bin";

        auto size = std::filesystem::file_size(path);

        check(size == 88, "Unexpected journal size");

        std::filesystem::resize_file(path, size - cut);

        logger reopened(dir.path());

        check(reopened.read("a") == "1", "Lost first record");
        check(!reopened.read("c"), "Incomplete record restored");

        if (cut == 25) {
            check(reopened.size() == 1, "Expected one record");
            check(!reopened.read("b"), "Broken record restored");
        } else {
            check(reopened.size() == 2, "Expected two records");
            check(reopened.read("b") == "2", "Lost second record");
        }
    }
}

void test_corrupt_payload() {
    temp_directory dir;

    {
        logger db(dir.path());

        db.record("a", "1");
        db.record("b", "2");
        db.record("c", "3");
    }

    const auto path = dir.path() / "journal.bin";

    {
        std::fstream file(path, std::ios::binary | std::ios::in | std::ios::out);

        check(file.is_open(), "Cannot open journal");

        file.seekp(48);
        file.put(static_cast<char>(0xFF));

        check(file.good(), "Cannot corrupt payload");
    }

    logger db(dir.path());

    check(db.size() == 1, "Incorrect recovery size");
    check(db.read("a") == "1", "Valid record lost");
    check(!db.read("b"), "Corrupt record restored");
    check(!db.read("c"), "Invalid tail restored");
    check(db.journal_size() == 40, "Invalid truncation");
}

void test_random_journal() {
    for (unsigned seed = 0; seed < 100; ++seed) {
        temp_directory dir;

        std::mt19937 rng(seed);

        const auto path = dir.path() / "journal.bin";

        {
            std::ofstream file(path, std::ios::binary);

            for (int i = 0; i < 100; ++i) {
                file.put(static_cast<char>(rng() % 256));
            }

            check(file.good(), "Cannot write random data");
        }

        try {
            logger db(dir.path());

            check(db.journal_size() >= 16, "Invalid recovered journal");
        } catch (const corrupt_error&) {
            continue;
        }
    }
}

void run_recovery_tests() {
    test_empty_journal();
    test_truncated_journal();
    test_corrupt_payload();
    test_random_journal();
}