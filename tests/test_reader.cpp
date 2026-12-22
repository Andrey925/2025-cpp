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

void test_numbers() {
    reader r;

    check(r.parse("0").as_number() == 0.0, "Zero");
    check(std::signbit(r.parse("-0").as_number()), "Negative zero");
    check(r.parse("123").as_number() == 123.0, "Positive number");
    check(r.parse("-123").as_number() == -123.0, "Negative number");
    check(r.parse("0.5").as_number() == 0.5, "Fraction");
    check(r.parse("1e10").as_number() == 1e10, "Exponent");
    check(r.parse("1E-10").as_number() == 1e-10, "Negative exponent");
    check(r.parse("1e+3").as_number() == 1000.0, "Positive exponent");
    check(r.parse("2.50e1").as_number() == 25.0, "Decimal exponent");
}
void test_containers() {
    reader r;

    auto list = r.parse("[]");
    auto table = r.parse("{}");
    auto single = r.parse("[42]");

    check(list.size() == 0, "Empty list");
    check(table.size() == 0, "Empty table");

    // Проверь, что single содержит один элемент.
    // Проверь, что single[0].as_number() равно 42.0.
}

void test_escapes() {
    reader r;

    auto value = r.parse(R"("\b\f\n\r\t\"\\\/")");

    std::string expected = "\b\f\n\r\t\"\\/";

    check(value.as_text() == expected, "Escape sequences");
}

void run_reader_tests() {
    test_root_types();
    test_numbers();
    test_containers();
    test_escapes();
}