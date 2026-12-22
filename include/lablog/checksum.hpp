#pragma once

#include <cstdint>
#include <span>

namespace lablog {

std::uint32_t fletcher32(std::span<const std::uint8_t> data) noexcept;

} // namespace lablog