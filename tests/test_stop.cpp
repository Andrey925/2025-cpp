#include "oracle.hpp"
#include "test_timeout.hpp"
#include "test_utils.hpp"

#include "wavebench/bench.hpp"

#include <atomic>
#include <cmath>
#include <latch>
#include <numbers>
#include <thread>

using namespace wavebench;
using namespace testing;

namespace {

config stop_config() {
    config cfg;

    cfg.grid_w = 64;
    cfg.grid_h = 64;
    cfg.threads = 4;
    cfg.regions = 8;
    cfg.rho = 0.5;

    cfg.initial = [](double x, double y) {
        return 0.1 * std::sin(std::numbers::pi * x) * std::sin(std::numbers::pi * y);
    };

    return cfg;
}

} // namespace

TEST(test_external_stop) {
    timeout_guard guard;

    auto cfg = stop_config();

    std::latch reached(1);
    std::latch resume(1);

    cfg.on_step = [&](std::size_t step) {
        if (step == 20) {
            reached.count_down();
            resume.wait();
        }
    };

    bench simulation(cfg);

    std::jthread stopper([&] {
        reached.wait();

        simulation.stop();

        resume.count_down();
    });

    simulation.run(1000);

    require(simulation.steps_done() == 20, "External stop failed");

    require(!simulation.running(), "Simulation remained active");

    const auto expected = oracle::simulate(cfg, 20);

    require(oracle::bitwise_equal(simulation.field(), expected),
            "External stop produced inconsistent field");
}

TEST(test_amplitude_stop) {
    timeout_guard guard;

    auto cfg = stop_config();

    cfg.gamma = 0.2;
    cfg.stopping = stop_mode::amplitude;
    cfg.eps_amp = 0.01;

    cfg.initial = [](double x, double y) {
        return 0.1 * std::cos(std::numbers::pi * x) * std::cos(std::numbers::pi * y);
    };

    bench simulation(cfg);

    simulation.run(5000);

    require(simulation.steps_done() > 0, "Simulation did not start");

    require(simulation.steps_done() < 5000, "Amplitude stop did not trigger");

    require(simulation.stats().max_amplitude < cfg.eps_amp, "Incorrect stopping amplitude");

    const auto expected = oracle::simulate(cfg, simulation.steps_done());

    require(oracle::bitwise_equal(simulation.field(), expected),
            "Amplitude stop produced inconsistent field");
}

TEST(test_resume_after_stop) {
    auto cfg = stop_config();

    bench continuous(cfg);

    continuous.run(200);

    bench* active = nullptr;

    cfg.on_step = [&](std::size_t step) {
        if (step == 70) {
            active->stop();
        }
    };

    bench interrupted(cfg);
    active = &interrupted;

    interrupted.run(200);

    require(interrupted.steps_done() == 70, "Incorrect interruption step");

    interrupted.run(130);

    require(interrupted.steps_done() == 200, "Incorrect resumed step count");

    require(oracle::bitwise_equal(interrupted.field(), continuous.field()),
            "Resumed field differs from continuous run");

    const auto expected = oracle::simulate(cfg, 200);

    require(oracle::bitwise_equal(interrupted.field(), expected),
            "Resumed field differs from oracle");
}

TEST(test_repeated_runs) {
    auto cfg = stop_config();

    bench simulation(cfg);

    for (int i = 0; i < 10; ++i) {
        simulation.run(10);
    }

    const auto expected = oracle::simulate(cfg, 100);

    require(simulation.steps_done() == 100, "Repeated run counter failed");

    require(oracle::bitwise_equal(simulation.field(), expected), "Repeated runs changed result");
}

TEST(test_field_access_during_run) {
    timeout_guard guard;

    auto cfg = stop_config();

    bench* active = nullptr;

    bool checked = false;

    cfg.on_step = [&](std::size_t step) {
        if (step == 5) {
            require_throws<error>([&] { static_cast<void>(active->field()); },
                                  "Field access allowed during run");

            checked = true;
        }
    };

    bench simulation(cfg);
    active = &simulation;

    simulation.run(20);

    require(checked, "Field access test was not executed");
}

TEST(test_snapshot_during_run) {
    timeout_guard guard;

    auto cfg = stop_config();

    bench* active = nullptr;

    bool checked = false;

    cfg.on_step = [&](std::size_t step) {
        if (step == 5) {
            require_throws<error>([&] { active->snapshot("forbidden_snapshot.bin"); },
                                  "Snapshot allowed during run");

            checked = true;
        }
    };

    bench simulation(cfg);
    active = &simulation;

    simulation.run(20);

    require(checked, "Snapshot access test was not executed");
}

TEST(test_nested_run_rejected) {
    timeout_guard guard;

    auto cfg = stop_config();

    bench* active = nullptr;

    bool checked = false;

    cfg.on_step = [&](std::size_t step) {
        if (step == 3) {
            require_throws<error>([&] { active->run(10); }, "Nested run was allowed");

            checked = true;
        }
    };

    bench simulation(cfg);
    active = &simulation;

    simulation.run(20);

    require(checked, "Nested run test was not executed");
}