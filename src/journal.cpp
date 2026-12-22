#include "lablog/journal.hpp"
#include "lablog/checksum.hpp"

#include <algorithm>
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
        } else {
            validate_header();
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

void journal::append(std::span<const std::uint8_t> data, failure_mode mode) {
    const auto previous_size = size();

    try {
        if (mode == failure_mode::half_write) {
            write_all(data.first(data.size() / 2));

            throw io_error("Injected failure during write", EIO);
        }

        write_all(data);

        if (mode == failure_mode::before_sync) {
            throw io_error("Injected failure before fsync", EIO);
        }

        sync();

        if (mode == failure_mode::after_sync) {
            throw io_error("Injected failure after fsync", EIO);
        }
    } catch (const io_error&) {
        truncate_to(previous_size);
        throw;
    }
}

std::uint32_t journal::read_uint32(std::span<const std::uint8_t> data, std::size_t& offset) {
    if (offset > data.size() || data.size() - offset < 4) {
        throw corrupt_error("Invalid uint32 field", offset);
    }

    std::uint32_t result = 0;

    for (unsigned i = 0; i < 4; ++i) {
        result |= static_cast<std::uint32_t>(data[offset++]) << (8U * i);
    }

    return result;
}

std::string journal::read_string(std::span<const std::uint8_t> data, std::size_t& offset) {
    auto length = read_uint32(data, offset);

    if (length > data.size() - offset) {
        throw corrupt_error("Invalid string length", offset);
    }

    std::string result(reinterpret_cast<const char*>(data.data() + offset), length);

    offset += length;

    return result;
}

std::uint64_t journal::size() const {
    struct stat info{};

    if (::fstat(fd_, &info) < 0) {
        throw io_error("Cannot get journal size", errno);
    }

    return static_cast<std::uint64_t>(info.st_size);
}
void journal::read_all(std::span<std::uint8_t> buffer, std::uint64_t offset) const {
    while (!buffer.empty()) {
        auto count = ::pread(fd_, buffer.data(), buffer.size(), static_cast<off_t>(offset));

        if (count < 0) {
            if (errno == EINTR) {
                continue;
            }

            throw io_error("Cannot read journal", errno);
        }

        if (count == 0) {
            throw corrupt_error("Unexpected end of file", offset);
        }

        offset += static_cast<std::uint64_t>(count);

        buffer = buffer.subspan(static_cast<std::size_t>(count));
    }
}

void journal::truncate_to(std::uint64_t offset) {
    if (::ftruncate(fd_, static_cast<off_t>(offset)) < 0) {
        throw io_error("Cannot truncate journal", errno);
    }

    sync();
}
void journal::validate_header() const {
    if (size() < 16) {
        throw corrupt_error("Incomplete journal header", 0);
    }

    bytes header(16);

    read_all(header, 0);

    if (header[0] != 'L' || header[1] != 'A' || header[2] != 'B' || header[3] != 'L') {
        throw corrupt_error("Invalid journal signature", 0);
    }

    std::size_t offset = 4;

    auto version = read_uint32(header, offset);

    if (version != 1) {
        throw unknown_version("Unsupported journal version", 4);
    }

    for (std::size_t i = 8; i < 16; ++i) {
        if (header[i] != 0) {
            throw corrupt_error("Invalid reserved byte", i);
        }
    }
}
std::vector<journal_entry> journal::recover(bool repair) {
    validate_header();

    std::vector<journal_entry> entries;

    const auto file_size = size();
    std::uint64_t offset = 16;

    while (offset < file_size) {
        if (file_size - offset < 8) {
            break;
        }

        bytes header(8);
        read_all(header, offset);

        std::size_t cursor = 0;

        auto length = read_uint32(header, cursor);
        auto checksum = read_uint32(header, cursor);

        const std::uint64_t record_size = 8ULL + length;

        const std::uint64_t padding = (8 - record_size % 8) % 8;

        const std::uint64_t total = record_size + padding;

        if (total > file_size - offset) {
            break;
        }

        if (length < 5) {
            throw corrupt_error("Invalid payload length", offset);
        }

        bytes payload(length);

        read_all(payload, offset + 8);

        if (fletcher32(payload) != checksum) {
            break;
        }

        cursor = 1;

        journal_entry entry;
        entry.offset = offset;

        const auto operation = payload[0];

        if (operation != 0x01 && operation != 0x02) {
            throw corrupt_error("Unknown operation", offset + 8);
        }

        try {
            entry.key = read_string(payload, cursor);

            if (operation == 0x01) {
                entry.value = read_string(payload, cursor);
            } else {
                entry.value = std::nullopt;
            }
        } catch (const corrupt_error& e) {
            throw corrupt_error(e.what(), offset + 8 + e.offset());
        }

        if (cursor != payload.size()) {
            throw corrupt_error("Unexpected payload bytes", offset + 8 + cursor);
        }

        if (padding != 0) {
            bytes pad(static_cast<std::size_t>(padding));

            read_all(pad, offset + record_size);

            for (std::size_t i = 0; i < pad.size(); ++i) {
                if (pad[i] != 0) {
                    throw corrupt_error("Invalid padding", offset + record_size + i);
                }
            }
        }

        entries.push_back(std::move(entry));

        offset += total;
    }

    if (offset < file_size) {
        if (!repair) {
            throw corrupt_error("Damaged summary", offset);
        }

        truncate_to(offset);
    }

    return entries;
}
std::string journal::read_value(std::uint64_t offset) const {
    const auto file_size = size();

    if (offset < 16 || offset > file_size || file_size - offset < 8) {
        throw corrupt_error("Invalid record offset", offset);
    }

    bytes header(8);
    read_all(header, offset);

    std::size_t cursor = 0;

    auto length = read_uint32(header, cursor);
    auto checksum = read_uint32(header, cursor);

    if (length < 9 || length > file_size - offset - 8) {
        throw corrupt_error("Invalid record length", offset);
    }

    bytes payload(length);

    read_all(payload, offset + 8);

    if (fletcher32(payload) != checksum) {
        throw corrupt_error("Checksum mismatch", offset);
    }

    if (payload[0] != 0x01) {
        throw corrupt_error("Expected record operation", offset);
    }

    cursor = 1;

    read_string(payload, cursor);

    auto value = read_string(payload, cursor);

    if (cursor != payload.size()) {
        throw corrupt_error("Invalid payload", offset);
    }

    return value;
}

void journal::reset() {
    truncate_to(16);
}

std::vector<journal_entry> journal::read_summary() {
    auto entries = recover(false);

    for (std::size_t i = 0; i < entries.size(); ++i) {
        if (!entries[i].value.has_value()) {
            throw corrupt_error("Invalid summary operation", entries[i].offset);
        }

        if (i > 0 && entries[i - 1].key >= entries[i].key) {
            throw corrupt_error("Invalid summary key order", entries[i].offset);
        }
    }

    return entries;
}
} // namespace lablog