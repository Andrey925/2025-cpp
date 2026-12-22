#include "lablog/lablog.hpp"

#include <system_error>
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
    auto entries = journal_.recover();

    for (const auto& entry : entries) {
        if (entry.value.has_value()) {
            data_.insert_or_assign(entry.key, entry.offset);

            cache_insert(entry.key, *entry.value);
        } else {
            data_.erase(entry.key);
            cache_remove(entry.key);
        }
    }
}

std::optional<value_t> logger::record(label_t label, value_t value) {
    auto previous = read(label);

    auto encoded = journal::encode(label, value);

    const auto offset = journal_.size();

    std::map<label_t, std::uint64_t> pending;

    pending.emplace(label, offset);

    auto prepared = pending.extract(pending.begin());

    journal_.append(encoded);

    auto it = data_.find(label);

    if (it != data_.end()) {
        it->second = offset;
    } else {
        data_.insert(std::move(prepared));
    }

    cache_remove(label);

    try {
        cache_insert(label, value);
    } catch (const std::bad_alloc&) {
        // Значение уже сохранено на диске.
    }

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

    auto value = journal_.read_value(it->second);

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

    journal_.append(encoded);

    cache_remove(label);
    data_.erase(it);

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
} // namespace lablog