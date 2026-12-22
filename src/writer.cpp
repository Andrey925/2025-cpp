#include "jilog/writer.hpp"

#include <array>
#include <charconv>
#include <cmath>
#include <ostream>
#include <string_view>
#include <utility>

namespace jilog {

namespace {

void quoted(std::string& out, std::string_view text) {
    constexpr std::string_view hex = "0123456789abcdef";
    constexpr std::string_view raw = "\"\\\b\f\n\r\t";
    constexpr std::string_view codes = "\"\\bfnrt";

    out += '"';

    for (char c : text) {
        auto i = raw.find(c);
        unsigned byte = static_cast<unsigned char>(c);

        if (i != std::string_view::npos) {
            out += '\\';
            out += codes[i];
        } else if (byte < 32) {
            out += "\\u00";
            out += hex[byte >> 4U];
            out += hex[byte & 15U];
        } else {
            out += c;
        }
    }

    out += '"';
}

void number(std::string& out, double value) {
    std::array<char, 350> buffer{};

    auto result = std::to_chars(buffer.data(), buffer.data() + buffer.size(), value,
                                std::chars_format::fixed);

    if (result.ec != std::errc{}) {
        throw error("Ошибка преобразования числа");
    }

    out.append(buffer.data(), result.ptr);

    if (std::abs(value) >= 0x1p53) {
        out += ".0";
    }
}

class printer {
  private:
    writer::options opts;
    std::string out;

    void newline(std::size_t level) {
        if (opts.pretty) {
            out += '\n';
            out.append(level * opts.indent, ' ');
        }
    }

    void emit(const node& n, std::size_t level) {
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
            quoted(out, n.as_text());
            return;

        case node::kind::table:
        case node::kind::list:
            break;
        }

        bool table = n.get_kind() == node::kind::table;

        out += table ? '{' : '[';

        const auto count = n.size();

        for (std::size_t i = 0; i < count; ++i) {
            if (i != 0) {
                out += ',';
            }

            newline(level + 1);

            if (table) {
                quoted(out, n.key_at(i));
                out += opts.pretty ? ": " : ":";
            }

            emit(table ? n[n.key_at(i)] : n[i], level + 1);
        }

        if (count != 0) {
            newline(level);
        }

        out += table ? '}' : ']';
    }

  public:
    explicit printer(writer::options options) : opts(options) {}

    std::string run(const node& root) {
        emit(root, 0);
        newline(0);

        return std::move(out);
    }
};

} // namespace

std::string writer::dump(const node& value) const {
    return printer(opts_).run(value);
}

std::ostream& operator<<(std::ostream& output, const node& value) {
    return output << writer{}.dump(value);
}

} // namespace jilog