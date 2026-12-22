#pragma once

#include <cstddef>
#include <filesystem>
#include <vector>

namespace wavebench {

struct frame {
    std::size_t width = 0;
    std::size_t height = 0;
    std::size_t step = 0;

    std::vector<double> data;
};

void write_frame(const std::filesystem::path& file, std::size_t width, std::size_t height,
                 std::size_t step, const std::vector<double>& data);

[[nodiscard]] frame read_frame(const std::filesystem::path& file);

[[nodiscard]] std::filesystem::path frame_filename(std::size_t step);

} // namespace wavebench