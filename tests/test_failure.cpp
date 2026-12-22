#include "oracle.hpp"
#include "test_timeout.hpp"
#include "test_utils.hpp"

#include "wavebench/bench.hpp"

#include <cmath>
#include <limits>
#include <stdexcept>
#include <string>

using namespace wavebench;
using namespace testing;

namespace {

config failure_config() {
    config cfg;

    cfg.grid_w = 32;
    cfg.grid_h = 32;
    cfg.threads = 4;
    cfg.regions = 4;

    cfg.initial = [](double x, double y) { return x * y; };

    return cfg;
}

} // namespace

TEST(test_nan_injection) {
    timeout_guard guard;

    auto cfg = failure_config();

    cfg.inject_failure = failure_injection{10, 5, 7};

    bench simulation(cfg);

    bool detected = false;

    try {
        simulation.run(100);
    } catch (const numerics_error& ex) {
        detected = true;

        require(ex.step() == 10, "Incorrect failure step");

        require(ex.x() == 5, "Incorrect failure x");

        require(ex.y() == 7, "Incorrect failure y");

        require(ex.region() == 0, "Incorrect failure region");

        require(std::string(ex.what()).find("10") != std::string::npos,
                "Failure message lacks step");
    }

    require(detected, "Numerical failure was not detected");

    require(!simulation.running(), "Simulation remained active after failure");

    require(simulation.steps_done() == 9, "Failed step was incorrectly counted");

    const auto expected = oracle::simulate(cfg, 9);

    require(oracle::bitwise_equal(simulation.field(), expected),
            "Failure damaged last completed frame");
}

TEST(test_failure_last_region) {
    timeout_guard guard;

    auto cfg = failure_config();

    cfg.inject_failure = failure_injection{5, 31, 31};

    bench simulation(cfg);

    bool detected = false;

    try {
        simulation.run(20);
    } catch (const numerics_error& ex) {
        detected = true;

        require(ex.region() == 3, "Incorrect last-region identifier");

        require(ex.step() == 5, "Incorrect failure step");
    }

    require(detected, "Failure in last region was missed");
}

TEST(test_failure_first_step) {
    timeout_guard guard;

    auto cfg = failure_config();

    cfg.inject_failure = failure_injection{1, 0, 0};

    bench simulation(cfg);

    require_throws<numerics_error>([&] { simulation.run(100); }, "First-step failure was missed");

    require(simulation.steps_done() == 0, "Failed first step was counted");
}

TEST(test_invalid_failure_coordinates) {
    auto cfg = failure_config();

    cfg.inject_failure = failure_injection{10, 100, 100};

    require_throws<config_error>([&] { bench simulation(cfg); },
                                 "Invalid failure coordinates accepted");
}

TEST(test_initial_nan) {
    auto cfg = failure_config();

    cfg.initial = [](double, double) { return std::numeric_limits<double>::quiet_NaN(); };

    require_throws<numerics_error>([&] { bench simulation(cfg); }, "Initial NaN was accepted");
}

TEST(test_initial_infinity) {
    auto cfg = failure_config();

    cfg.initial = [](double, double) { return std::numeric_limits<double>::infinity(); };

    require_throws<numerics_error>([&] { bench simulation(cfg); }, "Initial infinity was accepted");
}

TEST(test_numerical_overflow) {
    timeout_guard guard;

    auto cfg = failure_config();

    cfg.initial = [](double, double) { return std::numeric_limits<double>::max(); };

    bench simulation(cfg);

    require_throws<numerics_error>([&] { simulation.run(5); }, "Numerical overflow was missed");

    require(!simulation.running(), "Overflow left simulation running");
}

TEST(test_failure_destructor) {
    timeout_guard guard;

    for (int i = 0; i < 10; ++i) {
        auto cfg = failure_config();

        cfg.inject_failure = failure_injection{3, 10, 12};

        bench simulation(cfg);

        require_throws<numerics_error>([&] { simulation.run(50); }, "Expected injected failure");
    }
}

TEST(test_callback_exception) {
    timeout_guard guard;

    auto cfg = failure_config();

    cfg.on_step = [](std::size_t step) {
        if (step == 5) {
            throw std::runtime_error("Injected callback failure");
        }
    };

    bench simulation(cfg);

    require_throws<std::runtime_error>([&] { simulation.run(100); },
                                       "Callback exception was suppressed");

    require(!simulation.running(), "Callback failure left workers running");

    require(simulation.steps_done() == 5, "Incorrect callback failure step");

    simulation.run(5);

    require(simulation.steps_done() == 10, "Cannot resume after callback failure");
}