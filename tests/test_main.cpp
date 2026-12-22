#include "test_utils.hpp"

#include <exception>
#include <iostream>

int main() {
    std::size_t passed = 0;
    std::size_t failed = 0;

    const auto& tests = testing::registry();

    std::cout << "WaveBench unit tests\n";
    std::cout << "====================\n";

    if (tests.empty()) {
        std::cerr << "No tests registered\n";
        return 1;
    }

    for (const auto& test : tests) {
        try {
            test.function();

            std::cout << "[PASS] " << test.name << '\n';

            ++passed;
        } catch (const std::exception& ex) {
            std::cerr << "[FAIL] " << test.name << ": " << ex.what() << '\n';

            ++failed;
        } catch (...) {
            std::cerr << "[FAIL] " << test.name << ": unknown exception\n";

            ++failed;
        }
    }

    std::cout << "====================\n";
    std::cout << "Total:  " << tests.size() << '\n';
    std::cout << "Passed: " << passed << '\n';
    std::cout << "Failed: " << failed << '\n';

    if (failed == 0) {
        std::cout << "All tests passed\n";
    }

    return failed == 0 ? 0 : 1;
}