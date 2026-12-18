
#ifdef _MSC_VER
#pragma execution_character_set("utf-8")
#endif
#include <algorithm>
#include <cmath>
#include <cstddef>
#include <cstdlib>
#include <fstream>
#include <iomanip>
#include <iostream>
#include <iterator>
#include <locale>
#include <sstream>
#include <stdexcept>
#include <string>

#include <unordered_map>
#include <utility>

#include <vector>
#ifdef _WIN32
#define NOMINMAX
#include <cstdio>
#include <fcntl.h>
#include <io.h>
#include <windows.h>
#endif
namespace jilog {
    using std::size_t;
    using std::string;

    struct position {
        size_t line = 1, column = 1;
        bool operator==(const position& p) const { return line == p.line && column == p.column; }
    };
    struct error : std::runtime_error {
        using std::runtime_error::runtime_error;
    };
    struct type_error : error {
        using error::error;
    };
    struct syntax_error : error {
        position where;
        syntax_error(position p, const string& reason)
            : error("ЖИ-1: строка " + std::to_string(p.line) + ", столбец " + std::to_string(p.column) + ": " +
                reason),
            where(p) {
        }
    };

    class node {
    public:
        enum class kind { blank, flag, number, text, list, table };
        using sequence = std::vector<node>;

    private:
        kind type = kind::blank;
        double numeric = 0;
        string text;
        sequence items;
        std::vector<string> keys;
        std::unordered_map<string, size_t> index;
        void require(kind k) const {
            if (type != k) throw type_error("Неверный тип узла");
        }

    public:
        node() = default;
        explicit node(bool b) : type(kind::flag), numeric(b) {}
        explicit node(double d) : type(kind::number), numeric(d) {
            if (!std::isfinite(d)) throw type_error("Недопустимое число");
        }
        explicit node(string s) : type(kind::text), text(std::move(s)) {}
        explicit node(const char* s) : node(string(s)) {}
        explicit node(sequence v) : type(kind::list), items(std::move(v)) {}
        static node table() {
            node t;
            t.type = kind::table;
            return t;
        }
        node(const node&) = default;
        node(node&& n) : node() { swap(n); }
        node& operator=(node n) {
            swap(n);
            return *this;
        }
        void swap(node& n) {
            std::swap(type, n.type);
            std::swap(numeric, n.numeric);
            text.swap(n.text);
            items.swap(n.items);
            keys.swap(n.keys);
            index.swap(n.index);
        }
        bool operator==(const node& n) const {
            return type == n.type && numeric == n.numeric && text == n.text && keys == n.keys && items == n.items;
        }
        kind get_kind() const { return type; }
        bool as_flag() const {
            require(kind::flag);
            return numeric != 0;
        }
        double as_number() const {
            require(kind::number);
            return numeric;
        }
        const string& as_text() const {
            require(kind::text);
            return text;
        }
        const sequence& children() const {
            if (type != kind::list) require(kind::table);
            return items;
        }
        const string& key_at(size_t i) const {
            require(kind::table);
            if (i >= keys.size()) throw type_error("Нет ключа");
            return keys[i];
        }
        bool contains(const string& key) const {
            require(kind::table);
            return index.count(key) != 0;
        }
        void insert(string key, node value) {
            require(kind::table);
            auto entry = index.emplace(key, items.size());
            if (!entry.second) throw type_error("Повтор ключа");
            try {
                keys.push_back(std::move(key));
                items.push_back(std::move(value));
            }
            catch (...) {
                if (keys.size() > items.size()) keys.pop_back();
                index.erase(entry.first);
                throw;
            }
        }
        void append(node n) {
            require(kind::list);
            items.push_back(std::move(n));
        }
        const node& operator[](size_t i) const {
            require(kind::list);
            if (i >= items.size()) throw type_error("Выход за границы списка");
            return items[i];
        }
        const node& operator[](const string& k) const {
            require(kind::table);
            auto it = index.find(k);
            if (it == index.end()) throw type_error("Ключ отсутствует");
            return items[it->second];
        }
        node& operator[](size_t i) { return const_cast<node&>(static_cast<const node&>(*this)[i]); }
        node& operator[](const string& k) { return const_cast<node&>(static_cast<const node&>(*this)[k]); }
    };
    namespace {
        bool digit(char c) { return c >= '0' && c <= '9'; }

