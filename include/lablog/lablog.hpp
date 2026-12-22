#pragma once

#include "lablog/journal.hpp"

#include <cstddef>
#include <filesystem>
#include <map>
#include <optional>
#include <string>

namespace lablog {

using label_t = std::string;
using value_t = std::string;

struct config {
    std::size_t ram_limit = 1024 * 1024;
};

class logger {
  public:
    explicit logger(std::filesystem::path dir, config cfg = {});

    logger(const logger&) = delete;
    logger& operator=(const logger&) = delete;

    logger(logger&&) noexcept = default;
    logger& operator=(logger&&) noexcept = default;

    ~logger() = default;

    std::optional<value_t> record(label_t label, value_t value);

    std::optional<value_t> read(const label_t& label) const;

    std::optional<value_t> erase(const label_t& label);

    std::size_t size() const noexcept;

    std::size_t journal_size() const;

  private:
    std::filesystem::path directory_;
    config config_;
    journal journal_;

    std::map<label_t, value_t> data_;

    void restore();

    static std::filesystem::path prepare_directory(const std::filesystem::path& dir);
};

} // namespace lablog