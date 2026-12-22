#pragma once

#include "kernel.hpp"
#include "regions.hpp"

#include "wavebench/config.hpp"

#include <atomic>
#include <cstddef>
#include <functional>
#include <vector>

namespace wavebench::detail {

using step_callback = std::function<void(std::size_t)>;

void run_parallel(const config& cfg, field_data& previous, field_data& current,
                  const std::vector<region>& regions, std::size_t max_steps,
                  std::atomic<std::size_t>& completed_steps,
                  const std::atomic<bool>& stop_requested, const step_callback& after_step);

} // namespace wavebench::detail