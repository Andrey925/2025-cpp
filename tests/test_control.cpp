#include "kernel.hpp"
#include "test_utils.hpp"

#include "wavebench/config.hpp"

#include <cmath>
#include <numbers>

using namespace wavebench;
using namespace wavebench::detail;
using namespace testing;

TEST(test_control_variant_7) {
    config cfg;

    cfg.grid_w = 12;
    cfg.grid_h = 9;

    cfg.rho = 0.5;
    cfg.gamma = 0.0;

    cfg.boundary = boundary_type::reflecting;

    cfg.initial = [](double x, double y) {
        return 0.1 * std::sin(std::numbers::pi * x) * std::sin(std::numbers::pi * y);
    };

    field_data previous;
    field_data current;

    initialize_fields(cfg, previous, current);

    const auto center = index_of(5, 4, cfg.grid_w);
    const auto edge = index_of(0, 4, cfg.grid_w);

    constexpr double tolerance = 1e-12;

    serial_step(previous, current, cfg, 1);

    require_near(current[center], 0.093210124480616, tolerance, "Control step 1 at (5,4)");

    require_near(current[edge], 0.014086627842071, tolerance, "Control step 1 at (0,4)");

    serial_step(previous, current, cfg, 2);

    require_near(current[center], 0.082002673162201, tolerance, "Control step 2 at (5,4)");

    require_near(current[edge], 0.033858985205660, tolerance, "Control step 2 at (0,4)");
}