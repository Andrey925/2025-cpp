#pragma once

#include <cstdint>
#include <stdexcept>
#include <string>
#include <system_error>

namespace lablog {

class error : public std::runtime_error {
  public:
    using std::runtime_error::runtime_error;
};

class io_error : public error {
  public:
    io_error(const std::string& message, int code)
        : error(message + ": " + std::generic_category().message(code)), code_(code) {}

    int code() const noexcept {
        return code_;
    }

  private:
    int code_;
};

class corrupt_error : public error {
  public:
    corrupt_error(const std::string& message, std::uint64_t offset)
        : error(message), offset_(offset) {}

    std::uint64_t offset() const noexcept {
        return offset_;
    }

  private:
    std::uint64_t offset_;
};

class unknown_version : public corrupt_error {
  public:
    using corrupt_error::corrupt_error;
};

} // namespace lablog