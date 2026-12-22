#include "jilog/reader.hpp"
#include "jilog/writer.hpp"

#include <iostream>

int main() {
    try {
        jilog::reader reader;
        jilog::writer writer({true, 2});

        auto document = reader.parse_stream(std::cin);

        std::cout << writer.dump(document);

        return 0;
    } catch (const jilog::error& e) {
        std::cerr << e.what() << '\n';
        return 1;
    }
}