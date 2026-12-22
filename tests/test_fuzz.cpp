#include "jilog/reader.hpp"
#include "jilog/writer.hpp"

#include <iostream>
#include <random>
#include <stdexcept>
#include <string>

using namespace jilog;

void test_fuzz() {
    reader r;
    writer w;

    std::mt19937 rng(7);

    int accepted = 0;
    int rejected = 0;

    for (int i = 0; i < 10000; ++i) {
        std::string input = R"({"é":[true,null,-2.5,"Я\n😀",42]})";

        auto p = rng() % input.size();

        switch (i % 4) {
        case 0:
            input.erase(p, 1);
            break;

        case 1:
            input.insert(p, 1, static_cast<char>(rng() % 256));
            break;

        case 2:
            input.insert(p, input.substr(p, 1 + rng() % (input.size() - p)));
            break;

        case 3:
            input.resize(p);
            break;
        }

        node value;

        try {
            value = r.parse(input);
        } catch (const syntax_error&) {
            ++rejected;
            continue;
        }

        auto restored = r.parse(w.dump(value));

        if (restored != value) {
            throw std::runtime_error("Fuzz round-trip failed at iteration " + std::to_string(i));
        }

        ++accepted;
    }

    if (accepted == 0 || rejected == 0 || accepted + rejected != 10000) {
        throw std::runtime_error("Invalid fuzz results");
    }

    std::cout << "Fuzz iterations: 10000\n";
    std::cout << "Accepted: " << accepted << '\n';
    std::cout << "Rejected: " << rejected << '\n';
}