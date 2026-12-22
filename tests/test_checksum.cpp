#include "lablog/checksum.hpp"

#include <cstdint>
#include <iostream>
#include <string>
#include <vector>

void check(bool condition, const std::string& message);

void test_empty_checksum() {
    check(lablog::fletcher32({}) == 0, "Empty checksum failed");
}

void test_record_checksum() {
    const std::vector<std::uint8_t> data = {0x01, 0x02, 0x00, 0x00, 0x00, 0x74, 0x31,
                                            0x02, 0x00, 0x00, 0x00, 0x34, 0x32};

    check(lablog::fletcher32(data) == 0xFFC264ACU, "Record checksum failed");
}

void test_erase_checksum() {
    const std::vector<std::uint8_t> data = {0x02, 0x02, 0x00, 0x00, 0x00, 0x74, 0x31};

    check(lablog::fletcher32(data) == 0x39F03376U, "Erase checksum failed");
}

void run_checksum_tests() {
    test_empty_checksum();
    test_record_checksum();
    test_erase_checksum();

    std::cout << "Checksum tests passed\n";
}