#include "oracle.hpp"

#include <bit>
#include <cstdint>
#include <utility>

namespace oracle {

field simulate(const wavebench::config& cfg, std::size_t steps) {
    const auto width = cfg.grid_w;
    const auto height = cfg.grid_h;
    const auto size = width * height;

    field previous(size);
    field current(size);
    field next(size);

    const bool periodic = cfg.boundary == wavebench::boundary_type::periodic;

    const bool fixed = cfg.boundary == wavebench::boundary_type::fixed;

    const double dx = static_cast<double>(periodic ? width : width - 1);

    const double dy = static_cast<double>(periodic ? height : height - 1);

    for (std::size_t j = 0; j < height; ++j) {
        for (std::size_t i = 0; i < width; ++i) {
            const auto k = j * width + i;

            if (fixed && (i == 0 || j == 0 || i + 1 == width || j + 1 == height)) {
                current[k] = 0.0;
                previous[k] = 0.0;
                continue;
            }

            const double x = static_cast<double>(i) / dx;

            const double y = static_cast<double>(j) / dy;

            current[k] = cfg.initial(x, y);

            previous[k] = cfg.initial_prev ? cfg.initial_prev(x, y) : current[k];
        }
    }

    for (std::size_t step = 0; step < steps; ++step) {
        for (std::size_t j = 0; j < height; ++j) {
            for (std::size_t i = 0; i < width; ++i) {
                const auto k = j * width + i;

                if (fixed && (i == 0 || j == 0 || i + 1 == width || j + 1 == height)) {
                    next[k] = 0.0;
                    continue;
                }

                double left = 0.0;
                double right = 0.0;
                double up = 0.0;
                double down = 0.0;

                if (i == 0) {
                    left = periodic ? current[k + width - 1] : current[k + 1];
                } else {
                    left = current[k - 1];
                }

                if (i + 1 == width) {
                    right = periodic ? current[j * width] : current[k - 1];
                } else {
                    right = current[k + 1];
                }

                if (j == 0) {
                    up = periodic ? current[(height - 1) * width + i] : current[k + width];
                } else {
                    up = current[k - width];
                }

                if (j + 1 == height) {
                    down = periodic ? current[i] : current[k - width];
                } else {
                    down = current[k + width];
                }

                const double sum = left + right + up + down;

                const double laplace = sum - 4.0 * current[k];

                const double velocity = current[k] - previous[k];

                next[k] = 2.0 * current[k] - previous[k] + cfg.rho * cfg.rho * laplace -
                          cfg.gamma * cfg.rho * velocity;
            }
        }

        previous.swap(current);
        current.swap(next);
    }

    return current;
}

bool bitwise_equal(const field& first, const field& second) {
    if (first.size() != second.size()) {
        return false;
    }

    for (std::size_t i = 0; i < first.size(); ++i) {
        const auto a = std::bit_cast<std::uint64_t>(first[i]);

        const auto b = std::bit_cast<std::uint64_t>(second[i]);

        if (a != b) {
            return false;
        }
    }

    return true;
}

} // namespace oracle