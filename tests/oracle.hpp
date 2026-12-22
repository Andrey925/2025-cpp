#pragma once

#include "wavebench/config.hpp"

#include <cstddef>
#include <vector>

namespace oracle {

using field = std::vector<double>;

[[nodiscard]] field simulate(const wavebench::config& cfg, std::size_t steps);

[[nodiscard]] bool bitwise_equal(const field& first, const field& second);

} // namespace oracle