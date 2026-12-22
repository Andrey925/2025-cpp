#pragma once

#include <cstddef>
#include <stdexcept>
#include <string>

namespace wavebench {

class error : public std::runtime_error {
  public:
    using std::runtime_error::runtime_error;
};

class config_error : public error {
  public:
    using error::error;
};

class numerics_error : public error {
  public:
    numerics_error(std::size_t region, std::size_t step, std::size_t x, std::size_t y)
        : error("Non-finite value in region " + std::to_string(region) + ", step " +
                std::to_string(step) + ", node (" + std::to_string(x) + ", " + std::to_string(y) +
                ")"),
          region_(region), step_(step), x_(x), y_(y) {}

    [[nodiscard]] std::size_t region() const noexcept {
        return region_;
    }

    [[nodiscard]] std::size_t step() const noexcept {
        return step_;
    }

    [[nodiscard]] std::size_t x() const noexcept {
        return x_;
    }

    [[nodiscard]] std::size_t y() const noexcept {
        return y_;
    }

  private:
    std::size_t region_;
    std::size_t step_;
    std::size_t x_;
    std::size_t y_;
};

} // namespace wavebench