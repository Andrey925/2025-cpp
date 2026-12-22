#include "test_utils.hpp"

#include "wavebench/bench.hpp"

#include <cmath>
#include <numbers>

using namespace wavebench;
using namespace testing;

namespace {

config metrics_config() {
    config cfg;

    cfg.grid_w = 32;
    cfg.grid_h = 24;

    cfg.threads = 4;
    cfg.regions = 8;

    cfg.initial = [](double x, double y) {
        return std::sin(std::numbers::pi * x) * std::sin(std::numbers::pi * y);
    };

    return cfg;
}

} // namespace

TEST(test_initial_metrics) {
    bench simulation(metrics_config());

    const auto stats = simulation.stats();

    require(stats.steps == 0, "Initial step count must be zero");

    require(stats.threads == 4, "Incorrect thread count");

    require(stats.regions == 8, "Incorrect region count");

    require(stats.snapshots == 0, "Incorrect initial snapshot count");

    require(!simulation.running(), "Simulation must initially be stopped");
}

TEST(test_completed_steps) {
    bench simulation(metrics_config());

    simulation.run(100);

    require(simulation.steps_done() == 100, "Incorrect completed steps");

    require(simulation.stats().steps == 100, "Incorrect metrics step count");
}

TEST(test_accumulated_steps) {
    bench simulation(metrics_config());

    simulation.run(30);
    simulation.run(50);
    simulation.run(20);

    require(simulation.steps_done() == 100, "Steps were not accumulated");

    require(simulation.stats().steps == 100, "Accumulated metrics are incorrect");
}

TEST(test_zero_step_metrics) {
    bench simulation(metrics_config());

    simulation.run(0);

    require(simulation.steps_done() == 0, "Zero step run changed counter");

    require(!simulation.running(), "Simulation remained active");
}

TEST(test_elapsed_time) {
    bench simulation(metrics_config());

    simulation.run(100);

    const auto stats = simulation.stats();

    require(std::isfinite(stats.elapsed_seconds), "Elapsed time is not finite");

    require(stats.elapsed_seconds >= 0.0, "Negative elapsed time");
}

TEST(test_amplitude_metrics) {
    bench simulation(metrics_config());

    simulation.run(50);

    double expected = 0.0;

    for (const double value : simulation.field()) {
        if (std::abs(value) > expected) {
            expected = std::abs(value);
        }
    }

    require_near(simulation.stats().max_amplitude, expected, 1e-14, "Incorrect amplitude metrics");
}

TEST(test_field_dimensions) {
    bench simulation(metrics_config());

    require(simulation.field().size() == 32 * 24, "Incorrect initial field size");

    simulation.run(50);

    require(simulation.field().size() == 32 * 24, "Field size changed");
}

TEST(test_public_config_validation) {
    auto cfg = metrics_config();

    cfg.rho = 1.0;

    require_throws<config_error>([&] { bench simulation(cfg); }, "Invalid CFL accepted by bench");
}