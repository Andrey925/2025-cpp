#include "kernel.hpp"
#include "oracle.hpp"
#include "test_utils.hpp"

#include "wavebench/config.hpp"

#include <cmath>

using namespace wavebench;
using namespace wavebench::detail;
using namespace testing;

TEST(test_fixed_boundary) {
    config cfg;

    cfg.grid_w = 17;
    cfg.grid_h = 17;
    cfg.boundary = boundary_type::fixed;

    cfg.initial = [](double x, double y) { return 1.0 + x + y; };

    field_data previous;
    field_data current;

    initialize_fields(cfg, previous, current);

    for (std::size_t step = 1; step <= 50; ++step) {
        serial_step(previous, current, cfg, step);

        for (std::size_t y = 0; y < cfg.grid_h; ++y) {
            for (std::size_t x = 0; x < cfg.grid_w; ++x) {
                if (x == 0 || y == 0 || x + 1 == cfg.grid_w || y + 1 == cfg.grid_h) {
                    require(current[index_of(x, y, cfg.grid_w)] == 0.0, "Fixed boundary changed");
                }
            }
        }
    }
}

TEST(test_reflecting_boundary) {
    config cfg;

    cfg.grid_w = 17;
    cfg.grid_h = 17;
    cfg.rho = 0.5;
    cfg.boundary = boundary_type::reflecting;

    cfg.initial = [](double x, double y) { return x == 0.0625 && y == 0.5 ? 1.0 : 0.0; };

    field_data previous;
    field_data current;

    initialize_fields(cfg, previous, current);

    serial_step(previous, current, cfg, 1);

    require_near(current[index_of(0, 8, cfg.grid_w)], 0.5, 1e-14, "Incorrect mirror reflection");

    for (std::size_t step = 2; step <= 15; ++step) {
        serial_step(previous, current, cfg, step);
    }

    for (std::size_t y = 0; y < cfg.grid_h; ++y) {
        for (std::size_t x = 0; x < cfg.grid_w; ++x) {
            const auto first = index_of(x, y, cfg.grid_w);

            const auto second = index_of(x, cfg.grid_h - 1 - y, cfg.grid_w);

            require_near(current[first], current[second], 1e-12, "Reflection symmetry violated");
        }
    }

    const auto expected = oracle::simulate(cfg, 15);

    require(oracle::bitwise_equal(current, expected), "Reflecting boundary differs from oracle");
}

TEST(test_periodic_boundary) {
    config cfg;

    cfg.grid_w = 16;
    cfg.grid_h = 16;
    cfg.rho = 0.5;
    cfg.boundary = boundary_type::periodic;

    cfg.initial = [](double x, double y) { return x == 0.9375 && y == 0.5 ? 1.0 : 0.0; };

    field_data previous;
    field_data current;

    initialize_fields(cfg, previous, current);

    serial_step(previous, current, cfg, 1);

    require_near(current[index_of(0, 8, cfg.grid_w)], 0.25, 1e-14,
                 "Periodic wave did not cross boundary");
}

TEST(test_all_boundaries_against_oracle) {
    for (const auto boundary :
         {boundary_type::fixed, boundary_type::reflecting, boundary_type::periodic}) {
        config cfg;

        cfg.grid_w = 19;
        cfg.grid_h = 13;
        cfg.boundary = boundary;

        cfg.initial = [](double x, double y) { return std::sin(3.0 * x) * std::cos(2.0 * y); };

        field_data previous;
        field_data current;

        initialize_fields(cfg, previous, current);

        for (std::size_t step = 1; step <= 40; ++step) {
            serial_step(previous, current, cfg, step);
        }

        const auto expected = oracle::simulate(cfg, 40);

        require(oracle::bitwise_equal(current, expected),
                "Boundary implementation differs from oracle");
    }
}