#pragma once

#include "jilog/node.hpp"

#include <cstddef>
#include <iosfwd>
#include <string>

namespace jilog {

class writer {
  public:
    struct options {
        bool pretty = false;
        std::size_t indent = 2;
    };

    writer() = default;

    explicit writer(options opts) : opts_(opts) {}

    std::string dump(const node& value) const;

  private:
    options opts_;
};

std::ostream& operator<<(std::ostream& output, const node& value);

} // namespace jilog