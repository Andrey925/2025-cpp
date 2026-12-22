#include "jilog/node.hpp"

#include <iostream>
#include <stdexcept>
#include <string>

using namespace jilog;

void check(bool condition, const std::string& message) {
    if (!condition) {
        throw std::runtime_error(message);
    }
}

void test_blank() {
    node value;
    check(value.get_kind() == node::kind::blank, "Default node must be blank");
}

int main() {
    try {
        test_blank();

        std::cout << "All tests passed\n";
    } catch (const std::exception& e) {
        std::cerr << "Test failed: " << e.what() << '\n';
        return 1;
    }

    return 0;
}