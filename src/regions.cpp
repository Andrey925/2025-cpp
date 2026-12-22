#include "regions.hpp"

#include "wavebench/error.hpp"

#include <algorithm>
#include <cmath>

namespace wavebench::detail {

namespace {

// Arguments follow the order: length, partition count, boundary index.
// NOLINTNEXTLINE(bugprone-easily-swappable-parameters)
std::size_t split_point(std::size_t length, std::size_t parts, std::size_t index) noexcept {
    const std::size_t base = length / parts;
    const std::size_t remainder = length % parts;

    return index * base + std::min(index, remainder);
}

std::vector<region> make_stripes(const config& cfg) {
    std::vector<region> result;

    result.reserve(cfg.regions);

    for (std::size_t i = 0; i < cfg.regions; ++i) {
        const auto y_begin = split_point(cfg.grid_h, cfg.regions, i);

        const auto y_end = split_point(cfg.grid_h, cfg.regions, i + 1);

        result.push_back(region{i, 0, cfg.grid_w, y_begin, y_end});
    }

    return result;
}

std::vector<region> make_blocks(const config& cfg) {
    std::vector<region> result;

    result.reserve(cfg.regions);

    const double aspect = static_cast<double>(cfg.grid_h) / static_cast<double>(cfg.grid_w);

    const double ideal_rows = std::sqrt(static_cast<double>(cfg.regions) * aspect);

    const std::size_t min_rows = std::min(cfg.grid_h, 1 + (cfg.regions - 1) / cfg.grid_w);

    const std::size_t max_rows = std::min(cfg.grid_h, cfg.regions);

    const std::size_t rows =
        std::clamp(static_cast<std::size_t>(std::round(ideal_rows)), min_rows, max_rows);

    const std::size_t base_columns = cfg.regions / rows;

    const std::size_t extra_columns = cfg.regions % rows;

    std::size_t id = 0;

    for (std::size_t row = 0; row < rows; ++row) {
        const std::size_t columns = base_columns + (row < extra_columns ? 1 : 0);

        const auto y_begin = split_point(cfg.grid_h, rows, row);

        const auto y_end = split_point(cfg.grid_h, rows, row + 1);

        for (std::size_t column = 0; column < columns; ++column) {
            const auto x_begin = split_point(cfg.grid_w, columns, column);

            const auto x_end = split_point(cfg.grid_w, columns, column + 1);

            result.push_back(region{id, x_begin, x_end, y_begin, y_end});

            ++id;
        }
    }

    return result;
}

} // namespace

std::vector<region> make_regions(const config& cfg) {
    if (cfg.regions == 0 || cfg.grid_w == 0 || cfg.grid_h == 0) {
        throw config_error("Invalid region configuration");
    }

    switch (cfg.decomposition) {
    case decomposition_type::stripes:
        return make_stripes(cfg);

    case decomposition_type::blocks:
        return make_blocks(cfg);

    default:
        throw config_error("Unknown decomposition type");
    }
}

} // namespace wavebench::detail