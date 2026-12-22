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

void test_invalid_syntax() {
    expect_syntax_error("", 1, 1);
    expect_syntax_error("{", 1, 2);
    expect_syntax_error("[1,", 1, 4);
    expect_syntax_error(R"({"a" 1})", 1, 6);
    expect_syntax_error("[1,]", 1, 4);
    expect_syntax_error(R"({"a":1,})", 1, 8);
}

void test_invalid_numbers() {
    expect_syntax_error("01", 1, 1);
    expect_syntax_error("1.", 1, 3);
    expect_syntax_error(".5", 1, 1);
    expect_syntax_error("1e", 1, 3);
    expect_syntax_error("+1", 1, 1);
    expect_syntax_error("NaN", 1, 1);
    expect_syntax_error("Infinity", 1, 1);
    expect_syntax_error("-", 1, 2);
}

void test_invalid_utf8() {
    std::string inside = "\"";
    inside += static_cast<char>(0xC3);

    std::string outside;
    outside += static_cast<char>(0xC3);

    expect_syntax_error(inside, 1, 2);
    expect_syntax_error(outside, 1, 1);
}

void test_invalid_tables() {
    expect_syntax_error(R"({"a"})", 1, 5);
    expect_syntax_error(R"({"a":})", 1, 6);
    expect_syntax_error(R"({"a"::1})", 1, 6);
    expect_syntax_error(R"({"a":{x:1}})", 1, 7);
}

void test_number_range() {
    reader r;

    expect_syntax_error("1e400", 1, 1);

    check(r.parse("1e-400").as_number() == 0.0, "Underflow must produce zero");
}

void test_trailing_data() {
    expect_syntax_error("true false", 1, 6);
    expect_syntax_error("123abc", 1, 4);
    expect_syntax_error("[] {}", 1, 4);
    expect_syntax_error("null\n42", 2, 1);
}

void test_error_message() {
    reader r;

    try {
        r.parse("[1,\n]");
    } catch (const syntax_error& e) {
        check(e.where().line == 2, "Incorrect error line");

        check(e.where().column == 1, "Incorrect error column");

        std::string message = e.what();

        check(message.starts_with("ЖИ-1: строка 2, столбец 1: "), "Incorrect error prefix");

        return;
    }

    throw std::runtime_error("Expected syntax error");
}
void test_duplicate_keys() {
    expect_syntax_error(R"({"a":1,"a":2,"b":3})", 1, 8);

    expect_syntax_error(R"({"a":{"x":1,"x":2}})", 1, 13);
}

std::string normalize(const std::string& input) {
    reader r;
    writer w;

    return w.dump(r.parse(input));
}

void test_variant_numbers() {
    check(normalize("25.0") == "25", "Variant A number format");
}

void test_negative_zero() {
    check(normalize("-0") == "-0", "Negative zero must be preserved");
}

void test_unicode_column() {
    expect_syntax_error(R"(["Я",])", 1, 6);
}

void test_normalization() {
    check(normalize("2.50e1") == "25", "Exponent normalization");
}

void test_key_order() {
    check(normalize(R"({"z":1,"a":2})") == R"({"z":1,"a":2})", "Insertion order must be preserved");
}

void test_slash_escape() {
    check(normalize(R"("\/")") == R"("/")", "Slash must not be escaped");
}

void test_orphan_surrogate() {
    expect_syntax_error(R"("\uD83D")", 1, 2);
}

void test_overflow() {
    expect_syntax_error("1e400", 1, 1);
}

void test_variant_comments() {
    check(normalize("[1,// comment\n2]") == "[1,2]", "Comments must be allowed");

    expect_syntax_error("[1,]", 1, 4);
}

void test_table_depth() {
    reader r({2});

    auto value = r.parse(R"({"a":{"b":1}})");

    check(value["a"]["b"].as_number() == 1.0, "Valid table depth");

    try {
        r.parse(R"({"a":{"b":{"c":1}}})");
    } catch (const syntax_error& e) {
        check(e.where() == position{1, 11}, "Invalid table depth position");
        return;
    }

    throw std::runtime_error("Expected depth error");
}

void test_golden_examples() {
    check(normalize("null") == "null", "g1");

    check(normalize("true") == "true", "g2");

    check(normalize("[]") == "[]", "g3 list");
    check(normalize("{}") == "{}", "g3 table");

    reader r;
    writer pretty({true, 2});

    auto value = r.parse(R"({"a":[1,2],"b":null})");

    const std::string expected = "{\n"
                                 "  \"a\": [\n"
                                 "    1,\n"
                                 "    2\n"
                                 "  ],\n"
                                 "  \"b\": null\n"
                                 "}\n";

    check(pretty.dump(value) == expected, "g4");

    check(normalize(R"("A\n\\")") == R"("A\n\\")", "g5");

    check(normalize(R"("\/")") == R"("/")", "g6");

    check(normalize("-12") == "-12", "g7");
}

void test_pretty() {
    reader r;
    writer w({true, 2});

    auto value = r.parse(R"({"a":[{},[]]})");

    const std::string expected = "{\n"
                                 "  \"a\": [\n"
                                 "    {},\n"
                                 "    []\n"
                                 "  ]\n"
                                 "}\n";

    check(w.dump(value) == expected, "Pretty formatting failed");
}

void test_round_trip() {
    reader r;

    auto verify = [&](const std::string& input) {
        auto value = r.parse(input);

        for (bool pretty : {false, true}) {
            writer w({pretty, 2});

            auto text = w.dump(value);
            auto restored = r.parse(text);

            check(restored == value, "Round trip failed: " + input);
        }
    };

    for (auto input : {"null",
                       "true",
                       "false",
                       "0",
                       "-0",
                       "123",
                       "-123",
                       "0.5",
                       "1e10",
                       "1E-10",
                       "1e+3",
                       "2.50e1",
                       "[]",
                       "{}",
                       "[42]",
                       R"("\b\f\n\r\t\"\\\/")",
                       R"("\u0041")",
                       R"("\uD83D\uDE00")",
                       R"("A\u0000B\nC")",
                       " \r\n\t { \n \"a\" \t : \r\n [ 1 , 2 ] } \n"}) {
        verify(input);
    }

    for (int depth : {63, 64}) {
        verify(std::string(depth, '[') + "0" + std::string(depth, ']'));
    }
}

void test_writer_escapes() {
    writer w;

    std::string text(1, '\0');

    text += "\b\f\n\r\t\x1f\"\\/éЯ😀";

    auto result = w.dump(node(text));

    check(result == R"("\u0000\b\f\n\r\t\u001f\"\\/éЯ😀")", "Writer escaping failed");
}

void test_writer_numbers() {
    reader r;
    writer w;

    for (auto input : {"25", "25.0", "2.5e+1"}) {
        auto value = r.parse(input);

        check(w.dump(value) == "25", "Number formatting failed");
    }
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
    test_invalid_syntax();
    test_invalid_numbers();
    test_number_range();
    test_invalid_utf8();
    test_invalid_tables();
    test_trailing_data();
    test_error_message();
    test_duplicate_keys();
    test_variant_numbers();
    test_negative_zero();
    test_unicode_column();
    test_normalization();
    test_key_order();
    test_slash_escape();
    test_orphan_surrogate();
    test_overflow();
    test_variant_comments();
    test_table_depth();
    test_golden_examples();
    test_pretty();
    test_round_trip();
    test_writer_escapes();
    test_writer_numbers();
}