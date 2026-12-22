#include "parallel.hpp"

#include "wavebench/error.hpp"

#include <algorithm>
#include <atomic>
#include <barrier>
#include <cmath>
#include <cstddef>
#include <latch>
#include <limits>
#include <optional>
#include <thread>
#include <vector>

namespace wavebench::detail {

namespace {

struct failure_info {
    std::size_t region_id;
    std::size_t step;
    std::size_t x;
    std::size_t y;
};

struct worker_result {
    double amplitude = 0.0;
    std::optional<failure_info> failure;
};

void process_region(const region& area, const config& cfg, field_data& previous,
                    const field_data& current, std::size_t step, worker_result& result) noexcept {

    for (std::size_t y = area.y_begin; y < area.y_end; ++y) {
        for (std::size_t x = area.x_begin; x < area.x_end; ++x) {

            const auto index = index_of(x, y, cfg.grid_w);

            double value = compute_cell(previous, current, cfg, x, y);

            if (cfg.inject_failure.has_value()) {
                const auto& injection = *cfg.inject_failure;

                if (injection.step == step && injection.x == x && injection.y == y) {
                    value = std::numeric_limits<double>::quiet_NaN();
                }
            }

            if (!std::isfinite(value)) {
                if (!result.failure.has_value()) {
                    result.failure = failure_info{area.id, step, x, y};
                }

                continue;
            }

            previous[index] = value;

            result.amplitude = std::max(result.amplitude, std::abs(value));
        }
    }
}

} // namespace

void run_parallel(const config& cfg, field_data& previous, field_data& current,
                  const std::vector<region>& regions, std::size_t max_steps,
                  std::atomic<std::size_t>& completed_steps,
                  const std::atomic<bool>& stop_requested, const step_callback& after_step) {

    if (max_steps == 0) {
        return;
    }

    const std::size_t worker_count = cfg.threads;

    if (worker_count == 0 || regions.empty()) {
        throw config_error("Invalid parallel configuration");
    }

    if (worker_count >= static_cast<std::size_t>(std::barrier<>::max())) {
        throw config_error("Too many threads");
    }

    const auto participants = static_cast<std::ptrdiff_t>(worker_count + 1);

    std::barrier<> start_barrier(participants);
    std::barrier<> finish_barrier(participants);

    std::latch startup(1);
    std::atomic<bool> startup_failed{false};

    std::atomic<bool> shutdown{false};

    std::vector<worker_result> results(worker_count);

    std::vector<std::jthread> workers;
    workers.reserve(worker_count);

    std::size_t active_step = 0;

    auto worker = [&](std::size_t worker_id) {
        startup.wait();

        if (startup_failed.load()) {
            return;
        }

        while (true) {
            start_barrier.arrive_and_wait();

            if (shutdown.load()) {
                return;
            }

            auto& result = results[worker_id];

            result.amplitude = 0.0;
            result.failure.reset();

            for (std::size_t i = worker_id; i < regions.size(); i += worker_count) {
                process_region(regions[i], cfg, previous, current, active_step, result);
            }

            finish_barrier.arrive_and_wait();
        }
    };

    try {
        for (std::size_t i = 0; i < worker_count; ++i) {
            workers.emplace_back(worker, i);
        }
    } catch (...) {
        startup_failed.store(true);
        startup.count_down();
        workers.clear();
        throw;
    }

    startup.count_down();

    auto stop_workers = [&]() {
        shutdown.store(true);
        start_barrier.arrive_and_wait();
        workers.clear();
    };

    try {
        for (std::size_t iteration = 0; iteration < max_steps; ++iteration) {

            if (stop_requested.load()) {
                break;
            }

            active_step = completed_steps.load() + 1;

            start_barrier.arrive_and_wait();

            finish_barrier.arrive_and_wait();

            double amplitude = 0.0;

            std::optional<failure_info> failure;

            for (const auto& result : results) {
                amplitude = std::max(amplitude, result.amplitude);

                if (result.failure.has_value()) {
                    if (!failure.has_value() || result.failure->region_id < failure->region_id) {
                        failure = result.failure;
                    }
                }
            }

            if (failure.has_value()) {
                throw numerics_error(failure->region_id, failure->step, failure->x, failure->y);
            }

            previous.swap(current);

            completed_steps.store(active_step);

            if (after_step) {
                after_step(active_step);
            }

            if (stop_requested.load()) {
                break;
            }

            if (cfg.stopping == stop_mode::amplitude && amplitude < cfg.eps_amp) {
                break;
            }
        }
    } catch (...) {
        stop_workers();
        throw;
    }

    stop_workers();
}

} // namespace wavebench::detail