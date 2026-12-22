#pragma once

#include <cstddef>
#include <filesystem>
#include <functional>
#include <optional>

namespace wavebench {

using field_fn = std::function<double(double, double)>;

enum class boundary_type { fixed, reflecting, periodic };

enum class decomposition_type { stripes, blocks };

enum class stop_mode { step_limit, amplitude };

struct failure_injection {
    std::size_t step;
    std::size_t x;
    std::size_t y;
};

struct config {
    std::size_t grid_w = 256;
    std::size_t grid_h = 256;

    double rho = 0.5;
    double gamma = 0.0;

    field_fn initial;
    field_fn initial_prev;

    boundary_type boundary = boundary_type::reflecting;

    decomposition_type decomposition = decomposition_type::blocks;

    std::size_t threads = 4;
    std::size_t regions = 4;

    stop_mode stopping = stop_mode::step_limit;

    double eps_amp = 1e-8;

    std::size_t snapshot_period = 24;

    std::optional<std::filesystem::path> snapshot_dir;

    std::optional<failure_injection> inject_failure;

    std::function<void(std::size_t)> on_step;
};

void validate_config(const config& cfg);

} // namespace wavebench