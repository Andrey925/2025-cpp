#include "lablog/lablog.hpp"
#include "test_utils.hpp"

#include <iostream>
#include <map>
#include <optional>
#include <random>
#include <string>

using namespace lablog;

using model_type = std::map<std::string, std::string>;

std::optional<std::string> model_read(const model_type& model, const std::string& key) {
    auto it = model.find(key);

    if (it == model.end()) {
        return std::nullopt;
    }

    return it->second;
}

void compare_model(const logger& db, const model_type& model) {
    check(db.size() == model.size(), "Model size mismatch");

    auto it = db.begin();
    auto end = db.end();

    for (const auto& [key, value] : model) {
        check(it != end, "Missing iterator element");

        auto entry = *it;

        check(entry.first == key, "Model key mismatch");

        check(entry.second == value, "Model value mismatch");

        check(db.read(key) == value, "Model read mismatch");

        ++it;
    }

    check(it == end, "Unexpected iterator element");
}

void test_model(unsigned seed) {
    temp_directory dir;

    std::mt19937 rng(seed);

    model_type model;

    config cfg;
    cfg.ram_limit = 128;

    {
        logger db(dir.path(), cfg);

        for (int i = 0; i < 2000; ++i) {
            const auto operation = rng() % 3;

            const auto key = "key" + std::to_string(rng() % 30);

            const auto value = "value" + std::to_string(rng() % 10000);

            auto previous = model_read(model, key);

            switch (operation) {
            case 0: {
                auto result = db.record(key, value);

                check(result == previous, "Model record mismatch");

                model[key] = value;
                break;
            }

            case 1: {
                auto result = db.erase(key);

                check(result == previous, "Model erase mismatch");

                model.erase(key);
                break;
            }

            case 2:
                check(db.read(key) == previous, "Model read mismatch");
                break;
            }

            check(db.read(key) == model_read(model, key), "State mismatch after operation");

            compare_model(db, model);

            check(db.memory_used() <= cfg.ram_limit, "Cache memory limit exceeded");
        }
    }

    {
        logger reopened(dir.path(), cfg);

        compare_model(reopened, model);
    }

    std::cout << "Model seed " << seed << ": 2000 operations passed\n";
}

void run_model_tests() {
    test_model(7);
    test_model(42);
    test_model(2026);
}