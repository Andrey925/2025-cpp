#include "jilog/reader.hpp"

#include <charconv>
#include <cmath>
#include <istream>
#include <iterator>
#include <string>
#include <utility>

namespace jilog {

namespace {

class parser {
  private:
    std::string_view input;
    std::size_t offset = 0;
    std::size_t limit;
    position pos;

    bool end() const {
        return offset == input.size();
    }

    char peek() const {
        return end() ? '\0' : input[offset];
    }

    [[noreturn]] void fail(const std::string& reason) const {
        throw syntax_error(pos, reason);
    }

    void advance() {
        if (end()) {
            fail("Неожиданный конец документа");
        }

        unsigned c = static_cast<unsigned char>(peek());
        ++offset;

        if (c >= 128) {
            if (c < 0xc2 || c > 0xf4) {
                fail("Недопустимый байт UTF-8");
            }

            unsigned count = c < 0xe0 ? 1 : c < 0xf0 ? 2 : 3;
            unsigned cp = c & (0x7fU >> (count + 1U));

            for (unsigned i = 0; i < count; ++i) {
                unsigned b = static_cast<unsigned char>(peek());

                if ((b & 0xc0U) != 0x80) {
                    fail("Недопустимый символ UTF-8");
                }

                cp = (cp << 6U) | (b & 63U);
                ++offset;
            }

            if ((count == 2 && cp < 2048) || (count == 3 && cp < 65536) || cp > 0x10ffff ||
                (cp >= 0xd800 && cp <= 0xdfff)) {
                fail("Недопустимый код UTF-8");
            }
        }

        if (c == '\n') {
            ++pos.line;
            pos.column = 1;
        } else if (c != '\r') {
            ++pos.column;
        }
    }

    bool accept(char c) {
        if (end() || peek() != c) {
            return false;
        }

        advance();
        return true;
    }

    void space() {
        while (!end()) {
            if (peek() == ' ' || peek() == '\t' || peek() == '\n' || peek() == '\r') {
                advance();
            } else if (input.substr(offset, 2) == "//") {
                while (!end() && peek() != '\n') {
                    advance();
                }
            } else {
                break;
            }
        }
    }

    void literal(std::string_view word) {
        for (char c : word) {
            if (!accept(c)) {
                fail("Неверный литерал");
            }
        }
    }

    node parse_value() {
        space();

        switch (peek()) {
        case 'n':
            literal("null");
            return node();

        case 't':
            literal("true");
            return node(true);

        case 'f':
            literal("false");
            return node(false);

        default:
            fail("Ожидалось значение");
        }
    }

  public:
    parser(std::string_view text, std::size_t max_depth) : input(text), limit(max_depth) {}

    node run() {
        node result = parse_value();

        space();

        if (!end()) {
            fail("Лишние символы после значения");
        }

        return result;
    }
};

} // namespace

node reader::parse(std::string_view text) const {
    return parser(text, opts_.max_depth).run();
}

node reader::parse_stream(std::istream& input) const {
    std::string text;

    try {
        if (input.fail() && !input.eof()) {
            throw syntax_error({}, "Ошибка входного потока");
        }

        text.assign(std::istreambuf_iterator<char>(input), std::istreambuf_iterator<char>());
    } catch (const std::ios_base::failure&) {
        throw syntax_error({}, "Ошибка чтения потока");
    }

    return parse(text);
}

} // namespace jilog