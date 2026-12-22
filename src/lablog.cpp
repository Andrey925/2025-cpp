#include "lablog/lablog.hpp"

#include <cerrno>
#include <fcntl.h>
#include <system_error>
#include <unistd.h>
#include <utility>

namespace lablog {

std::filesystem::path logger::prepare_directory(const std::filesystem::path& dir) {
    std::error_code ec;

    std::filesystem::create_directories(dir, ec);

    if (ec) {
        throw io_error("Cannot create logger directory", ec.value());
    }

    return dir;
}

logger::logger(std::filesystem::path dir, config cfg)
    : directory_(prepare_directory(dir)), config_(cfg), journal_(directory_ / "journal.bin") {
    restore();
}

void logger::restore() {
    const auto path = directory_ / "summary.bin";

    std::error_code ec;
    const bool exists = std::filesystem::exists(path, ec);

    if (ec) {
        throw io_error("Cannot inspect summary", ec.value());
    }

    if (exists) {
        auto length = std::filesystem::file_size(path, ec);

        if (ec) {
            throw io_error("Cannot read summary size", ec.value());
        }

        if (length < 16) {
            throw corrupt_error("Incomplete summary header", 0);
        }

        summary_file_.emplace(path);

        auto entries = summary_file_->read_summary();

        for (const auto& entry : entries) {
            data_.insert_or_assign(entry.key, location{entry.offset, true});

            cache_insert(entry.key, *entry.value);
        }
    }

    auto entries = journal_.recover();

    for (const auto& entry : entries) {
        if (entry.value) {
            data_.insert_or_assign(entry.key, location{entry.offset, false});

            cache_insert(entry.key, *entry.value);
        } else {
            data_.erase(entry.key);
            cache_remove(entry.key);
        }
    }

    operations_ = entries.size();
}

std::optional<value_t> logger::record(label_t label, value_t value) {
    auto previous = read(label);

    auto encoded = journal::encode(label, value);

    const auto offset = journal_.size();

    std::map<label_t, location> pending;

    pending.emplace(label, location{offset, false});

    auto prepared = pending.extract(pending.begin());

    journal_.append(encoded, config_.failure);

    auto it = data_.find(label);

    if (it != data_.end()) {
        it->second = location{offset, false};
    } else {
        data_.insert(std::move(prepared));
    }

    cache_remove(label);

    try {
        cache_insert(label, value);
    } catch (const std::bad_alloc&) {
        // Значение сохранено в журнале.
    }

    ++operations_;
    check_compaction();

    return previous;
}
std::optional<value_t> logger::read(const label_t& label) const {
    auto cached = cache_.find(label);

    if (cached != cache_.end()) {
        return cached->second;
    }

    auto it = data_.find(label);

    if (it == data_.end()) {
        return std::nullopt;
    }

    const auto& loc = it->second;

    value_t value;

    if (loc.from_summary) {
        if (!summary_file_) {
            throw corrupt_error("Missing summary file", loc.offset);
        }

        value = summary_file_->read_value(loc.offset);
    } else {
        value = journal_.read_value(loc.offset);
    }

    cache_insert(label, value);

    return value;
}

std::optional<value_t> logger::erase(const label_t& label) {
    auto it = data_.find(label);

    if (it == data_.end()) {
        return std::nullopt;
    }

    auto previous = read(label);

    auto encoded = journal::encode(label, std::nullopt);

    journal_.append(encoded, config_.failure);

    cache_remove(label);
    data_.erase(it);

    ++operations_;
    check_compaction();

    return previous;
}

std::size_t logger::size() const noexcept {
    return data_.size();
}

std::size_t logger::journal_size() const {
    return static_cast<std::size_t>(journal_.size());
}

logger::iterator::iterator(const logger* owner, std::shared_ptr<const std::vector<label_t>> keys,
                           std::size_t index)
    : owner_(owner), keys_(std::move(keys)), index_(index) {}

bool logger::iterator::finished() const noexcept {
    return !keys_ || index_ >= keys_->size();
}

logger::iterator::value_type logger::iterator::operator*() const {
    if (finished() || owner_ == nullptr) {
        throw error("Invalid iterator access");
    }

    const auto& key = (*keys_)[index_];

    return {key, owner_->read(key)};
}

logger::iterator& logger::iterator::operator++() {
    if (!finished()) {
        ++index_;
    }

    return *this;
}

logger::iterator logger::iterator::operator++(int) {
    auto previous = *this;

    ++(*this);

    return previous;
}

bool logger::iterator::operator==(const iterator& other) const {
    if (owner_ != other.owner_) {
        return false;
    }

    if (finished() || other.finished()) {
        return finished() && other.finished();
    }

    return index_ == other.index_ && (keys_ == other.keys_ || *keys_ == *other.keys_);
}

logger::iterator logger::begin() const {
    auto keys = std::make_shared<std::vector<label_t>>();

    keys->reserve(data_.size());

    for (const auto& entry : data_) {
        keys->push_back(entry.first);
    }

    return iterator(this, keys, 0);
}

logger::iterator logger::end() const {
    return iterator(this, nullptr, 0);
}
std::vector<std::pair<label_t, value_t>> logger::prefix(const label_t& prefix) const {
    std::vector<std::pair<label_t, value_t>> result;

    auto it = data_.lower_bound(prefix);

    while (it != data_.end() && it->first.starts_with(prefix)) {

        auto value = read(it->first);

        if (value) {
            result.emplace_back(it->first, std::move(*value));
        }

        ++it;
    }

    return result;
}
void logger::cache_remove(const label_t& key) const {
    auto it = cache_.find(key);

    if (it == cache_.end()) {
        return;
    }

    memory_used_ -= it->first.size() + it->second.size();

    fifo_.remove(key);
    cache_.erase(it);
}

void logger::cache_insert(const label_t& key, const value_t& value) const {
    cache_remove(key);

    if (config_.ram_limit == 0 || key.size() > config_.ram_limit ||
        value.size() > config_.ram_limit - key.size()) {
        return;
    }

    const auto required = key.size() + value.size();

    while (!fifo_.empty() && required > config_.ram_limit - memory_used_) {
        auto oldest = fifo_.front();

        cache_remove(oldest);
    }

    fifo_.push_back(key);

    try {
        cache_.emplace(key, value);
    } catch (...) {
        fifo_.pop_back();
        throw;
    }

    memory_used_ += required;
}

std::size_t logger::memory_used() const noexcept {
    return memory_used_;
}

std::size_t logger::cached_count() const noexcept {
    return cache_.size();
}

bool logger::is_cached(const label_t& key) const {
    return cache_.contains(key);
}
void logger::summary() {
    const auto temp_path = directory_ / "summary.tmp";
    const auto final_path = directory_ / "summary.bin";

    std::error_code ec;

    std::filesystem::remove(temp_path, ec);

    if (ec) {
        throw io_error("Cannot remove temporary summary", ec.value());
    }

    journal temporary(temp_path);

    std::map<label_t, location> new_index;

    for (const auto& [key, loc] : data_) {
        auto value = read(key);

        if (!value) {
            throw error("Missing value during summary");
        }

        auto encoded = journal::encode(key, *value);

        const auto offset = temporary.size();

        temporary.append(encoded);

        new_index.emplace(key, location{offset, true});
    }

    temporary.sync();

    std::filesystem::rename(temp_path, final_path, ec);

    if (ec) {
        throw io_error("Cannot publish summary", ec.value());
    }

    summary_file_ = std::move(temporary);
    data_.swap(new_index);

    int dir_fd = ::open(directory_.c_str(), O_RDONLY | O_DIRECTORY | O_CLOEXEC);

    if (dir_fd < 0) {
        throw io_error("Cannot open database directory", errno);
    }

    int result;

    do {
        result = ::fsync(dir_fd);
    } while (result < 0 && errno == EINTR);

    const int saved_errno = errno;

    ::close(dir_fd);

    if (result < 0) {
        throw io_error("Cannot sync database directory", saved_errno);
    }

    journal_.reset();

    operations_ = 0;
}

void logger::compact() {
    summary();
}

void logger::check_compaction() {
    if (operations_ >= compact_threshold) {
        try {
            compact();
        } catch (const io_error&) {
            // Мутация уже записана в журнал.
            // Повторная попытка при следующей операции.
        }
    }
}
} // namespace lablog