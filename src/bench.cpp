#include "wavebench/bench.hpp"

#include "kernel.hpp"
#include "parallel.hpp"
#include "regions.hpp"

#include <chrono>
#include <limits>
#include <utility>

namespace wavebench {

bench::bench(config cfg) : cfg_(std::move(cfg)) {
    detail::initialize_fields(cfg_, previous_, current_);

    metrics_.threads = cfg_.threads;
    metrics_.regions = cfg_.regions;

    metrics_.max_amplitude = detail::max_amplitude(current_);
}

void bench::run(std::size_t max_steps) {
    {
        std::lock_guard lock(state_mutex_);

        if (running_) {
            throw error("Simulation is already running");
        }

        if (failed_) {
            throw error("Simulation cannot resume after numerical failure");
        }

        if (max_steps > std::numeric_limits<std::size_t>::max() - completed_steps_.load()) {
            throw config_error("Step counter overflow");
        }

        stop_requested_.store(false);
        running_ = true;
    }

    const auto start = std::chrono::steady_clock::now();

    auto finish = [&](bool numerical_failure) {
        const auto end = std::chrono::steady_clock::now();

        const double elapsed = std::chrono::duration<double>(end - start).count();

        const double amplitude = detail::max_amplitude(current_);

        std::lock_guard lock(state_mutex_);

        metrics_.steps = completed_steps_.load();

        metrics_.elapsed_seconds += elapsed;
        metrics_.max_amplitude = amplitude;

        failed_ = numerical_failure;
        running_ = false;
    };

    try {
        const auto regions = detail::make_regions(cfg_);

        if (cfg_.snapshot_dir.has_value()) {
            std::error_code ec;

            std::filesystem::create_directories(*cfg_.snapshot_dir, ec);

            if (ec) {
                throw error("Cannot create snapshot directory: " + ec.message());
            }
        }

        const auto after_step = [this](std::size_t step) {
            if (cfg_.snapshot_dir.has_value() && step % cfg_.snapshot_period == 0) {
                save_automatic_snapshot(step);
            }

            if (cfg_.on_step) {
                cfg_.on_step(step);
            }
        };

        detail::run_parallel(cfg_, previous_, current_, regions, max_steps, completed_steps_,
                             stop_requested_, after_step);

    } catch (const numerics_error&) {
        finish(true);
        throw;
    } catch (...) {
        finish(false);
        throw;
    }

    finish(false);
}

void bench::stop() noexcept {
    stop_requested_.store(true);
}

void bench::snapshot(const std::filesystem::path& file) const {
    std::lock_guard lock(state_mutex_);

    if (running_) {
        throw error("Cannot save snapshot during simulation");
    }

    write_frame(file, cfg_.grid_w, cfg_.grid_h, completed_steps_.load(), current_);
}

const std::vector<double>& bench::field() const {
    std::lock_guard lock(state_mutex_);

    if (running_) {
        throw error("Cannot access field during simulation");
    }

    return current_;
}

std::size_t bench::steps_done() const noexcept {
    return completed_steps_.load();
}

bench::metrics bench::stats() const {
    std::lock_guard lock(state_mutex_);

    auto result = metrics_;

    result.steps = completed_steps_.load();

    return result;
}

bool bench::running() const {
    std::lock_guard lock(state_mutex_);

    return running_;
}

void bench::save_automatic_snapshot(std::size_t step) {
    if (!cfg_.snapshot_dir.has_value()) {
        throw error("Snapshot directory is not configured");
    }
    const auto file = *cfg_.snapshot_dir / frame_filename(step);

    write_frame(file, cfg_.grid_w, cfg_.grid_h, step, current_);

    std::lock_guard lock(state_mutex_);

    ++metrics_.snapshots;
}

} // namespace wavebench