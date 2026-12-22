#include "regions.hpp"
#include "test_utils.hpp"

#include "wavebench/config.hpp"

#include <vector>

using namespace wavebench;
using namespace wavebench::detail;
using namespace testing;

namespace {

void check_regions(std::size_t width, std::size_t height, std::size_t count,
                   decomposition_type decomposition) {
    config cfg;

    cfg.grid_w = width;
    cfg.grid_h = height;
    cfg.regions = count;
    cfg.decomposition = decomposition;

    const auto regions = make_regions(cfg);

    require(regions.size() == count, "Incorrect number of regions");

    std::vector<unsigned> coverage(width * height, 0);

    std::size_t total_size = 0;

    for (std::size_t i = 0; i < regions.size(); ++i) {
        const auto& area = regions[i];

        require(area.id == i, "Incorrect region identifier");

        require(area.x_begin <= area.x_end, "Invalid horizontal bounds");

        require(area.y_begin <= area.y_end, "Invalid vertical bounds");

        require(area.x_end <= width, "Region exceeds grid width");

        require(area.y_end <= height, "Region exceeds grid height");

        total_size += area.size();

        for (std::size_t y = area.y_begin; y < area.y_end; ++y) {
            for (std::size_t x = area.x_begin; x < area.x_end; ++x) {
                require(area.contains(x, y), "Incorrect region containment");

                ++coverage[y * width + x];
            }
        }
    }

    require(total_size == width * height, "Incorrect total region size");

    for (const auto value : coverage) {
        require(value == 1, "Missing or overlapping grid node");
    }
}

} // namespace

TEST(test_single_region) {
    check_regions(256, 256, 1, decomposition_type::blocks);
}

TEST(test_four_blocks) {
    check_regions(256, 256, 4, decomposition_type::blocks);
}

TEST(test_uneven_blocks) {
    check_regions(37, 23, 7, decomposition_type::blocks);
}

TEST(test_prime_region_count) {
    check_regions(101, 67, 13, decomposition_type::blocks);
}

TEST(test_horizontal_stripes) {
    check_regions(31, 19, 6, decomposition_type::stripes);
}

TEST(test_many_regions) {
    check_regions(8, 8, 100, decomposition_type::blocks);
}

TEST(test_more_stripes_than_rows) {
    check_regions(12, 5, 20, decomposition_type::stripes);
}

TEST(test_multiple_decompositions) {
    for (std::size_t count = 1; count <= 32; ++count) {
        check_regions(23, 17, count, decomposition_type::blocks);

        check_regions(23, 17, count, decomposition_type::stripes);
    }
}