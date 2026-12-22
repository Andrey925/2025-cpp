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

    for (auto& entry : entries) {
        if (entry.value.has_value()) {
            data_.insert_or_assign(std::move(entry.key), std::move(*entry.value));
        } else {
            data_.erase(entry.key);
        }
    }
}

std::optional<value_t> logger::record(label_t label, value_t value) {
    auto previous = read(label);

    auto encoded = journal::encode(label, value);

    std::map<label_t, value_t> pending;

    pending.emplace(label, std::move(value));

    auto prepared = pending.extract(pending.begin());

    journal_.append(encoded);

    auto it = data_.find(label);

    if (it != data_.end()) {
        it->second.swap(prepared.mapped());
    } else {
        data_.insert(std::move(prepared));
    }

    return previous;
}

std::optional<value_t> logger::read(const label_t& label) const {
    auto it = data_.find(label);

    if (it == data_.end()) {
        return std::nullopt;
    }

    return it->second;
}

std::optional<value_t> logger::erase(const label_t& label) {
    auto it = data_.find(label);

    if (it == data_.end()) {
        return std::nullopt;
    }

    auto previous = it->second;

    auto encoded = journal::encode(label, std::nullopt);

    journal_.append(encoded);

    data_.erase(it);

    return previous;
}

std::size_t logger::size() const noexcept {
    return data_.size();
}

std::size_t logger::journal_size() const {
    return static_cast<std::size_t>(journal_.size());
}

} // namespace lablog