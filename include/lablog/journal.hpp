#pragma once

#include "lablog/error.hpp"

#include <cstdint>
#include <filesystem>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <vector>

namespace lablog {

using bytes = std::vector<std::uint8_t>;

class journal {
  public:
    explicit journal(const std::filesystem::path& path);

    ~journal() noexcept;

    journal(const journal&) = delete;
    journal& operator=(const journal&) = delete;

    journal(journal&& other) noexcept;
    journal& operator=(journal&& other) noexcept;

    static bytes file_header();

    static bytes encode(std::string_view key, std::optional<std::string_view> value);

    void append(std::span<const std::uint8_t> data);

    void sync();

  private:
    int fd_ = -1;

    static void write_uint32(bytes& buffer, std::uint32_t value);

    static void write_string(bytes& buffer, std::string_view value);

    void write_all(std::span<const std::uint8_t> data);
};

} // namespace lablog