#include "lablog/lablog.hpp"
#include "test_utils.hpp"

#include <string>
#include <vector>

using namespace lablog;
void test_basic_operations() {
    temp_directory dir;
    logger db(dir.path());

    check(db.size() == 0, "Database must be empty");
    check(!db.read("t1"), "Unexpected value");

    check(!db.record("t1", "42"), "Unexpected old value");
    check(db.read("t1") == "42", "Read failed");

    check(db.record("t1", "100") == "42", "Overwrite failed");

    check(db.read("t1") == "100", "Updated value missing");

    check(db.erase("t1") == "100", "Erase failed");

    check(!db.erase("t1"), "Missing key erase failed");

    check(db.size() == 0, "Incorrect final size");
}
void test_size() {
    temp_directory dir;
    logger db(dir.path());

    db.record("a", "1");
    check(db.size() == 1, "Size after first record");

    db.record("b", "2");
    check(db.size() == 2, "Size after second record");

    db.erase("a");
    check(db.size() == 1, "Size after erase");

    db.record("c", "3");
    check(db.size() == 2, "Final size");
}
void test_reopen() {
    temp_directory dir;

    {
        logger db(dir.path());

        db.record("a", "100");
        db.record("b", "200");
        db.record("c", "300");

        db.erase("b");
    }

    {
        logger db(dir.path());

        check(db.size() == 2, "Reopen size");
        check(db.read("a") == "100", "Lost a");
        check(!db.read("b"), "Deleted key restored");
        check(db.read("c") == "300", "Lost c");
    }
}
void test_iterator_order() {
    temp_directory dir;
    logger db(dir.path());

    db.record("c", "3");
    db.record("a", "1");
    db.record("b", "2");

    std::vector<std::string> keys;

    for (const auto& entry : db) {
        keys.push_back(entry.first);
    }

    const std::vector<std::string> expected = {"a", "b", "c"};

    check(keys == expected, "Incorrect iterator order");
}
void test_prefix_search() {
    temp_directory dir;
    logger db(dir.path());

    db.record("temp1", "20");
    db.record("temp2", "25");
    db.record("pressure", "760");

    auto result = db.prefix("temp");

    check(result.size() == 2, "Prefix count");
    check(result[0].first == "temp1", "First prefix key");
    check(result[1].first == "temp2", "Second prefix key");

    check(db.prefix("xyz").empty(), "Empty prefix result");

    check(db.prefix("press").size() == 1, "Single prefix result");

    check(db.prefix("").size() == 3, "All prefix results");
}
void test_iterator_snapshot() {
    temp_directory dir;
    logger db(dir.path());

    db.record("a", "1");
    db.record("b", "2");

    auto it = db.begin();

    db.record("c", "3");
    db.record("a", "100");
    db.erase("b");

    check(it != db.end(), "Missing first snapshot key");

    auto first = *it;

    check(first.first == "a", "Snapshot first key");
    check(first.second == "100", "Updated value missing");

    ++it;

    check(it != db.end(), "Missing deleted snapshot key");

    auto second = *it;

    check(second.first == "b", "Snapshot second key");
    check(!second.second, "Deleted value must be empty");

    ++it;

    check(it == db.end(), "New key entered snapshot");
}
void run_logger_tests() {
    test_basic_operations();
    test_size();
    test_reopen();
    test_iterator_order();
    test_prefix_search();
    test_iterator_snapshot();
}