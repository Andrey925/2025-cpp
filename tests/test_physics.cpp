#include "kernel.hpp"
#include "test_utils.hpp"

#include "wavebench/config.hpp"

#include <algorithm>
#include <cmath>
#include <iostream>
#include <numbers>

using namespace wavebench;
using namespace wavebench::detail;
using namespace testing;

namespace {

double calculate_energy(const field_data& previous, const field_data& current, const config& cfg) {
    double energy = 0.0;

    const auto w = cfg.grid_w;
    const auto h = cfg.grid_h;

    for (std::size_t y = 0; y < h; ++y) {
        for (std::size_t x = 0; x < w; ++x) {
            const auto k = index_of(x, y, w);

            const auto xl = x == 0 ? 1 : x - 1;
            const auto xr = x + 1 == w ? w - 2 : x + 1;

            const auto yu = y == 0 ? 1 : y - 1;
            const auto yd = y + 1 == h ? h - 2 : y + 1;

            const double next = compute_cell(previous, current, cfg, x, y);

            const double velocity = (next - previous[k]) / (2.0 * cfg.rho);

            const double dx = current[index_of(xr, y, w)] - current[index_of(xl, y, w)];

            const double dy = current[index_of(x, yd, w)] - current[index_of(x, yu, w)];

            energy += 0.5 * velocity * velocity + 0.125 * (dx * dx + dy * dy);
        }
    }

    return energy;
}

double convergence_error(std::size_t intervals) {
    config cfg;

    cfg.grid_w = intervals + 1;
    cfg.grid_h = intervals + 1;
    cfg.rho = 0.5;
    cfg.gamma = 0.0;
    cfg.boundary = boundary_type::reflecting;

    constexpr double pi = std::numbers::pi;

    const double omega = pi * std::sqrt(2.0);
    const double dt = cfg.rho / static_cast<double>(intervals);

    cfg.initial = [](double x, double y) {
        return std::cos(std::numbers::pi * x) * std::cos(std::numbers::pi * y);
    };

    cfg.initial_prev = [omega, dt](double x, double y) {
        return std::cos(std::numbers::pi * x) * std::cos(std::numbers::pi * y) *
               std::cos(omega * dt);
    };

    field_data previous;
    field_data current;

    initialize_fields(cfg, previous, current);

    const std::size_t steps = intervals / 2;

    for (std::size_t step = 1; step <= steps; ++step) {
        serial_step(previous, current, cfg, step);
    }

    const double time = static_cast<double>(steps) * dt;

    double error_sum = 0.0;

    for (std::size_t y = 0; y < cfg.grid_h; ++y) {
        for (std::size_t x = 0; x < cfg.grid_w; ++x) {
            const double px = static_cast<double>(x) / intervals;

            const double py = static_cast<double>(y) / intervals;

            const double exact = std::cos(pi * px) * std::cos(pi * py) * std::cos(omega * time);

            const double difference = current[index_of(x, y, cfg.grid_w)] - exact;

            error_sum += difference * difference;
        }
    }

    return std::sqrt(error_sum / static_cast<double>(current.size()));
}

} // namespace

TEST(test_energy_conservation) {
    config cfg;

    cfg.grid_w = 8193;
    cfg.grid_h = 3;
    cfg.rho = 0.5;
    cfg.gamma = 0.0;
    cfg.boundary = boundary_type::reflecting;

    cfg.initial = [](double x, double) {
        const double distance = (x - 0.5) * 8192.0 / 650.0;

        return std::exp(-0.5 * distance * distance);
    };

    field_data previous;
    field_data current;

    initialize_fields(cfg, previous, current);

    const double initial_energy = calculate_energy(previous, current, cfg);

    require(initial_energy > 0.0, "Initial energy must be positive");

    double max_drift = 0.0;

    for (std::size_t step = 1; step <= 1000; ++step) {
        serial_step(previous, current, cfg, step);

        const double energy = calculate_energy(previous, current, cfg);

        require(std::isfinite(energy), "Energy is not finite");

        const double drift = std::abs(energy - initial_energy) / initial_energy;

        max_drift = std::max(max_drift, drift);
    }

    std::cout << "Maximum energy drift: " << max_drift << '\n';

    require(max_drift <= 1e-6, "Energy drift exceeds tolerance");
}

TEST(test_field_symmetry) {
    config cfg;

    cfg.grid_w = 65;
    cfg.grid_h = 65;
    cfg.rho = 0.5;
    cfg.gamma = 0.0;

    cfg.initial = [](double x, double y) {
        const double dx = x - 0.5;
        const double dy = y - 0.5;

        return std::exp(-40.0 * (dx * dx + dy * dy));
    };

    field_data previous;
    field_data current;

    initialize_fields(cfg, previous, current);

    for (std::size_t step = 1; step <= 100; ++step) {
        serial_step(previous, current, cfg, step);
    }

    double max_difference = 0.0;

    for (std::size_t y = 0; y < cfg.grid_h; ++y) {
        for (std::size_t x = 0; x < cfg.grid_w; ++x) {
            const auto k = index_of(x, y, cfg.grid_w);

            const auto horizontal = index_of(cfg.grid_w - 1 - x, y, cfg.grid_w);

            const auto vertical = index_of(x, cfg.grid_h - 1 - y, cfg.grid_w);

            max_difference = std::max(max_difference, std::abs(current[k] - current[horizontal]));

            max_difference = std::max(max_difference, std::abs(current[k] - current[vertical]));
        }
    }

    std::cout << "Maximum symmetry error: " << max_difference << '\n';

    require(max_difference <= 1e-12, "Field symmetry violated");
}

TEST(test_second_order_convergence) {
    const double coarse = convergence_error(32);
    const double fine = convergence_error(64);

    require(fine > 0.0, "Invalid fine grid error");

    const double ratio = coarse / fine;

    std::cout << "Coarse grid error: " << coarse << '\n';

    std::cout << "Fine grid error: " << fine << '\n';

    std::cout << "Convergence ratio: " << ratio << '\n';

    require(ratio > 3.5 && ratio < 4.5, "Expected second-order convergence");
}