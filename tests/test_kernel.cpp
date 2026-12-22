#include "kernel.hpp"
#include "oracle.hpp"
#include "test_utils.hpp"

#include "wavebench/config.hpp"

#include <cmath>
#include <numbers>

using namespace wavebench;
using namespace wavebench::detail;
using namespace testing;

TEST(test_initialization) {
    config cfg;

    cfg.grid_w = 16;
    cfg.grid_h = 12;

    cfg.initial = [](double x, double y) { return x + y; };

    field_data previous;
    field_data current;

    initialize_fields(cfg, previous, current);

    require(current.size() == 192, "Incorrect field size");

    require(previous == current, "Previous field must match initial field");

    require_near(current.front(), 0.0, 1e-14, "Incorrect first node");

    require_near(current.back(), 2.0, 1e-14, "Incorrect last node");
}

TEST(test_custom_previous_field) {
    config cfg;

    cfg.grid_w = 10;
    cfg.grid_h = 10;

    cfg.initial = [](double, double) { return 1.0; };

    cfg.initial_prev = [](double, double) { return 0.5; };

    field_data previous;
    field_data current;

    initialize_fields(cfg, previous, current);

    require(previous[0] == 0.5, "Incorrect previous field");

    require(current[0] == 1.0, "Incorrect current field");
}

TEST(test_constant_field) {
    config cfg;

    cfg.grid_w = 20;
    cfg.grid_h = 20;

    cfg.initial = [](double, double) { return 2.0; };

    field_data previous;
    field_data current;

    initialize_fields(cfg, previous, current);

    for (std::size_t step = 1; step <= 100; ++step) {
        serial_step(previous, current, cfg, step);
    }

    for (const double value : current) {
        require_near(value, 2.0, 1e-14, "Constant field changed");
    }
}

TEST(test_zero_field) {
    config cfg;

    cfg.grid_w = 16;
    cfg.grid_h = 12;

    cfg.initial = [](double, double) { return 0.0; };

    field_data previous;
    field_data current;

    initialize_fields(cfg, previous, current);

    for (std::size_t step = 1; step <= 50; ++step) {
        serial_step(previous, current, cfg, step);
    }

    require(max_amplitude(current) == 0.0, "Zero field changed");
}

TEST(test_serial_oracle) {
    config cfg;

    cfg.grid_w = 16;
    cfg.grid_h = 12;
    cfg.rho = 0.5;
    cfg.threads = 1;

    cfg.initial = [](double x, double y) {
        return 0.1 * std::sin(std::numbers::pi * x) * std::sin(std::numbers::pi * y);
    };

    field_data previous;
    field_data current;

    initialize_fields(cfg, previous, current);

    for (std::size_t step = 1; step <= 50; ++step) {
        serial_step(previous, current, cfg, step);
    }

    const auto expected = oracle::simulate(cfg, 50);

    require(oracle::bitwise_equal(current, expected), "Serial solver differs from oracle");
}

TEST(test_damping) {
    config cfg;

    cfg.grid_w = 8;
    cfg.grid_h = 8;
    cfg.rho = 0.5;
    cfg.gamma = 0.2;

    cfg.initial = [](double, double) { return 1.0; };

    cfg.initial_prev = [](double, double) { return 0.0; };

    field_data previous;
    field_data current;

    initialize_fields(cfg, previous, current);

    serial_step(previous, current, cfg, 1);

    require_near(current[0], 1.9, 1e-14, "Incorrect damping");
}

TEST(test_max_amplitude) {
    const field_data values = {-1.0, 2.0, -7.0, 3.0, 0.0};

    require_near(max_amplitude(values), 7.0, 1e-14, "Incorrect maximum amplitude");
}