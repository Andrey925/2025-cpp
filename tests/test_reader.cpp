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

void expect_syntax_error(const std::string& input, std::size_t line, std::size_t column) {
    reader r;

    try {
        r.parse(input);
    } catch (const syntax_error& e) {
        check(e.where().line == line, "Wrong error line");
        check(e.where().column == column, "Wrong error column");
        return;
    }

    throw std::runtime_error("Expected syntax_error");
}

void test_unicode() {
    reader r;

    check(r.parse(R"("\u0041")").as_text() == "A", "Unicode ASCII");

    check(r.parse(R"("\uD83D\uDE00")").as_text() == "😀", "Surrogate pair");

    expect_syntax_error(R"("\uDE00\uD83D")", 1, 2);
    expect_syntax_error(R"("\uD83D")", 1, 2);
    expect_syntax_error(R"("\u12")", 1, 6);
    expect_syntax_error(R"("\x41")", 1, 2);
}

void test_null_character() {
    reader r;
    writer w;

    auto value = r.parse(R"("A\u0000B\nC")");

    std::string expected("A\0B\nC", 5);

    check(value.as_text() == expected, "Embedded null character");

    check(w.dump(value) == R"("A\u0000B\nC")", "Null character serialization");
}

void test_depth() {
    reader r;

    std::string valid = std::string(63, '[') + "0" + std::string(63, ']');

    std::string invalid = std::string(65, '[') + "0" + std::string(65, ']');

    auto result = r.parse(valid);

    check(result.get_kind() == node::kind::list, "Valid nesting depth");

    expect_syntax_error(invalid, 1, 65);
}

void test_whitespace() {
    reader r;

    auto value = r.parse(" \r\n\t { \n \"a\" \t : \r\n [ 1 , 2 ] } \n");

    check(value["a"].size() == 2, "Whitespace parsing");

    check(value["a"][0].as_number() == 1.0, "First element");

    check(value["a"][1].as_number() == 2.0, "Second element");
}

void control_doc_1() {
    const std::string input = R"({
  "sensor" : "t-04" ,
  "readings" : [ 1 , 2.50e1 , -0 ] ,
  "meta" : { "unit" : "\u00b0C" , "unit" : "\u00b0K" } ,
  "ok" : true
})";

    expect_syntax_error(input, 4, 35);
}

void control_doc_2() {
    const std::string input = R"([
  1, 2, // три
])";

    expect_syntax_error(input, 3, 1);
}

void run_reader_tests() {
    test_root_types();
    test_numbers();
    test_containers();
    test_escapes();
    test_unicode();
    test_null_character();
    test_depth();
    test_whitespace();
    control_doc_1();
    control_doc_2();
}