        void encode(string& text, unsigned cp) {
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

        class parser {
            const string& input;
            size_t offset = 0, limit;
            position pos;
            bool end() const { return offset == input.size(); }
            char peek() const { return end() ? '\0' : input[offset]; }
            [[noreturn]] void fail(const string& reason) const { throw syntax_error(pos, reason); }
            // Сдвиг на одну кодовую позицию, независимо от числа байтов.
            void advance() {
                if (end()) fail("ожидался символ");
                unsigned c = static_cast<unsigned char>(peek());
                ++offset;
                if (c >= 128) {
                    if (c < 0xc2 || c > 0xf4) fail("недопустим байт UTF-8");
                    unsigned count = c < 0xe0 ? 1 : c < 0xf0 ? 2 : 3;
                    unsigned cp = c & (0x7fU >> (count + 1U));
                    for (unsigned i = 0; i < count; ++i) {
                        unsigned b = static_cast<unsigned char>(peek());
                        if ((b & 0xc0U) != 0x80) fail("недопустим символ UTF-8");
                        cp = (cp << 6U) | (b & 63U);
                        ++offset;
                    }
                    if ((count == 2 && cp < 2048) || (count == 3 && cp < 65536) || cp > 0x10ffff ||
                        (cp >= 0xd800 && cp <= 0xdfff))
                        fail("недопустим код UTF-8");
                }
                if (c == '\n') {
                    ++pos.line;
                    pos.column = 1;
                }
                else if (c != '\r') ++pos.column;
            }
            bool accept(char c) {
                if (peek() != c) return false;
                advance();
                return true;
            }
            void space() {
                for (;;) {
                    if (peek() == ' ' || peek() == '\t' || peek() == '\n' || peek() == '\r') advance();
                    else if (input.compare(offset, 2, "//") == 0) {
                        while (!end() && peek() != '\n' && peek() != '\r')
                            advance();
                    }
                    else return;
                }
            }
            unsigned hex4() {
                unsigned value = 0;
                for (int i = 0; i < 4; ++i) {
                    char c = peek();
                    value *= 16;
                    if (digit(c)) value += c - '0';
                    else if (c >= 'a' && c <= 'f') value += c - 'a' + 10;
                    else if (c >= 'A' && c <= 'F') value += c - 'A' + 10;
                    else fail("ожидался шестнадцатеричный разряд");
                    advance();
                }
                return value;
            }
            void escape(string& text) {
                position start = pos;
                advance();
                if (end()) fail("ожидался код экранирования");
                static const string names = "\"\\/bfnrt", values = "\"\\/\b\f\n\r\t";
                auto i = names.find(peek());
                if (i != names.npos) {
                    text += values[i];
                    advance();
                    return;
                }
                if (!accept('u')) throw syntax_error(start, "недопустим код экранирования");
                unsigned cp = hex4();
                if (cp >= 0xd800 && cp <= 0xdfff) {
                    if (cp >= 0xdc00 || !accept('\\') || !accept('u'))
                        throw syntax_error(start, "недопустим одиночный суррогат");
                    unsigned low = hex4();
                    if (low < 0xdc00 || low > 0xdfff) throw syntax_error(start, "недопустим второй суррогат");
                    cp = 0x10000 + (cp - 0xd800) * 1024 + (low - 0xdc00);
                }
                encode(text, cp);
            }
            string read_string() {
                if (!accept('"')) fail("ожидался ключ в кавычках");
                string text;
                while (!accept('"')) {
                    if (end()) fail("ожидался конец строки в кавычках");
                    if (static_cast<unsigned char>(peek()) < 32) fail("недопустим управляющий символ");
                    if (peek() == '\\') escape(text);
                    else {
                        auto first = offset;
                        advance();
                        text.append(input, first, offset - first);
                    }
                }
                return text;
            }
            void digits() {
                if (!digit(peek())) fail("ожидался разряд числа");
                do {
                    advance();
                } while (digit(peek()));
            }
            node number() {
                auto start = pos;
                auto first = offset;
                accept('-');
                if (accept('0')) {
                    if (digit(peek())) throw syntax_error(start, "недопустим ведущий ноль числа");
                }
                else digits();
                if (accept('.')) digits();

                if (accept('e') || accept('E')) {
                    if (!accept('-')) accept('+');
                    if (!digit(peek())) fail("ожидался разряд экспоненты");
                    digits();
                }
                string token = input.substr(first, offset - first);
                double value = std::strtod(token.c_str(), nullptr);
                if (!std::isfinite(value)) throw syntax_error(start, "недопустим литерал числа вне диапазона");
                if (std::abs(value) < 2.2e-308) value = std::copysign(0.0, value);
                return node(value);
            }
            node literal(const string& word, node value) {
                auto start = pos;
                for (char c : word) {
                    if (end()) fail("ожидался конец литерала");
                    if (!accept(c)) throw syntax_error(start, "недопустим литерал");
                }
                return value;
            }
            node parse_value(size_t depth) {
                space();
                switch (peek()) {
                case 'n':
                    return literal("null", node{});
                case 't':
                    return literal("true", node(true));
                case 'f':
                    return literal("false", node(false));
                case '"':
                    return node(read_string());
                case '[':
                case '{':
                    if (depth >= limit) fail("недопустим уровень вложенности контейнера");
                    return container(depth + 1);
                default:
                    if (digit(peek()) || peek() == '-') return number();
                    fail("ожидался узел ЖИ-1");
                }
            }
            node container(size_t depth) {
                bool table = peek() == '{';
                char close = table ? '}' : ']';
                advance();
                space();
                node result = table ? node::table() : node(node::sequence{});
                if (accept(close)) return result;
                for (;;) {
                    if (table) {
                        auto start = pos;
                        auto key = read_string();
                        if (result.contains(key)) throw syntax_error(start, "недопустим повтор ключа");
                        space();
                        if (!accept(':')) fail("ожидался разделитель ':'");
                        result.insert(std::move(key), parse_value(depth));
                    }
                    else result.append(parse_value(depth));
                    space();
                    if (accept(close)) return result;
                    if (!accept(',')) fail("ожидался разделитель или конец контейнера");
                    space();
                }
            }

        public:
            parser(const string& text, size_t max_depth) : input(text), limit(max_depth) {}
            node run() {
                auto root = parse_value(0);
                space();
                if (!end()) fail("недопустим символ после значения");
                return root;
            }
        };
    } // namespace
    class reader {
    public:
        struct options {
            size_t max_depth = 64;
        };
        reader() = default;
        explicit reader(options opts) : opts_(opts) {}
        node parse(const string& text) const { return parser(text, opts_.max_depth).run(); }
        node parse_stream(std::istream& input) const {
            string text;
            try {
                if (input.fail() && !input.eof()) throw syntax_error({}, "недопустим поток ввода");
                text.assign(std::istreambuf_iterator<char>(input), std::istreambuf_iterator<char>());
            }
            catch (const std::ios_base::failure&) {
                throw syntax_error({}, "недопустим поток ввода");
            }
            return parse(text);
        }

