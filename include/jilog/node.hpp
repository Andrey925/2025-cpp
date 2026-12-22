#pragma once

#include "jilog/error.hpp"

#include <cstddef>
#include <string>
#include <unordered_map>
#include <variant>
#include <vector>

namespace jilog {

class node {
  public:
    enum class kind { blank, flag, number, text, list, table };

    using list_type = std::vector<node>;

    // Конструкторы
    node() = default;

    explicit node(bool value);
    explicit node(double value);
    explicit node(std::string value);
    explicit node(const char* value);
    explicit node(list_type values);

    // Создание пустой таблицы
    static node make_table();

    // Копирование и перемещение
    node(const node&) = default;
    node(node&& other) noexcept;

    node& operator=(const node&) = default;
    node& operator=(node&& other) noexcept;

    // Получение типа узла
    kind get_kind() const noexcept;

    // Получение значения
    bool as_flag() const;
    double as_number() const;
    const std::string& as_text() const;

    // Работа со списками и таблицами
    std::size_t size() const;

    void append(node value);

    void insert(std::string key, node value);

    bool contains(const std::string& key) const;

    const std::string& key_at(std::size_t index) const;

    // Доступ по индексу
    node& operator[](std::size_t index);

    const node& operator[](std::size_t index) const;

    // Доступ по ключу
    node& operator[](const std::string& key);

    const node& operator[](const std::string& key) const;

    // Глубокое сравнение
    bool operator==(const node& other) const;

  private:
    struct table_data {
        std::vector<std::string> keys;

        std::vector<node> values;

        std::unordered_map<std::string, std::size_t> index;
    };

    using storage_type =
        std::variant<std::monostate, bool, double, std::string, list_type, table_data>;

    storage_type data_;
};

} // namespace jilog