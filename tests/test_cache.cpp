#include "lablog/lablog.hpp"
#include "test_utils.hpp"

using namespace lablog;

void test_memory_limit() {
    temp_directory dir;

    config cfg;
    cfg.ram_limit = 6;

    logger db(dir.path(), cfg);

    db.record("a", "11");
    db.record("b", "22");
    db.record("c", "33");

    check(db.size() == 3, "Records lost after eviction");

    check(db.memory_used() <= 6, "Memory limit exceeded");

    check(!db.is_cached("a"), "Oldest record still cached");

    check(db.read("a") == "11", "Cannot read evicted record");

    check(db.memory_used() <= 6, "Memory limit exceeded after read");
}

void test_fifo_order() {
    temp_directory dir;

    config cfg;
    cfg.ram_limit = 6;

    logger db(dir.path(), cfg);

    db.record("a", "11");
    db.record("b", "22");

    db.read("a");

    db.record("c", "33");

    check(!db.is_cached("a"), "FIFO must evict a");

    check(db.is_cached("b"), "FIFO incorrectly evicted b");

    check(db.is_cached("c"), "FIFO must retain c");

    db.read("a");

    check(!db.is_cached("b"), "FIFO must evict b next");

    check(db.is_cached("a"), "Reloaded value missing");
}

void run_cache_tests() {
    test_memory_limit();
    test_fifo_order();
}