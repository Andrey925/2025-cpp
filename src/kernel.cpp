#include "kernel.hpp"

#include "wavebench/error.hpp"

#include <algorithm>
#include <cmath>
#include <utility>

namespace wavebench::detail {

std::size_t index_of(std::size_t x, std::size_t y, std::size_t width) noexcept {
    return y * width + x;
}

bool is_boundary(std::size_t x, std::size_t y, const config& cfg) noexcept {
    return x == 0 || y == 0 || x == cfg.grid_w - 1 || y == cfg.grid_h - 1;
}

void initialize_fields(const config& cfg, field_data& previous, field_data& current) {
    validate_config(cfg);

    const std::size_t size = cfg.grid_w * cfg.grid_h;

    previous.resize(size);
    current.resize(size);

    const bool periodic = cfg.boundary == boundary_type::periodic;

    const double scale_x = static_cast<double>(periodic ? cfg.grid_w : cfg.grid_w - 1);

    const double scale_y = static_cast<double>(periodic ? cfg.grid_h : cfg.grid_h - 1);

    for (std::size_t y = 0; y < cfg.grid_h; ++y) {
        for (std::size_t x = 0; x < cfg.grid_w; ++x) {
            const auto index = index_of(x, y, cfg.grid_w);

            if (cfg.boundary == boundary_type::fixed && is_boundary(x, y, cfg)) {
                current[index] = 0.0;
                previous[index] = 0.0;
                continue;
            }

            const double px = static_cast<double>(x) / scale_x;

            const double py = static_cast<double>(y) / scale_y;

            const double value = cfg.initial(px, py);

            const double prev_value = cfg.initial_prev ? cfg.initial_prev(px, py) : value;

            if (!std::isfinite(value) || !std::isfinite(prev_value)) {
                throw numerics_error(0, 0, x, y);
            }

            current[index] = value;
            previous[index] = prev_value;
        }
    }
}

// Previous and current layers follow the time-step order.
// NOLINTNEXTLINE(bugprone-easily-swappable-parameters)
double compute_cell(const field_data& previous, const field_data& current, const config& cfg,
                    std::size_t x, std::size_t y) noexcept {
    const auto width = cfg.grid_w;
    const auto height = cfg.grid_h;

    if (cfg.boundary == boundary_type::fixed && is_boundary(x, y, cfg)) {
        return 0.0;
    }

    const bool periodic = cfg.boundary == boundary_type::periodic;

    const std::size_t left_x = x > 0 ? x - 1 : (periodic ? width - 1 : 1);

    const std::size_t right_x = x + 1 < width ? x + 1 : (periodic ? 0 : width - 2);

    const std::size_t up_y = y > 0 ? y - 1 : (periodic ? height - 1 : 1);

    const std::size_t down_y = y + 1 < height ? y + 1 : (periodic ? 0 : height - 2);

    const auto index = index_of(x, y, width);

    const double center = current[index];
    const double old = previous[index];

    const double left = current[index_of(left_x, y, width)];

    const double right = current[index_of(right_x, y, width)];

    const double up = current[index_of(x, up_y, width)];

    const double down = current[index_of(x, down_y, width)];

    const double laplacian = left + right + up + down - 4.0 * center;

    const double rho_squared = cfg.rho * cfg.rho;

    const double damping = cfg.gamma * cfg.rho * (center - old);

    return 2.0 * center - old + rho_squared * laplacian - damping;
}

void serial_step(field_data& previous, field_data& current, const config& cfg, std::size_t step) {
    for (std::size_t y = 0; y < cfg.grid_h; ++y) {
        for (std::size_t x = 0; x < cfg.grid_w; ++x) {
            const auto index = index_of(x, y, cfg.grid_w);

            const double value = compute_cell(previous, current, cfg, x, y);

            if (!std::isfinite(value)) {
                throw numerics_error(0, step, x, y);
            }

            previous[index] = value;
        }
    }

    previous.swap(current);
}

double max_amplitude(const field_data& field) noexcept {
    double result = 0.0;

    for (const double value : field) {
        result = std::max(result, std::abs(value));
    }

    return result;
}

} // namespace wavebench::detail