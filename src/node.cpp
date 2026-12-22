#include "jilog/node.hpp"

#include <cmath>
#include <utility>

namespace jilog {

node::node(bool value) : data_(value) {}

node::node(double value) : data_(value) {
    if (!std::isfinite(value)) {
        throw type_error("Number must be finite");
    }
}

node::node(std::string value) : data_(std::move(value)) {}

node::node(const char* value) : node(std::string(value)) {}

node::node(list_type values) : data_(std::move(values)) {}

node node::make_table() {
    node result;
    result.data_ = table_data{};
    return result;
}

node::node(node&& other) noexcept : data_(std::move(other.data_)) {
    other.data_ = std::monostate{};
}

node& node::operator=(node&& other) noexcept {
    if (this != &other) {
        data_ = std::move(other.data_);
        other.data_ = std::monostate{};
    }
    return *this;
}

node::kind node::get_kind() const noexcept {
    return static_cast<kind>(data_.index());
}

bool node::as_flag() const {
    if (get_kind() != kind::flag) {
        throw type_error("Expected flag");
    }
    return std::get<bool>(data_);
}

double node::as_number() const {
    if (get_kind() != kind::number) {
        throw type_error("Expected number");
    }
    return std::get<double>(data_);
}

const std::string& node::as_text() const {
    if (get_kind() != kind::text) {
        throw type_error("Expected text");
    }
    return std::get<std::string>(data_);
}

std::size_t node::size() const {
    if (get_kind() == kind::list) {
        return std::get<list_type>(data_).size();
    }

    if (get_kind() == kind::table) {
        return std::get<table_data>(data_).keys.size();
    }

    throw type_error("Expected list or table");
}
void node::append(node value) {
    if (get_kind() != kind::list) {
        throw type_error("Expected list");
    }

    std::get<list_type>(data_).push_back(std::move(value));
}

node& node::operator[](std::size_t index) {
    if (get_kind() != kind::list) {
        throw type_error("Expected list");
    }

    auto& list = std::get<list_type>(data_);

    if (index >= list.size()) {
        throw type_error("Index out of range");
    }

    return list[index];
}

const node& node::operator[](std::size_t index) const {
    if (get_kind() != kind::list) {
        throw type_error("Expected list");
    }

    const auto& list = std::get<list_type>(data_);

    if (index >= list.size()) {
        throw type_error("Index out of range");
    }

    return list[index];
}
void node::insert(std::string key, node value) {
    if (get_kind() != kind::table) {
        throw type_error("Expected table");
    }

    auto& table = std::get<table_data>(data_);

    if (table.index.contains(key)) {
        throw type_error("Duplicate key");
    }

    const auto index = table.keys.size();

    table.keys.push_back(std::move(key));

    try {
        table.values.push_back(std::move(value));

        try {
            table.index.emplace(table.keys.back(), index);
        } catch (...) {
            table.values.pop_back();
            throw;
        }
    } catch (...) {
        table.keys.pop_back();
        throw;
    }
}

bool node::contains(const std::string& key) const {
    if (get_kind() != kind::table) {
        throw type_error("Expected table");
    }

    return std::get<table_data>(data_).index.contains(key);
}

const std::string& node::key_at(std::size_t index) const {
    if (get_kind() != kind::table) {
        throw type_error("Expected table");
    }

    const auto& table = std::get<table_data>(data_);

    if (index >= table.keys.size()) {
        throw type_error("Index out of range");
    }

    return table.keys[index];
}

node& node::operator[](const std::string& key) {
    if (get_kind() != kind::table) {
        throw type_error("Expected table");
    }

    auto& table = std::get<table_data>(data_);
    const auto it = table.index.find(key);

    if (it == table.index.end()) {
        throw type_error("Key not found");
    }

    return table.values[it->second];
}

const node& node::operator[](const std::string& key) const {
    if (get_kind() != kind::table) {
        throw type_error("Expected table");
    }

    const auto& table = std::get<table_data>(data_);
    const auto it = table.index.find(key);

    if (it == table.index.end()) {
        throw type_error("Key not found");
    }

    return table.values[it->second];
}
bool node::operator==(const node& other) const {
    if (get_kind() != other.get_kind()) {
        return false;
    }

    switch (get_kind()) {
    case kind::blank:
        return true;

    case kind::flag:
        return as_flag() == other.as_flag();

    case kind::number:
        return as_number() == other.as_number();

    case kind::text:
        return as_text() == other.as_text();

    case kind::list:
        return std::get<list_type>(data_) == std::get<list_type>(other.data_);

    case kind::table: {
        const auto& left = std::get<table_data>(data_);
        const auto& right = std::get<table_data>(other.data_);

        return left.keys == right.keys && left.values == right.values;
    }
    }

    return false;
}
} // namespace jilog