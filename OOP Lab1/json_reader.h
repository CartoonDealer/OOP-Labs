#pragma once
#include <string>

// Минимальный потоковый JSON-парсер для формата сохранения.
// Поддерживает объекты, массивы, строки, числа, true/false/null.
// Не претендует на универсальность: используется для собственного формата.
class JsonReader {
public:
    explicit JsonReader(const std::string& text);

    void skip_whitespace();
    char peek();
    bool consume(char expected);
    void expect(char expected);
    bool at_end();

    std::string read_string();
    int read_int();
    double read_double();
    bool read_bool();
    std::string read_key(); // строка + ':'

    // Пропускает значение неизвестного поля (обратная совместимость).
    void skip_value();
    void expect_end();

    [[noreturn]] void fail(const std::string& message) const;

private:
    std::string text_;
    std::size_t pos_ = 0;

    std::string read_number_token();
    void append_utf8(std::string& out, unsigned int codepoint);
};
