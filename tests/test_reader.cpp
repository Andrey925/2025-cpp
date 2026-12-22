#include "jilog/reader.hpp"
#include "jilog/writer.hpp"

#include <cmath>
#include <stdexcept>
#include <string>

using namespace jilog;

void check(bool condition, const std::string& message);

void test_root_types() {
    reader r;

    check(r.parse("null").get_kind() == node::kind::blank, "Expected blank");

    check(r.parse("true").get_kind() == node::kind::flag, "Expected flag");

    check(r.parse("42").get_kind() == node::kind::number, "Expected number");

    check(r.parse(R"("Hello")").get_kind() == node::kind::text, "Expected text");

    check(r.parse("[]").get_kind() == node::kind::list, "Expected list");

    check(r.parse("{}").get_kind() == node::kind::table, "Expected table");
}

void run_reader_tests() {
    test_root_types();
}