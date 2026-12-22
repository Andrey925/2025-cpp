#include <iterator>
#include <list>
#include <memory>
#include <utility>
#include <vector>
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

    failure_mode failure = failure_mode::none;
};

class logger {
  public:
    std::size_t memory_used() const noexcept;

    std::size_t cached_count() const noexcept;

    bool is_cached(const label_t& key) const;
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
    void summary();

    void compact();
    class iterator {
      public:
        using iterator_category = std::input_iterator_tag;
        using value_type = std::pair<label_t, std::optional<value_t>>;
        using difference_type = std::ptrdiff_t;
        using pointer = void;
        using reference = value_type;

        iterator() = default;

        iterator(const logger* owner, std::shared_ptr<const std::vector<label_t>> keys,
                 std::size_t index);

        value_type operator*() const;

        iterator& operator++();

        iterator operator++(int);

        bool operator==(const iterator& other) const;

      private:
        const logger* owner_ = nullptr;

        std::shared_ptr<const std::vector<label_t>> keys_;

        std::size_t index_ = 0;

        bool finished() const noexcept;
    };

    iterator begin() const;

    iterator end() const;

    std::vector<std::pair<label_t, value_t>> prefix(const label_t& prefix) const;

  private:
    std::filesystem::path directory_;
    config config_;
    std::size_t operations_ = 0;

    static constexpr std::size_t compact_threshold = 128;

    void check_compaction();
    journal journal_;

    struct location {
        std::uint64_t offset;
        bool from_summary;
    };

    std::map<label_t, location> data_;

    std::optional<journal> summary_file_;
    mutable std::map<label_t, value_t> cache_;
    mutable std::list<label_t> fifo_;

    mutable std::size_t memory_used_ = 0;

    void cache_insert(const label_t& key, const value_t& value) const;

    void cache_remove(const label_t& key) const;
    void restore();

    static std::filesystem::path prepare_directory(const std::filesystem::path& dir);
};

} // namespace lablog