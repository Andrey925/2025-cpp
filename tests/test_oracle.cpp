#include "jilog/reader.hpp"
#include "jilog/writer.hpp"

#include <string>
#include <vector>

using namespace jilog;

void check(bool condition, const std::string& message);

void expect_syntax_error(const std::string& input, std::size_t line, std::size_t column);

struct oracle_case {
    std::string input;
    std::string expected;
};

struct error_case {
    std::string input;
    std::size_t line;
    std::size_t column;
};

void test_oracle() {
    reader r;
    writer w;

    const std::vector<oracle_case> valid = {
        {"null", "\x6e\x75\x6c\x6c"},
        {"true", "\x74\x72\x75\x65"},
        {"25.0", "\x32\x35"},
        {R"("\u00e9")", "\x22\xc3\xa9\x22"},
        {R"("\u0041")", "\x22\x41\x22"},
        {"false", "\x66\x61\x6c\x73\x65"},
        {"[]", "\x5b\x5d"},
        {"{}", "\x7b\x7d"},
        {"-0", "\x2d\x30"},
        {R"("\u042F")", "\x22\xd0\xaf\x22"},
        {R"("\uD83D\uDE00")", "\x22\xf0\x9f\x98\x80\x22"},
    };

    const std::vector<error_case> invalid = {
        {"", 1, 1},    {"[1,]", 1, 4},       {"01", 1, 1},
        {"1e", 1, 3},  {"true false", 1, 6}, {"+1", 1, 1},
        {"[1,", 1, 4}, {R"({"a":})", 1, 6},  {"null true", 1, 6},
    };

    for (const auto& test : valid) {
        auto result = w.dump(r.parse(test.input));

        check(result == test.expected, "Oracle mismatch: " + test.input);
    }

    for (const auto& test : invalid) {
        expect_syntax_error(test.input, test.line, test.column);
    }

    check(valid.size() + invalid.size() >= 20, "At least 20 oracle cases required");
}