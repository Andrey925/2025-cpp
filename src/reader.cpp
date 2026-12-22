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

    static bool digit(char c) {
        return c >= '0' && c <= '9';
    }

    void digits() {
        if (!digit(peek())) {
            fail("Ожидалась цифра");
        }

        do {
            advance();
        } while (digit(peek()));
    }

    node number() {
        auto start = pos;
        auto first = offset;

        bool negative = accept('-');
        auto whole = offset;

        if (accept('0')) {
            if (digit(peek())) {
                throw syntax_error(start, "Недопустимый ведущий ноль");
            }
        } else {
            digits();
        }

        auto point = offset;

        if (accept('.')) {
            digits();
        }

        auto mantissa_end = offset;
        long long exponent = 0;

        if (accept('e') || accept('E')) {
            bool minus = accept('-');

            if (!minus) {
                accept('+');
            }

            if (!digit(peek())) {
                fail("Ожидалась цифра экспоненты");
            }

            while (digit(peek())) {
                if (exponent < static_cast<long long>(input.size()) + 400) {
                    exponent = exponent * 10 + (peek() - '0');
                }
                advance();
            }

            if (minus) {
                exponent = -exponent;
            }
        }

        double value = 0.0;

        auto begin = input.data() + first;
        auto finish = input.data() + offset;

        auto result = std::from_chars(begin, finish, value);

        if (result.ec == std::errc::result_out_of_range) {
            auto significant = whole;

            while (significant < mantissa_end &&
                   (input[significant] == '0' || input[significant] == '.')) {
                ++significant;
            }

            auto order = exponent + static_cast<long long>(point) -
                         static_cast<long long>(significant) - (significant < point ? 1 : 0);

            if (significant != mantissa_end && order >= 0) {
                throw syntax_error(start, "Число вне диапазона");
            }

            value = negative ? -0.0 : 0.0;

        } else if (result.ec != std::errc{} || result.ptr != finish) {
            throw syntax_error(start, "Неверный формат числа");
        }

        if (std::abs(value) < 2.2e-308) {
            value = std::copysign(0.0, value);
        }

        return node(value);
    }

    static void encode(std::string& text, unsigned cp) {
        if (cp < 128) {
            text += static_cast<char>(cp);
            return;
        }

        unsigned extra = cp < 2048 ? 1 : cp < 65536 ? 2 : 3;

        unsigned prefix = extra == 1 ? 0xc0 : extra == 2 ? 0xe0 : 0xf0;

        text += static_cast<char>(prefix | (cp >> (6U * extra)));

        while (extra > 0) {
            --extra;

            text += static_cast<char>(0x80U | ((cp >> (6U * extra)) & 63U));
        }
    }

    unsigned hex4() {
        unsigned value = 0;

        for (int i = 0; i < 4; ++i) {
            char c = peek();

            value *= 16;

            if (digit(c)) {
                value += c - '0';
            } else if (c >= 'a' && c <= 'f') {
                value += c - 'a' + 10;
            } else if (c >= 'A' && c <= 'F') {
                value += c - 'A' + 10;
            } else {
                fail("Ожидалась шестнадцатеричная цифра");
            }

            advance();
        }

        return value;
    }

    void escape(std::string& text) {
        position start = pos;

        advance();

        if (end()) {
            fail("Ожидался код экранирования");
        }

        constexpr std::string_view names = "\"\\/bfnrt";
        constexpr std::string_view values = "\"\\/\b\f\n\r\t";

        auto i = names.find(peek());

        if (i != std::string_view::npos) {
            text += values[i];
            advance();
            return;
        }

        if (!accept('u')) {
            throw syntax_error(start, "Недопустимое экранирование");
        }

        unsigned cp = hex4();

        if (cp >= 0xd800 && cp <= 0xdfff) {
            if (cp >= 0xdc00 || !accept('\\') || !accept('u')) {
                throw syntax_error(start, "Одиночный суррогат");
            }

            unsigned low = hex4();

            if (low < 0xdc00 || low > 0xdfff) {
                throw syntax_error(start, "Неверная суррогатная пара");
            }

            cp = 0x10000 + (cp - 0xd800) * 1024 + (low - 0xdc00);
        }

        encode(text, cp);
    }

    std::string quoted() {
        if (!accept('"')) {
            fail("Ожидалась открывающая кавычка");
        }

        std::string text;

        while (!accept('"')) {
            if (end()) {
                fail("Незакрытая строка");
            }

            if (static_cast<unsigned char>(peek()) < 32) {
                fail("Недопустимый управляющий символ");
            }

            if (peek() == '\\') {
                escape(text);
            } else {
                auto first = offset;
                advance();

                text.append(input.substr(first, offset - first));
            }
        }

        return text;
    }

    node container(std::size_t depth) {
        bool table = peek() == '{';
        char close = table ? '}' : ']';

        advance();
        space();

        node result = table ? node::make_table() : node(node::list_type{});

        if (accept(close)) {
            return result;
        }

        while (true) {
            if (table) {
                auto start = pos;
                auto key = quoted();

                if (result.contains(key)) {
                    throw syntax_error(start, "Повторяющийся ключ");
                }

                space();

                if (!accept(':')) {
                    fail("Ожидалось двоеточие");
                }

                result.insert(std::move(key), parse_value(depth));
            } else {
                result.append(parse_value(depth));
            }

            space();

            if (accept(close)) {
                return result;
            }

            if (!accept(',')) {
                fail("Ожидалась запятая или конец контейнера");
            }

            space();
        }
    }

    node parse_value(std::size_t depth) {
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

        case '"':
            return node(quoted());

        case '[':
        case '{':
            if (depth >= limit) {
                fail("Превышена глубина вложенности");
            }

            return container(depth + 1);

        default:
            if (peek() == '-' || digit(peek())) {
                return number();
            }

            fail("Ожидалось значение");
        }
    }

  public:
    parser(std::string_view text, std::size_t max_depth) : input(text), limit(max_depth) {}

    node run() {
        node result = parse_value(0);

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