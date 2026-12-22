#include "wavebench/frame.hpp"

#include "wavebench/error.hpp"

#include <array>
#include <bit>
#include <cstdint>
#include <fstream>
#include <iomanip>
#include <limits>
#include <sstream>

namespace wavebench {

namespace {

constexpr std::array<char, 4> magic{'W', 'B', 'C', 'H'};

constexpr std::uint32_t version = 1;

static_assert(sizeof(double) == 8);
static_assert(std::numeric_limits<double>::is_iec559);

void write_u32(std::ostream& output, std::uint32_t value) {
    for (unsigned i = 0; i < 4; ++i) {
        output.put(static_cast<char>((value >> (8U * i)) & 0xFFU));
    }
}

void write_u64(std::ostream& output, std::uint64_t value) {
    for (unsigned i = 0; i < 8; ++i) {
        output.put(static_cast<char>((value >> (8U * i)) & 0xFFU));
    }
}

std::uint32_t read_u32(std::istream& input) {
    std::uint32_t value = 0;

    for (unsigned i = 0; i < 4; ++i) {
        const int byte = input.get();

        if (byte == std::char_traits<char>::eof()) {
            throw error("Unexpected end of frame");
        }

        value |= static_cast<std::uint32_t>(byte) << (8U * i);
    }

    return value;
}

std::uint64_t read_u64(std::istream& input) {
    std::uint64_t value = 0;

    for (unsigned i = 0; i < 8; ++i) {
        const int byte = input.get();

        if (byte == std::char_traits<char>::eof()) {
            throw error("Unexpected end of frame");
        }

        value |= static_cast<std::uint64_t>(byte) << (8U * i);
    }

    return value;
}

} // namespace

void write_frame(const std::filesystem::path& file, std::size_t width, std::size_t height,
                 std::size_t step, const std::vector<double>& data) {
    constexpr auto limit = std::numeric_limits<std::uint32_t>::max();

    if (width == 0 || height == 0 || width > limit || height > limit || step > limit) {
        throw error("Invalid frame parameters");
    }

    if (width > data.max_size() / height || width * height != data.size()) {
        throw error("Invalid frame data size");
    }

    std::ofstream output(file, std::ios::binary | std::ios::trunc);

    if (!output) {
        throw error("Cannot open frame for writing: " + file.string());
    }

    output.write(magic.data(), 4);

    write_u32(output, version);

    write_u32(output, static_cast<std::uint32_t>(width));

    write_u32(output, static_cast<std::uint32_t>(height));

    write_u32(output, static_cast<std::uint32_t>(step));

    for (const double value : data) {
        write_u64(output, std::bit_cast<std::uint64_t>(value));
    }

    output.close();

    if (!output) {
        throw error("Failed to write frame");
    }
}

frame read_frame(const std::filesystem::path& file) {
    std::ifstream input(file, std::ios::binary);

    if (!input) {
        throw error("Cannot open frame for reading: " + file.string());
    }

    std::array<char, 4> header{};

    input.read(header.data(), 4);

    if (!input || header != magic) {
        throw error("Invalid frame magic");
    }

    const auto file_version = read_u32(input);

    if (file_version != version) {
        throw error("Unsupported frame version");
    }

    frame result;

    result.width = read_u32(input);
    result.height = read_u32(input);
    result.step = read_u32(input);

    if (result.width == 0 || result.height == 0) {
        throw error("Invalid frame dimensions");
    }

    if (result.width > result.data.max_size() / result.height) {
        throw error("Frame size overflow");
    }

    const auto count = result.width * result.height;

    std::error_code ec;

    const auto file_size = std::filesystem::file_size(file, ec);

    if (ec || file_size < 20 || (file_size - 20) % 8 != 0 || (file_size - 20) / 8 != count) {
        throw error("Incorrect frame file size");
    }

    result.data.resize(count);

    for (double& value : result.data) {
        value = std::bit_cast<double>(read_u64(input));
    }

    return result;
}

std::filesystem::path frame_filename(std::size_t step) {
    std::ostringstream output;

    output << "frame_" << std::setfill('0') << std::setw(4) << step << ".bin";

    return output.str();
}

} // namespace wavebench