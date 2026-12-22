#include "lablog/checksum.hpp"

namespace lablog {

std::uint32_t fletcher32(std::span<const std::uint8_t> data) noexcept {
    std::uint32_t sum1 = 0;
    std::uint32_t sum2 = 0;

    constexpr std::uint32_t modulus = 65535U;

    while (!data.empty()) {
        std::uint32_t word = static_cast<std::uint32_t>(data.front()) << 8U;

        data = data.subspan(1);

        if (!data.empty()) {
            word |= data.front();
            data = data.subspan(1);
        }

        sum1 = (sum1 + word) % modulus;
        sum2 = (sum2 + sum1) % modulus;
    }

    return (sum2 << 16U) | sum1;
}

} // namespace lablog