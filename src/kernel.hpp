#pragma once

#include "wavebench/config.hpp"

#include <cstddef>
#include <vector>

namespace wavebench::detail {

using field_data = std::vector<double>;

[[nodiscard]] std::size_t index_of(std::size_t x, std::size_t y, std::size_t width) noexcept;

[[nodiscard]] bool is_boundary(std::size_t x, std::size_t y, const config& cfg) noexcept;

void initialize_fields(const config& cfg, field_data& previous, field_data& current);

[[nodiscard]] double compute_cell(const field_data& previous, const field_data& current,
                                  const config& cfg, std::size_t x, std::size_t y) noexcept;

void serial_step(field_data& previous, field_data& current, const config& cfg, std::size_t step);

[[nodiscard]] double max_amplitude(const field_data& field) noexcept;

} // namespace wavebench::detail