#include <iostream>
#include <stdexcept>
#include <string>

void check(bool condition, const std::string& message) {
    if (!condition) {
        throw std::runtime_error(message);
    }
}

void run_checksum_tests();
void run_logger_tests();

int main() {
    try {
        run_checksum_tests();
        run_logger_tests();
        std::cout << "Logger tests passed\n";

        std::cout << "All tests passed\n";
        return 0;
    } catch (const std::exception& e) {
        std::cerr << "Test failed: " << e.what() << '\n';
        return 1;
    }
}