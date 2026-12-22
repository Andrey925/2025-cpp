#include "jilog/node.hpp"
#include <utility>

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

template <typename Func> void expect_type_error(Func action) {
    try {
        action();
    } catch (const type_error&) {
        return;
    }

    throw std::runtime_error("Expected type_error");
}

void test_deep_copy() {
    node original = node::make_table();

    original.insert("numbers", node(node::list_type{node(10.0), node(20.0)}));

    node copy = original;
    copy["numbers"][0] = node(99.0);

    check(original["numbers"][0].as_number() == 10.0, "Original was modified");

    check(copy["numbers"][0].as_number() == 99.0, "Copy was not modified");
}

void test_move() {
    node original("Hello");
    node moved(std::move(original));

    check(moved.as_text() == "Hello", "Move constructor failed");

    check(original.get_kind() == node::kind::blank, "Moved source must be blank");

    node target(42.0);
    target = std::move(moved);

    check(target.as_text() == "Hello", "Move assignment failed");

    check(moved.get_kind() == node::kind::blank, "Source after assignment must be blank");
}

void test_type_errors() {
    node list(node::list_type{node(1.0)});
    node table = node::make_table();
    node number(42.0);

    expect_type_error([&]() { list[5]; });

    expect_type_error([&]() { table["missing"]; });

    expect_type_error([&]() { number.as_flag(); });
}

void test_equality() {
    node first = node::make_table();
    first.insert("a", node(1.0));
    first.insert("b", node(node::list_type{node(2.0)}));

    node second = first;

    check(first == second, "Equal nodes must be equal");

    second["b"][0] = node(3.0);

    check(!(first == second), "Different nested values must not be equal");

    node third = node::make_table();
    third.insert("b", node(node::list_type{node(2.0)}));
    third.insert("a", node(1.0));

    check(!(first == third), "Key order must affect equality");
}

void run_reader_tests();
void test_fuzz();
void test_oracle();

int main() {
    try {
        test_blank();
        test_deep_copy();
        test_move();
        test_type_errors();
        test_equality();
        run_reader_tests();
        test_fuzz();
        test_oracle();

        std::cout << "All tests passed\n";
    } catch (const std::exception& e) {
        std::cerr << "Test failed: " << e.what() << '\n';
        return 1;
    }

    return 0;
}