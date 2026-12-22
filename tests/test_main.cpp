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
void run_journal_tests();
void run_recovery_tests();
void run_cache_tests();
void run_model_tests();
void run_crash_tests();

int main() {
    try {
        run_checksum_tests();

        run_logger_tests();
        std::cout << "Logger tests passed\n";

        run_journal_tests();
        std::cout << "Journal tests passed\n";

        run_recovery_tests();
        std::cout << "Recovery tests passed\n";

        run_cache_tests();
        std::cout << "Cache tests passed\n";

        run_model_tests();
        std::cout << "Model tests passed\n";

        run_crash_tests();
        std::cout << "Crash tests passed\n";

        std::cout << "All tests passed\n";

        return 0;
    } catch (const std::exception& e) {
        std::cerr << "Test failed: " << e.what() << '\n';

        return 1;
    }
}