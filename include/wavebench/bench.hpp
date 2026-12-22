#pragma once

#include "wavebench/config.hpp"
#include "wavebench/error.hpp"
#include "wavebench/frame.hpp"

#include <atomic>
#include <cstddef>
#include <filesystem>
#include <mutex>
#include <vector>

namespace wavebench {

class bench {
  public:
    struct metrics {
        std::size_t steps = 0;
        std::size_t threads = 0;
        std::size_t regions = 0;
        std::size_t snapshots = 0;

        double elapsed_seconds = 0.0;
        double max_amplitude = 0.0;
    };

    explicit bench(config cfg);

    bench(const bench&) = delete;
    bench& operator=(const bench&) = delete;

    bench(bench&&) = delete;
    bench& operator=(bench&&) = delete;

    ~bench() = default;

    void run(std::size_t max_steps);

    void stop() noexcept;

    void snapshot(const std::filesystem::path& file) const;

    [[nodiscard]] const std::vector<double>& field() const;

    [[nodiscard]] std::size_t steps_done() const noexcept;

    [[nodiscard]] metrics stats() const;

    [[nodiscard]] bool running() const;

  private:
    void save_automatic_snapshot(std::size_t step);

    config cfg_;

    std::vector<double> previous_;
    std::vector<double> current_;

    std::atomic<std::size_t> completed_steps_{0};
    std::atomic<bool> stop_requested_{false};

    mutable std::mutex state_mutex_;

    bool running_ = false;
    bool failed_ = false;

    metrics metrics_;
};

} // namespace wavebench