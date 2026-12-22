#pragma once

#include "jilog/node.hpp"

#include <cstddef>
#include <iosfwd>
#include <string_view>

namespace jilog {

class reader {
  public:
    struct options {
        std::size_t max_depth = 64;
    };

    reader() = default;

    explicit reader(options opts) : opts_(opts) {}

    node parse(std::string_view text) const;
    node parse_stream(std::istream& input) const;

  private:
    options opts_;
};

} // namespace jilog