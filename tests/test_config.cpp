#include "test_utils.hpp"

#include "wavebench/config.hpp"
#include "wavebench/error.hpp"

#include <cmath>
#include <limits>

using namespace wavebench;
using namespace testing;

namespace {

config valid_config() {
    config cfg;

    cfg.initial = [](double x, double y) { return x * y; };

    return cfg;
}

} // namespace

TEST(test_valid_config) {
    const auto cfg = valid_config();

    validate_config(cfg);
}

TEST(test_variant_defaults) {
    const config cfg;

    require(cfg.threads == 4, "Incorrect thread count");

    require(cfg.gamma == 0.0, "Incorrect damping");

    require(cfg.snapshot_period == 24, "Incorrect snapshot period");

    require(cfg.boundary == boundary_type::reflecting, "Incorrect boundary type");

    require(cfg.decomposition == decomposition_type::blocks, "Incorrect decomposition");

    require(cfg.stopping == stop_mode::step_limit, "Incorrect stopping mode");
}

TEST(test_invalid_grid) {
    auto cfg = valid_config();

    cfg.grid_w = 1;

    require_throws<config_error>([&] { validate_config(cfg); }, "Invalid grid width");

    cfg.grid_w = 16;
    cfg.grid_h = 0;

    require_throws<config_error>([&] { validate_config(cfg); }, "Invalid grid height");
}

TEST(test_missing_initial_field) {
    config cfg;

    require_throws<config_error>([&] { validate_config(cfg); }, "Missing initial field");
}

TEST(test_cfl_limit) {
    auto cfg = valid_config();

    cfg.rho = 1.0 / std::sqrt(2.0);

    validate_config(cfg);
}

TEST(test_cfl_violation) {
    auto cfg = valid_config();

    cfg.rho = 0.8;

    require_throws<config_error>([&] { validate_config(cfg); }, "CFL violation");
}

TEST(test_invalid_rho) {
    auto cfg = valid_config();

    for (double value : {0.0, -0.1, std::numeric_limits<double>::infinity(),
                         std::numeric_limits<double>::quiet_NaN()}) {
        cfg.rho = value;

        require_throws<config_error>([&] { validate_config(cfg); }, "Invalid rho");
    }
}

TEST(test_invalid_gamma) {
    auto cfg = valid_config();

    cfg.gamma = -1.0;

    require_throws<config_error>([&] { validate_config(cfg); }, "Negative damping");
}

TEST(test_zero_threads) {
    auto cfg = valid_config();

    cfg.threads = 0;

    require_throws<config_error>([&] { validate_config(cfg); }, "Zero threads");
}

TEST(test_zero_regions) {
    auto cfg = valid_config();

    cfg.regions = 0;

    require_throws<config_error>([&] { validate_config(cfg); }, "Zero regions");
}

TEST(test_invalid_threshold) {
    auto cfg = valid_config();

    cfg.stopping = stop_mode::amplitude;
    cfg.eps_amp = -1.0;

    require_throws<config_error>([&] { validate_config(cfg); }, "Invalid amplitude threshold");
}

TEST(test_invalid_snapshot_period) {
    auto cfg = valid_config();

    cfg.snapshot_dir = "frames";
    cfg.snapshot_period = 0;

    require_throws<config_error>([&] { validate_config(cfg); }, "Invalid snapshot period");
}