    private:
        options opts_;
    };
    namespace {
        void write_string(string& out, const string& text) {
            static const string hex = "0123456789abcdef";
            static const string raw = "\"\\\b\f\n\r\t", codes = "\"\\bfnrt";
            out += '"';
            for (char c : text) {
                auto i = raw.find(c);
                unsigned byte = static_cast<unsigned char>(c);
                if (i != raw.npos) {
                    out += '\\';
                    out += codes[i];
                }
                else if (byte < 32) {
                    out += "\\u00";
                    out += hex[byte >> 4U];
                    out += hex[byte & 15U];
                }
                else out += c;
            }
            out += '"';
        }
        void number(string& out, double value) {

            // Увеличиваем точность, пока десятичная запись не восстановит исходное число.
            if (value == 0) {
                out += std::signbit(value) ? "-0" : "0";
                return;
            }
            int precision = 0;
            if (std::trunc(value) != value) {
                int order = static_cast<int>(std::floor(std::log10(std::abs(value))));
                precision = std::max(0, -order);
            }
            for (; precision <= 325; ++precision) {
                std::ostringstream stream;
                stream.imbue(std::locale::classic());
                stream << std::fixed << std::setprecision(precision) << value;
                string token = stream.str();
                if (std::strtod(token.c_str(), nullptr) == value) {
                    out += token;
                    if (std::abs(value) >= 9007199254740992.0) out += ".0";
                    return;
                }
            }
            throw error("Ошибка преобразования числа");
        }
    } // namespace
    class writer {
    public:
        struct options {
            bool pretty = false;
            size_t indent = 2;
        };
        writer() = default;
        explicit writer(options config) : opts(config) {}

