#include "lablog/lablog.hpp"

#include <iostream>
#include <string>

int main() {
    try {
        lablog::logger db("lablog_data");

        std::cout << "LabLog started\n";
        std::cout << "Records: " << db.size() << '\n';

        std::string command;

        while (true) {
            std::cout << "\n> ";

            if (!(std::cin >> command)) {
                break;
            }

            if (command == "record") {
                std::string key;
                std::string value;

                if (!(std::cin >> key >> value)) {
                    break;
                }

                auto old = db.record(key, value);

                if (old) {
                    std::cout << "Previous: " << *old << '\n';
                }

                std::cout << "Saved\n";

            } else if (command == "read") {
                std::string key;

                if (!(std::cin >> key)) {
                    break;
                }

                auto value = db.read(key);

                if (value) {
                    std::cout << *value << '\n';
                } else {
                    std::cout << "Not found\n";
                }

            } else if (command == "erase") {
                std::string key;

                if (!(std::cin >> key)) {
                    break;
                }

                auto removed = db.erase(key);

                if (removed) {
                    std::cout << "Removed: " << *removed << '\n';
                } else {
                    std::cout << "Not found\n";
                }

            } else if (command == "size") {
                std::cout << "Records: " << db.size() << '\n';

            } else if (command == "journal") {
                std::cout << "Journal size: " << db.journal_size() << " bytes\n";
            } else if (command == "list") {
                for (const auto& [key, value] : db) {
                    std::cout << key << " = " << value.value_or("DELETED") << '\n';
                }

            } else if (command == "prefix") {
                std::string prefix;

                if (!(std::cin >> prefix)) {
                    break;
                }

                auto results = db.prefix(prefix);

                for (const auto& [key, value] : results) {
                    std::cout << key << " = " << value << '\n';
                }

                std::cout << "Found: " << results.size() << '\n';
            } else if (command == "cache") {
                std::cout << "Cached records: " << db.cached_count() << '\n';

                std::cout << "Memory used: " << db.memory_used() << " bytes\n";
            } else if (command == "cache") {
                std::cout << "Cached records: " << db.cached_count() << '\n';

                std::cout << "Memory used: " << db.memory_used() << " bytes\n";
            } else if (command == "summary") {
                db.summary();

                std::cout << "Summary created\n";

            } else if (command == "compact") {
                db.compact();

                std::cout << "Compaction completed\n";
            } else if (command == "exit") {
                break;

            } else {
                std::cout << "Unknown command\n";
            }
        }

        return 0;

    } catch (const std::exception& e) {
        std::cerr << "Error: " << e.what() << '\n';
        return 1;
    }
}