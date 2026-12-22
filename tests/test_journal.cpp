#include "lablog/checksum.hpp"
#include "lablog/lablog.hpp"
#include "test_utils.hpp"

#include <fstream>
#include <iterator>
#include <string>
#include <type_traits>
#include <vector>

using namespace lablog;

bytes read_file_bytes(const std::filesystem::path& path) {
    std::ifstream file(path, std::ios::binary);

    check(file.is_open(), "Cannot open test file");

    return bytes(std::istreambuf_iterator<char>(file), std::istreambuf_iterator<char>());
}

void test_checksum_vectors() {
    auto calculate = [](const std::string& text) {
        bytes data(text.begin(), text.end());

        return fletcher32(data);
    };

    check(calculate("abcde") == 0x4FF029C7U, "Fletcher vector 1");

    check(calculate("abcdef") == 0x50562A2DU, "Fletcher vector 2");

    check(calculate("abcdefgh") == 0xE1EB9195U, "Fletcher vector 3");
}

void test_unknown_version() {
    temp_directory dir;

    const auto path = dir.path() / "journal.bin";

    const bytes header = {0x4C, 0x41, 0x42, 0x4C, 0x02, 0x00, 0x00, 0x00,
                          0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00};

    {
        std::ofstream file(path, std::ios::binary);

        file.write(reinterpret_cast<const char*>(header.data()), header.size());

        check(file.good(), "Cannot write test header");
    }

    try {
        logger db(dir.path());
    } catch (const unknown_version& e) {
        check(e.offset() == 4, "Wrong version offset");
        return;
    }

    throw std::runtime_error("Expected unknown_version");
}
bytes expected_record() {
    return {0x4C, 0x41, 0x42, 0x4C, 0x01, 0x00, 0x00, 0x00,
            0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,

            0x0D, 0x00, 0x00, 0x00, 0xAC, 0x64, 0xC2, 0xFF,

            0x01, 0x02, 0x00, 0x00, 0x00, 0x74, 0x31, 0x02,
            0x00, 0x00, 0x00, 0x34, 0x32, 0x00, 0x00, 0x00};
}

void control_seq_1() {
    temp_directory dir;

    {
        logger db(dir.path());
        db.record("t1", "42");
    }

    auto actual = read_file_bytes(dir.path() / "journal.bin");

    check(actual.size() == 40, "CP1 size");
    check(actual == expected_record(), "CP1 bytes");
}

void control_seq_2() {
    temp_directory dir;

    {
        logger db(dir.path());

        db.record("t1", "42");
        db.erase("t1");
    }

    auto expected = expected_record();

    const bytes tombstone = {0x07, 0x00, 0x00, 0x00, 0x76, 0x33, 0xF0, 0x39,
                             0x02, 0x02, 0x00, 0x00, 0x00, 0x74, 0x31, 0x00};

    expected.insert(expected.end(), tombstone.begin(), tombstone.end());

    auto actual = read_file_bytes(dir.path() / "journal.bin");

    check(actual.size() == 56, "CP2 size");
    check(actual == expected, "CP2 bytes");

    logger reopened(dir.path());

    check(!reopened.read("t1"), "Deleted key restored");
}
void test_io_error() {
    temp_directory dir;

    const auto path = dir.path() / "blocked";

    {
        std::ofstream file(path);
        file << "This is a file";
        check(file.good(), "Cannot prepare test");
    }

    try {
        logger db(path / "database");
    } catch (const io_error& e) {
        check(e.code() != 0, "Missing operating system error code");
        return;
    }

    throw std::runtime_error("Expected io_error");
}

void test_exception_hierarchy() {
    static_assert(std::is_base_of_v<lablog::error, io_error>);

    static_assert(std::is_base_of_v<lablog::error, corrupt_error>);

    static_assert(std::is_base_of_v<corrupt_error, unknown_version>);

    static_assert(std::is_base_of_v<std::exception, lablog::error>);

    try {
        throw unknown_version("Unknown version", 4);
    } catch (const lablog::error& e) {
        check(std::string(e.what()) == "Unknown version", "Exception message mismatch");
    }
}
void run_journal_tests() {
    test_checksum_vectors();
    test_unknown_version();
    control_seq_1();
    control_seq_2();
    test_io_error();
    test_exception_hierarchy();
}