#include "wavebench/bench.hpp"

#include <atomic>
#include <charconv>
#include <cmath>
#include <csignal>
#include <filesystem>
#include <iomanip>
#include <iostream>
#include <numbers>
#include <stdexcept>
#include <string>
#include <string_view>
#include <system_error>

namespace {

std::atomic<bool> interrupt_requested{false};

static_assert(std::atomic<bool>::is_always_lock_free);

void handle_interrupt(int) {
    interrupt_requested.store(true, std::memory_order_relaxed);
}

std::size_t parse_number(std::string_view text) {
    std::size_t value = 0;

    const auto result = std::from_chars(text.data(), text.data() + text.size(), value);

    if (result.ec != std::errc{} || result.ptr != text.data() + text.size()) {
        throw std::invalid_argument("Invalid number: " + std::string(text));
    }

    return value;
}

void print_help() {
    std::cout << "WaveBench - wave simulation\n\n"
              << "Usage: wavebench_demo [options]\n\n"
              << "Options:\n"
              << "  --width N       Grid width\n"
              << "  --height N      Grid height\n"
              << "  --steps N       Number of steps\n"
              << "  --threads N     Worker threads\n"
              << "  --regions N     Number of regions\n"
              << "  --period N      Snapshot period\n"
              << "  --output PATH   Snapshot directory\n"
              << "  --no-frames     Disable snapshots\n"
              << "  --help          Show help\n\n"
              << "Press Ctrl+C to stop the simulation.\n";
}

void print_config(const wavebench::config& cfg, std::size_t steps) {
    std::cout << "========================================\n"
              << "              WAVEBENCH\n"
              << "========================================\n"
              << "Variant:           7\n"
              << "Grid:              " << cfg.grid_w << " x " << cfg.grid_h << '\n'
              << "Threads:           " << cfg.threads << '\n'
              << "Regions:           " << cfg.regions << '\n'
              << "Boundary:          Reflecting\n"
              << "Decomposition:     Blocks\n"
              << "Courant number:    " << cfg.rho << '\n'
              << "Damping:           " << cfg.gamma << '\n'
              << "Maximum steps:     " << steps << '\n';

    if (cfg.snapshot_dir.has_value()) {
        std::cout << "Snapshot period:   " << cfg.snapshot_period << '\n'
                  << "Output directory:  " << cfg.snapshot_dir->string() << '\n';
    } else {
        std::cout << "Snapshots:         Disabled\n";
    }

    std::cout << "========================================\n\n";
}

void print_progress(std::size_t step, std::size_t total) {
    if (total == 0) {
        return;
    }

    constexpr int bar_width = 30;

    const double progress = static_cast<double>(step) / static_cast<double>(total);

    const int position = static_cast<int>(bar_width * progress);

    std::cout << "\r[";

    for (int i = 0; i < bar_width; ++i) {
        std::cout << (i < position ? '#' : '-');
    }

    std::cout << "] " << std::setw(3) << static_cast<int>(progress * 100.0) << "%  " << step << "/"
              << total << std::flush;
}

void print_results(const wavebench::bench::metrics& metrics, const wavebench::config& cfg) {
    std::cout << "\n\n"
              << "========================================\n"
              << "           SIMULATION RESULTS\n"
              << "========================================\n"
              << "Completed steps:   " << metrics.steps << '\n'
              << "Worker threads:    " << metrics.threads << '\n'
              << "Regions:           " << metrics.regions << '\n'
              << "Saved frames:      " << metrics.snapshots << '\n'
              << "Maximum amplitude: " << std::scientific << std::setprecision(8)
              << metrics.max_amplitude << '\n'
              << "Elapsed time:      " << std::fixed << std::setprecision(6)
              << metrics.elapsed_seconds << " s\n";

    if (metrics.elapsed_seconds > 0.0) {
        const double updates = static_cast<double>(cfg.grid_w) * static_cast<double>(cfg.grid_h) *
                               static_cast<double>(metrics.steps);

        const double performance = updates / metrics.elapsed_seconds / 1e6;

        std::cout << "Performance:       " << std::setprecision(3) << performance
                  << " million nodes/s\n";
    }

    std::cout << "========================================\n";
}

} // namespace

int main(int argc, char* argv[]) {
    try {
        wavebench::config cfg;

        cfg.grid_w = 256;
        cfg.grid_h = 256;

        cfg.rho = 0.5;
        cfg.gamma = 0.0;

        cfg.threads = 4;
        cfg.regions = 16;

        cfg.snapshot_period = 24;
        cfg.snapshot_dir = "frames";

        cfg.boundary = wavebench::boundary_type::reflecting;

        cfg.decomposition = wavebench::decomposition_type::blocks;

        cfg.stopping = wavebench::stop_mode::step_limit;

        std::size_t steps = 200;

        for (int i = 1; i < argc; ++i) {
            const std::string_view argument = argv[i];

            auto next_argument = [&]() -> std::string_view {
                if (i + 1 >= argc) {
                    throw std::invalid_argument("Missing value for " + std::string(argument));
                }

                return argv[++i];
            };

            if (argument == "--width") {
                cfg.grid_w = parse_number(next_argument());
            } else if (argument == "--height") {
                cfg.grid_h = parse_number(next_argument());
            } else if (argument == "--steps") {
                steps = parse_number(next_argument());
            } else if (argument == "--threads") {
                cfg.threads = parse_number(next_argument());
            } else if (argument == "--regions") {
                cfg.regions = parse_number(next_argument());
            } else if (argument == "--period") {
                cfg.snapshot_period = parse_number(next_argument());
            } else if (argument == "--output") {
                cfg.snapshot_dir = std::filesystem::path(next_argument());
            } else if (argument == "--no-frames") {
                cfg.snapshot_dir.reset();
            } else if (argument == "--help") {
                print_help();
                return 0;
            } else {
                throw std::invalid_argument("Unknown argument: " + std::string(argument));
            }
        }

        cfg.initial = [](double x, double y) {
            return 0.1 * std::sin(std::numbers::pi * x) * std::sin(std::numbers::pi * y);
        };

        wavebench::validate_config(cfg);

        if (std::signal(SIGINT, handle_interrupt) == SIG_ERR) {
            throw std::runtime_error("Cannot install interrupt handler");
        }

        wavebench::bench* active = nullptr;

        cfg.on_step = [&](std::size_t step) {
            if (step % 10 == 0 || step == steps) {
                print_progress(step, steps);
            }

            if (interrupt_requested.load(std::memory_order_relaxed)) {
                active->stop();
            }
        };

        wavebench::bench simulation(cfg);
        active = &simulation;

        print_config(cfg, steps);

        std::cout << "Simulation started.\n"
                  << "Press Ctrl+C to stop.\n\n";

        simulation.run(steps);

        if (simulation.steps_done() < steps) {
            std::cout << "\nSimulation stopped by user.\n";
        } else {
            std::cout << "\nSimulation completed.\n";
        }

        print_results(simulation.stats(), cfg);

        if (cfg.snapshot_dir.has_value()) {
            const auto final_file = *cfg.snapshot_dir / "final.bin";

            simulation.snapshot(final_file);

            std::cout << "Final frame: " << final_file.string() << '\n';
        }

        return 0;

    } catch (const wavebench::config_error& ex) {
        std::cerr << "Configuration error: " << ex.what() << '\n';
        return 2;

    } catch (const wavebench::numerics_error& ex) {
        std::cerr << "Numerical error: " << ex.what() << '\n';
        return 3;

    } catch (const std::exception& ex) {
        std::cerr << "Error: " << ex.what() << '\n';
        return 1;
    }
}