#include "lablog/journal.hpp"
#include "lablog/checksum.hpp"

#include <cerrno>
#include <fcntl.h>
#include <limits>
#include <sys/stat.h>
#include <unistd.h>
#include <utility>

namespace lablog {

void journal::write_uint32(bytes& buffer, std::uint32_t value) {
    for (unsigned i = 0; i < 4; ++i) {
        buffer.push_back(static_cast<std::uint8_t>(value >> (8U * i)));
    }
}

void journal::write_string(bytes& buffer, std::string_view value) {
    if (value.size() > std::numeric_limits<std::uint32_t>::max()) {
        throw error("String is too large");
    }

    write_uint32(buffer, static_cast<std::uint32_t>(value.size()));

    if (!value.empty()) {
        buffer.insert(buffer.end(), value.begin(), value.end());
    }
}

bytes journal::file_header() {
    bytes header = {'L', 'A', 'B', 'L'};

    write_uint32(header, 1);

    header.resize(16, 0);

    return header;
}

bytes journal::encode(std::string_view key, std::optional<std::string_view> value) {
    constexpr auto max_size = std::numeric_limits<std::uint32_t>::max();

    const std::size_t overhead = value ? 9 : 5;

    if (key.size() > max_size - overhead ||
        (value && value->size() > max_size - overhead - key.size())) {
        throw error("Payload is too large");
    }

    bytes payload;

    payload.push_back(value ? 0x01 : 0x02);

    write_string(payload, key);

    if (value) {
        write_string(payload, *value);
    }

    bytes result;

    write_uint32(result, static_cast<std::uint32_t>(payload.size()));

    write_uint32(result, fletcher32(payload));

    result.insert(result.end(), payload.begin(), payload.end());

    while (result.size() % 8 != 0) {
        result.push_back(0);
    }

    return result;
}

journal::journal(const std::filesystem::path& path) {
    fd_ = ::open(path.c_str(), O_RDWR | O_CREAT | O_APPEND | O_CLOEXEC, 0644);

    if (fd_ < 0) {
        throw io_error("Cannot open journal", errno);
    }

    try {
        struct stat info{};

        if (::fstat(fd_, &info) < 0) {
            throw io_error("Cannot inspect journal", errno);
        }

        if (info.st_size == 0) {
            auto header = file_header();
            write_all(header);
            sync();
        }
    } catch (...) {
        ::close(fd_);
        fd_ = -1;
        throw;
    }
}

journal::~journal() noexcept {
    if (fd_ >= 0) {
        ::close(fd_);
    }
}

journal::journal(journal&& other) noexcept : fd_(std::exchange(other.fd_, -1)) {}

journal& journal::operator=(journal&& other) noexcept {
    if (this != &other) {
        if (fd_ >= 0) {
            ::close(fd_);
        }

        fd_ = std::exchange(other.fd_, -1);
    }

    return *this;
}

void journal::write_all(std::span<const std::uint8_t> data) {
    while (!data.empty()) {
        auto written = ::write(fd_, data.data(), data.size());

        if (written < 0) {
            if (errno == EINTR) {
                continue;
            }

            throw io_error("Cannot write journal", errno);
        }

        if (written == 0) {
            throw io_error("Incomplete write", EIO);
        }

        data = data.subspan(static_cast<std::size_t>(written));
    }
}

void journal::sync() {
    while (::fsync(fd_) < 0) {
        if (errno == EINTR) {
            continue;
        }

        throw io_error("Cannot sync journal", errno);
    }
}

void journal::append(std::span<const std::uint8_t> data) {
    write_all(data);
    sync();
}
} // namespace lablog