    private:
        options opts;
        void newline(string& out, size_t level) const {
            if (opts.pretty) {
                out += '\n';
                out.append(level * opts.indent, ' ');
            }
        }
        void emit(string& out, const node& n, size_t level) const {
            switch (n.get_kind()) {
            case node::kind::blank:
                out += "null";
                return;
            case node::kind::flag:
                out += n.as_flag() ? "true" : "false";
                return;
            case node::kind::number:
                number(out, n.as_number());
                return;
            case node::kind::text:
                write_string(out, n.as_text());
                return;
            case node::kind::table:
            case node::kind::list:
                break;
            }
            bool table = n.get_kind() == node::kind::table;
            out += table ? '{' : '[';
            const auto& items = n.children();
            for (size_t i = 0; i < items.size(); ++i) {
                if (i) out += ',';
                newline(out, level + 1);
                if (table) {
                    write_string(out, n.key_at(i));
                    out += opts.pretty ? ": " : ":";
                }
                emit(out, items[i], level + 1);
            }
            if (!items.empty()) newline(out, level);
            out += table ? '}' : ']';
        }

    public:
        string dump(const node& n) const {
            string out;
            emit(out, n, 0);
            newline(out, 0);
            return out;
        }
    };
    std::ostream& operator<<(std::ostream& output, const node& value) { return output << writer{}.dump(value); }
} // namespace jilog
int main(int argc, char** argv) {
#ifdef _WIN32
    SetConsoleOutputCP(CP_UTF8);
    SetConsoleCP(CP_UTF8);
    _setmode(_fileno(stdout), _O_BINARY);
#endif
    try {
        using namespace jilog;
        jilog::reader reader;
        if (argc == 1) {
            std::cout << "\nВведите журнал одной строкой. Пустая строка завершает работу.\n";
            string line;
            while (std::cout << "> " && std::getline(std::cin, line) && !line.empty()) {
                try {
                    auto n = reader.parse(line);
                    std::cout << n << "\n" << jilog::writer({ true }).dump(n);
                }
                catch (const jilog::error& e) {
                    std::cout << e.what() << "\n";
                }
            }
            return 0;
        }
        if (argc > 3 || (argc == 3 && string(argv[2]) != "--compact")) {
            std::cerr << "jilog_demo FILE [--compact]\n";
            return 2;
        }
        std::ifstream file(argv[1], std::ios::binary);
        if (!file) {
            std::cerr << "Не удалось открыть файл\n";
            return 2;
        }
        std::cout << jilog::writer({ argc == 2 }).dump(reader.parse_stream(file));
    }
    catch (const std::exception& e) {
        std::cerr << e.what() << "\n";
        return 1;
    }
}
