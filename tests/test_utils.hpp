#pragma once

#include <cmath>
#include <cstddef>
#include <stdexcept>
#include <string>
#include <vector>

namespace testing {

using test_function = void (*)();

struct test_case {
    std::string name;
    test_function function;
};

inline std::vector<test_case>& registry() {
    static std::vector<test_case> tests;
    return tests;
}

class registrar {
  public:
    registrar(const std::string& name, test_function function) {
        registry().push_back({name, function});
    }
};

inline void require(bool condition, const std::string& message) {
    if (!condition) {
        throw std::runtime_error(message);
    }
}

inline void require_near(double actual, double expected, double tolerance,
                         const std::string& message) {
    if (!std::isfinite(actual) || !std::isfinite(expected) ||
        std::abs(actual - expected) > tolerance) {
        throw std::runtime_error(message + ": expected " + std::to_string(expected) + ", got " +
                                 std::to_string(actual));
    }
}

template <typename Exception, typename Function>
void require_throws(Function function, const std::string& message) {
    try {
        function();
    } catch (const Exception&) {
        return;
    } catch (...) {
        throw std::runtime_error(message + ": unexpected exception type");
    }

    throw std::runtime_error(message + ": exception was not thrown");
}

} // namespace testing

#define TEST(name)                                                                                 \
    static void name();                                                                            \
    static const testing::registrar register_##name(#name, name);                                  \
    static void name()
