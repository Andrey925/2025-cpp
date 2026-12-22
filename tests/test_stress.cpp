#include "test_utils.hpp"

#include "wavebench/bench.hpp"

#include <cmath>
#include <iostream>
#include <numbers>

using namespace wavebench;
using namespace testing;

TEST(test_stress_512) {
    config cfg;

    cfg.grid_w = 512;
    cfg.grid_h = 512;

    cfg.threads = 8;
    cfg.regions = 32;

    cfg.rho = 0.5;
    cfg.gamma = 0.0;

    cfg.boundary = boundary_type::reflecting;

    cfg.decomposition = decomposition_type::blocks;

    cfg.initial = [](double x, double y) {
        return 0.1 * std::sin(std::numbers::pi * x) * std::sin(std::numbers::pi * y);
    };

    std::cout << "Starting stress test: "
              << "512x512, 8 threads, 2000 steps" << std::endl;

    bench simulation(cfg);

    simulation.run(2000);

    require(simulation.steps_done() == 2000, "Stress test step count mismatch");

    require(simulation.field().size() == 512 * 512, "Stress test field size mismatch");

    require(!simulation.running(), "Stress simulation remained active");

    for (const double value : simulation.field()) {
        require(std::isfinite(value), "Non-finite stress test result");
    }

    const auto stats = simulation.stats();

    require(stats.threads == 8, "Stress test thread count mismatch");

    require(stats.steps == 2000, "Stress test metrics mismatch");

    std::cout << "Stress test elapsed time: " << stats.elapsed_seconds << " seconds\n";

    std::cout << "Final maximum amplitude: " << stats.max_amplitude << '\n';
}