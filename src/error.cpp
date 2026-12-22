#include "jilog/error.hpp"

namespace jilog {

syntax_error::syntax_error(position pos, const std::string& reason)
    : error("ЖИ-1: строка " + std::to_string(pos.line) + ", столбец " + std::to_string(pos.column) +
            ": " + reason),
      pos_(pos) {}

position syntax_error::where() const noexcept {
    return pos_;
}

} // namespace jilog