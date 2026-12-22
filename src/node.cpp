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

} // namespace jilog