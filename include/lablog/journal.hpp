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

struct journal_entry {
    std::string key;
    std::optional<std::string> value;
    std::uint64_t offset = 0;
};

enum class failure_mode { none, half_write, before_sync, after_sync };

class journal {
  public:
    explicit journal(const std::filesystem::path& path);

    std::string read_value(std::uint64_t offset) const;
    ~journal() noexcept;

    journal(const journal&) = delete;
    journal& operator=(const journal&) = delete;

    journal(journal&& other) noexcept;
    journal& operator=(journal&& other) noexcept;

    static bytes file_header();

    static bytes encode(std::string_view key, std::optional<std::string_view> value);

    void append(std::span<const std::uint8_t> data, failure_mode mode = failure_mode::none);

    void sync();
    std::vector<journal_entry> read_summary();

    std::uint64_t size() const;
    void reset();

    std::vector<journal_entry> recover(bool repair = true);

  private:
    int fd_ = -1;
    static std::uint32_t read_uint32(std::span<const std::uint8_t> data, std::size_t& offset);

    static std::string read_string(std::span<const std::uint8_t> data, std::size_t& offset);

    void read_all(std::span<std::uint8_t> buffer, std::uint64_t offset) const;

    void truncate_to(std::uint64_t offset);

    void validate_header() const;

    static void write_uint32(bytes& buffer, std::uint32_t value);

    static void write_string(bytes& buffer, std::string_view value);

    void write_all(std::span<const std::uint8_t> data);
};

} // namespace lablog