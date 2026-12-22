#include "wavebench/config.hpp"
#include "wavebench/error.hpp"

#include <cmath>
#include <cstdint>
#include <limits>
#include <vector>

namespace wavebench {

void validate_config(const config& cfg) {
    if (cfg.grid_w < 3 || cfg.grid_h < 3) {
        throw config_error("Grid dimensions must be at least 3");
    }

    constexpr auto max_dimension = std::numeric_limits<std::uint32_t>::max();

    if (cfg.grid_w > max_dimension || cfg.grid_h > max_dimension) {
        throw config_error("Grid dimensions are too large");
    }

    const auto max_elements = std::vector<double>().max_size();

    if (cfg.grid_w > max_elements / cfg.grid_h) {
        throw config_error("Grid size overflow");
    }

    const double cfl_limit = 1.0 / std::sqrt(2.0);

    if (!std::isfinite(cfg.rho) || cfg.rho <= 0.0 || cfg.rho > cfl_limit) {
        throw config_error("CFL condition violated");
    }

    if (!std::isfinite(cfg.gamma) || cfg.gamma < 0.0) {
        throw config_error("Invalid damping coefficient");
    }

    if (!cfg.initial) {
        throw config_error("Initial field is required");
    }

    if (cfg.threads == 0) {
        throw config_error("Thread count must be positive");
    }

    if (cfg.regions == 0) {
        throw config_error("Region count must be positive");
    }

    switch (cfg.boundary) {
    case boundary_type::fixed:
    case boundary_type::reflecting:
    case boundary_type::periodic:
        break;

    default:
        throw config_error("Unknown boundary type");
    }

    switch (cfg.decomposition) {
    case decomposition_type::stripes:
    case decomposition_type::blocks:
        break;

    default:
        throw config_error("Unknown decomposition type");
    }

    switch (cfg.stopping) {
    case stop_mode::step_limit:
        break;

    case stop_mode::amplitude:
        if (!std::isfinite(cfg.eps_amp) || cfg.eps_amp <= 0.0) {
            throw config_error("Invalid amplitude threshold");
        }
        break;

    default:
        throw config_error("Unknown stop mode");
    }

    if (cfg.snapshot_dir.has_value()) {
        if (cfg.snapshot_dir->empty()) {
            throw config_error("Snapshot directory cannot be empty");
        }

        if (cfg.snapshot_period == 0) {
            throw config_error("Snapshot period must be positive");
        }
    }

    if (cfg.inject_failure.has_value()) {
        const auto& failure = *cfg.inject_failure;

        if (failure.step == 0 || failure.x >= cfg.grid_w || failure.y >= cfg.grid_h) {
            throw config_error("Invalid failure injection parameters");
        }
    }
}

} // namespace wavebench