#pragma once

#include <cstdlib>
#include <filesystem>
#include <stdexcept>
#include <string>

void check(bool condition, const std::string& message);

class temp_directory {
  public:
    temp_directory() {
        std::string pattern = "/tmp/lablog_test_XXXXXX";

        auto* result = ::mkdtemp(pattern.data());

        if (result == nullptr) {
            throw std::runtime_error("Cannot create temporary directory");
        }

        path_ = result;
    }

    ~temp_directory() {
        std::error_code ec;
        std::filesystem::remove_all(path_, ec);
    }

    temp_directory(const temp_directory&) = delete;
    temp_directory& operator=(const temp_directory&) = delete;

    const std::filesystem::path& path() const {
        return path_;
    }

  private:
    std::filesystem::path path_;
};
