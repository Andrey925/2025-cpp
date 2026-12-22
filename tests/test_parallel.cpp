#include "kernel.hpp"
#include "oracle.hpp"
#include "parallel.hpp"
#include "regions.hpp"
#include "test_timeout.hpp"
#include "test_utils.hpp"

#include "wavebench/config.hpp"

#include <atomic>
#include <cmath>
#include <numbers>

using namespace wavebench;
using namespace wavebench::detail;
using namespace testing;

namespace {

config parallel_config() {
    config cfg;

    cfg.grid_w = 256;
    cfg.grid_h = 256;
    cfg.rho = 0.5;
    cfg.gamma = 0.0;

    cfg.boundary = boundary_type::reflecting;
    cfg.decomposition = decomposition_type::blocks;

    cfg.initial = [](double x, double y) {
        return 0.1 * std::sin(std::numbers::pi * x) * std::sin(std::numbers::pi * y);
    };

    return cfg;
}

field_data execute_parallel(const config& cfg, std::size_t steps) {

    field_data previous;
    field_data current;

    initialize_fields(cfg, previous, current);

    const auto regions = make_regions(cfg);

    std::atomic<std::size_t> completed{0};
    std::atomic<bool> stop{false};

    run_parallel(cfg, previous, current, regions, steps, completed, stop, {});

    require(completed.load() == steps, "Incorrect completed step count");

    return current;
}

} // namespace

TEST(test_parallel_bitwise_determinism) {
    auto cfg = parallel_config();

    const auto expected = oracle::simulate(cfg, 200);

    for (const std::size_t count : {1, 2, 4, 8}) {
        cfg.threads = count;
        cfg.regions = 16;

        const auto actual = execute_parallel(cfg, 200);

        require(oracle::bitwise_equal(actual, expected), "Parallel result differs from oracle");
    }
}

TEST(test_parallel_single_thread) {
    auto cfg = parallel_config();

    cfg.grid_w = 32;
    cfg.grid_h = 24;
    cfg.threads = 1;
    cfg.regions = 1;

    const auto actual = execute_parallel(cfg, 50);
    const auto expected = oracle::simulate(cfg, 50);

    require(oracle::bitwise_equal(actual, expected), "Single thread result is incorrect");
}

TEST(test_more_threads_than_regions) {
    timeout_guard guard;
    auto cfg = parallel_config();

    cfg.grid_w = 32;
    cfg.grid_h = 24;
    cfg.threads = 8;
    cfg.regions = 2;

    const auto actual = execute_parallel(cfg, 100);
    const auto expected = oracle::simulate(cfg, 100);

    require(oracle::bitwise_equal(actual, expected), "More threads than regions failed");
}

TEST(test_more_regions_than_threads) {
    timeout_guard guard;
    auto cfg = parallel_config();

    cfg.grid_w = 37;
    cfg.grid_h = 29;
    cfg.threads = 2;
    cfg.regions = 23;

    const auto actual = execute_parallel(cfg, 100);
    const auto expected = oracle::simulate(cfg, 100);

    require(oracle::bitwise_equal(actual, expected), "More regions than threads failed");
}

TEST(test_parallel_stripes) {
    auto cfg = parallel_config();

    cfg.grid_w = 45;
    cfg.grid_h = 31;
    cfg.threads = 4;
    cfg.regions = 7;

    cfg.decomposition = decomposition_type::stripes;

    const auto actual = execute_parallel(cfg, 60);
    const auto expected = oracle::simulate(cfg, 60);

    require(oracle::bitwise_equal(actual, expected), "Parallel stripes failed");
}

TEST(test_parallel_zero_steps) {
    auto cfg = parallel_config();

    cfg.grid_w = 16;
    cfg.grid_h = 12;

    const auto actual = execute_parallel(cfg, 0);
    const auto expected = oracle::simulate(cfg, 0);

    require(oracle::bitwise_equal(actual, expected), "Zero steps changed the field");
}

TEST(test_parallel_all_boundaries) {
    auto cfg = parallel_config();

    cfg.grid_w = 33;
    cfg.grid_h = 27;
    cfg.threads = 4;
    cfg.regions = 9;

    for (const auto boundary :
         {boundary_type::fixed, boundary_type::reflecting, boundary_type::periodic}) {
        cfg.boundary = boundary;

        const auto actual = execute_parallel(cfg, 50);
        const auto expected = oracle::simulate(cfg, 50);

        require(oracle::bitwise_equal(actual, expected), "Parallel boundary test failed");
    }
}

TEST(test_parallel_damping) {
    auto cfg = parallel_config();

    cfg.grid_w = 48;
    cfg.grid_h = 36;
    cfg.gamma = 0.2;
    cfg.threads = 4;
    cfg.regions = 12;

    const auto actual = execute_parallel(cfg, 100);
    const auto expected = oracle::simulate(cfg, 100);

    require(oracle::bitwise_equal(actual, expected), "Parallel damping failed");
}