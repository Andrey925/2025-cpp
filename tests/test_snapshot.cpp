#include "oracle.hpp"
#include "test_utils.hpp"

#include "wavebench/bench.hpp"
#include "wavebench/frame.hpp"

#include <filesystem>
#include <fstream>
#include <string>
#include <vector>

#include <cstdlib>

using namespace wavebench;
using namespace testing;

namespace fs = std::filesystem;

namespace {

class temporary_directory {
  public:
    temporary_directory() {
        auto pattern = (fs::temp_directory_path() / "wavebench-XXXXXX").string();

        const char* result = ::mkdtemp(pattern.data());

        if (result == nullptr) {
            throw std::runtime_error("Cannot create temporary directory");
        }

        path_ = result;
    }

    ~temporary_directory() {
        std::error_code ec;
        fs::remove_all(path_, ec);
    }

    temporary_directory(const temporary_directory&) = delete;

    temporary_directory& operator=(const temporary_directory&) = delete;

    [[nodiscard]] const fs::path& path() const {
        return path_;
    }

  private:
    fs::path path_;
};

config snapshot_config() {
    config cfg;

    cfg.grid_w = 32;
    cfg.grid_h = 24;
    cfg.threads = 4;
    cfg.regions = 8;

    cfg.initial = [](double x, double y) { return x + 2.0 * y; };

    return cfg;
}

} // namespace

TEST(test_snapshot_round_trip) {
    temporary_directory directory;

    auto cfg = snapshot_config();

    bench simulation(cfg);

    simulation.run(50);

    const auto file = directory.path() / "snapshot.bin";

    simulation.snapshot(file);

    const auto restored = read_frame(file);

    require(restored.width == cfg.grid_w, "Incorrect restored width");

    require(restored.height == cfg.grid_h, "Incorrect restored height");

    require(restored.step == 50, "Incorrect restored step");

    require(oracle::bitwise_equal(restored.data, simulation.field()), "Snapshot round-trip failed");

    const auto expected_size = 20 + cfg.grid_w * cfg.grid_h * 8;

    require(fs::file_size(file) == expected_size, "Incorrect binary frame size");
}

TEST(test_snapshot_filename) {
    require(frame_filename(24) == "frame_0024.bin", "Incorrect frame filename");

    require(frame_filename(48) == "frame_0048.bin", "Incorrect frame filename");

    require(frame_filename(10000) == "frame_10000.bin", "Incorrect large frame filename");
}

TEST(test_snapshot_frequency) {
    temporary_directory directory;

    auto cfg = snapshot_config();

    cfg.snapshot_dir = directory.path();
    cfg.snapshot_period = 24;

    bench simulation(cfg);

    simulation.run(73);

    for (const std::size_t step : {24, 48, 72}) {
        const auto file = directory.path() / frame_filename(step);

        require(fs::exists(file), "Automatic snapshot missing");

        const auto saved = read_frame(file);

        require(saved.step == step, "Incorrect automatic snapshot step");

        const auto expected = oracle::simulate(cfg, step);

        require(oracle::bitwise_equal(saved.data, expected), "Automatic snapshot data mismatch");
    }

    std::size_t count = 0;

    for (const auto& entry : fs::directory_iterator(directory.path())) {
        if (entry.is_regular_file()) {
            ++count;
        }
    }

    require(count == 3, "Unexpected snapshot files");

    require(simulation.stats().snapshots == 3, "Incorrect snapshot metric");
}

TEST(test_snapshot_after_resume) {
    temporary_directory directory;

    auto cfg = snapshot_config();

    cfg.snapshot_dir = directory.path();
    cfg.snapshot_period = 24;

    bench simulation(cfg);

    simulation.run(20);
    simulation.run(30);

    require(fs::exists(directory.path() / "frame_0024.bin"), "Missing first resumed snapshot");

    require(fs::exists(directory.path() / "frame_0048.bin"), "Missing second resumed snapshot");

    require(simulation.stats().snapshots == 2, "Incorrect resumed snapshot count");
}

TEST(test_unknown_frame_version) {
    temporary_directory directory;

    const auto file = directory.path() / "invalid_version.bin";

    write_frame(file, 2, 2, 1, {1.0, 2.0, 3.0, 4.0});

    {
        std::fstream stream(file, std::ios::binary | std::ios::in | std::ios::out);

        require(stream.is_open(), "Cannot edit test frame");

        stream.seekp(4);
        stream.put(static_cast<char>(99));

        require(stream.good(), "Cannot change frame version");
    }

    require_throws<error>([&] { static_cast<void>(read_frame(file)); },
                          "Unknown frame version was accepted");
}

TEST(test_invalid_frame_magic) {
    temporary_directory directory;

    const auto file = directory.path() / "invalid_magic.bin";

    {
        std::ofstream output(file, std::ios::binary);
        output.write("ABCD", 4);
    }

    require_throws<error>([&] { static_cast<void>(read_frame(file)); },
                          "Invalid frame magic was accepted");
}

TEST(test_truncated_frame) {
    temporary_directory directory;

    const auto file = directory.path() / "truncated.bin";

    write_frame(file, 2, 2, 1, {1.0, 2.0, 3.0, 4.0});

    fs::resize_file(file, 25);

    require_throws<error>([&] { static_cast<void>(read_frame(file)); },
                          "Truncated frame was accepted");
}

TEST(test_missing_frame) {
    temporary_directory directory;

    const auto file = directory.path() / "missing.bin";

    require_throws<error>([&] { static_cast<void>(read_frame(file)); },
                          "Missing frame did not cause error");
}

TEST(test_frame_little_endian) {
    temporary_directory directory;

    const auto file = directory.path() / "endian.bin";

    write_frame(file, 1, 1, 24, {1.0});

    std::ifstream input(file, std::ios::binary);

    const std::vector<unsigned char> expected{
        0x57, 0x42, 0x43, 0x48, 0x01, 0x00, 0x00, 0x00, 0x01, 0x00, 0x00, 0x00, 0x01, 0x00,
        0x00, 0x00, 0x18, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0xF0, 0x3F};

    for (const auto byte : expected) {
        require(input.get() == static_cast<int>(byte), "Incorrect little-endian encoding");
    }

    require(input.get() == std::char_traits<char>::eof(), "Unexpected trailing bytes");
}