#pragma once

#include "wavebench/config.hpp"

#include <cstddef>
#include <vector>

namespace wavebench::detail {

struct region {
    std::size_t id;

    std::size_t x_begin;
    std::size_t x_end;

    std::size_t y_begin;
    std::size_t y_end;

    [[nodiscard]] std::size_t width() const noexcept {
        return x_end - x_begin;
    }

    [[nodiscard]] std::size_t height() const noexcept {
        return y_end - y_begin;
    }

    [[nodiscard]] std::size_t size() const noexcept {
        return width() * height();
    }

    [[nodiscard]] bool empty() const noexcept {
        return width() == 0 || height() == 0;
    }

    [[nodiscard]] bool contains(std::size_t x, std::size_t y) const noexcept {
        return x >= x_begin && x < x_end && y >= y_begin && y < y_end;
    }
};

[[nodiscard]] std::vector<region> make_regions(const config& cfg);

} // namespace wavebench::detail