#pragma once

#include <cstddef>
#include <stdexcept>
#include <string>

namespace jilog {

struct position {
    std::size_t line = 1;
    std::size_t column = 1;

    bool operator==(const position&) const = default;
};

class error : public std::runtime_error {
  public:
    using std::runtime_error::runtime_error;
};

class syntax_error : public error {
  public:
    syntax_error(position pos, const std::string& reason);

    position where() const noexcept;

  private:
    position pos_;
};

class type_error : public error {
  public:
    using error::error;
};

} // namespace jilog