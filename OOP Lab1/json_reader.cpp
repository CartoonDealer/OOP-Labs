#include "json_reader.h"
#include <cctype>
#include <cstdlib>
#include <stdexcept>

JsonReader::JsonReader(const std::string& text) : text_(text) {
}

void JsonReader::skip_whitespace() {
    while (pos_ < text_.size() &&
        std::isspace(static_cast<unsigned char>(text_[pos_])) != 0) {
        ++pos_;
    }
}

char JsonReader::peek() {
    skip_whitespace();
    if (pos_ >= text_.size()) fail("неожиданный конец JSON");
    return text_[pos_];
}

bool JsonReader::consume(char expected) {
    skip_whitespace();
    if (pos_ < text_.size() && text_[pos_] == expected) {
        ++pos_;
        return true;
    }
    return false;
}

void JsonReader::expect(char expected) {
    if (!consume(expected)) {
        fail(std::string("ожидался символ '") + expected + "'");
    }
}

bool JsonReader::at_end() {
    skip_whitespace();
    return pos_ >= text_.size();
}

void JsonReader::append_utf8(std::string& out, unsigned int codepoint) {
    if (codepoint <= 0x7F) {
        out.push_back(static_cast<char>(codepoint));
    }
    else if (codepoint <= 0x7FF) {
        out.push_back(static_cast<char>(0xC0 | (codepoint >> 6)));
        out.push_back(static_cast<char>(0x80 | (codepoint & 0x3F)));
    }
    else {
        out.push_back(static_cast<char>(0xE0 | (codepoint >> 12)));
        out.push_back(static_cast<char>(0x80 | ((codepoint >> 6) & 0x3F)));
        out.push_back(static_cast<char>(0x80 | (codepoint & 0x3F)));
    }
}

std::string JsonReader::read_string() {
    if (peek() != '"') fail("ожидалась строка");
    ++pos_;
    std::string result;
    while (pos_ < text_.size()) {
        char symbol = text_[pos_++];
        if (symbol == '"') return result;
        if (symbol != '\\') {
            result.push_back(symbol);
            continue;
        }
        if (pos_ >= text_.size()) fail("незавершённая escape-последовательность");
        char escape = text_[pos_++];
        switch (escape) {
        case '"': result.push_back('"'); break;
        case '\\': result.push_back('\\'); break;
        case '/': result.push_back('/'); break;
        case 'b': result.push_back('\b'); break;
        case 'f': result.push_back('\f'); break;
        case 'n': result.push_back('\n'); break;
        case 'r': result.push_back('\r'); break;
        case 't': result.push_back('\t'); break;
        case 'u': {
            if (pos_ + 4 > text_.size()) fail("незавершённый \\uXXXX");
            unsigned int codepoint = 0;
            for (int i = 0; i < 4; ++i) {
                char hex = text_[pos_++];
                codepoint <<= 4;
                if (hex >= '0' && hex <= '9') codepoint += static_cast<unsigned int>(hex - '0');
                else if (hex >= 'a' && hex <= 'f') codepoint += static_cast<unsigned int>(hex - 'a' + 10);
                else if (hex >= 'A' && hex <= 'F') codepoint += static_cast<unsigned int>(hex - 'A' + 10);
                else fail("некорректная escape-последовательность \\u");
            }
            append_utf8(result, codepoint);
            break;
        }
        default:
            fail("неизвестная escape-последовательность");
        }
    }
    fail("незавершённая строка");
}

std::string JsonReader::read_number_token() {
    skip_whitespace();
    size_t start = pos_;
    if (pos_ < text_.size() && (text_[pos_] == '-' || text_[pos_] == '+')) ++pos_;
    bool has_digit = false;
    while (pos_ < text_.size() && std::isdigit(static_cast<unsigned char>(text_[pos_]))) {
        ++pos_;
        has_digit = true;
    }
    if (pos_ < text_.size() && text_[pos_] == '.') {
        ++pos_;
        while (pos_ < text_.size() && std::isdigit(static_cast<unsigned char>(text_[pos_]))) {
            ++pos_;
            has_digit = true;
        }
    }
    if (!has_digit) fail("ожидалось число");
    if (pos_ < text_.size() && (text_[pos_] == 'e' || text_[pos_] == 'E')) {
        ++pos_;
        if (pos_ < text_.size() && (text_[pos_] == '-' || text_[pos_] == '+')) ++pos_;
        bool exponent = false;
        while (pos_ < text_.size() && std::isdigit(static_cast<unsigned char>(text_[pos_]))) {
            ++pos_;
            exponent = true;
        }
        if (!exponent) fail("некорректная экспонента числа");
    }
    return text_.substr(start, pos_ - start);
}

int JsonReader::read_int() {
    const std::string token = read_number_token();
    if (token.find('.') != std::string::npos || token.find('e') != std::string::npos ||
        token.find('E') != std::string::npos) {
        fail("ожидалось целое число");
    }
    try {
        long long value = std::stoll(token);
        if (value < -2147483647LL || value > 2147483647LL) fail("целое число вне диапазона int");
        return static_cast<int>(value);
    }
    catch (const std::exception&) {
        fail("некорректное целое число");
    }
}

double JsonReader::read_double() {
    const std::string token = read_number_token();
    try {
        return std::stod(token);
    }
    catch (const std::exception&) {
        fail("некорректное число");
    }
}

bool JsonReader::read_bool() {
    skip_whitespace();
    if (text_.compare(pos_, 4, "true") == 0) {
        pos_ += 4;
        return true;
    }
    if (text_.compare(pos_, 5, "false") == 0) {
        pos_ += 5;
        return false;
    }
    fail("ожидалось true/false");
}

std::string JsonReader::read_key() {
    std::string key = read_string();
    expect(':');
    return key;
}

void JsonReader::skip_value() {
    char symbol = peek();
    if (symbol == '"') {
        (void)read_string();
        return;
    }
    if (symbol == '{') {
        expect('{');
        if (consume('}')) return;
        do {
            (void)read_key();
            skip_value();
        } while (consume(','));
        expect('}');
        return;
    }
    if (symbol == '[') {
        expect('[');
        if (consume(']')) return;
        do {
            skip_value();
        } while (consume(','));
        expect(']');
        return;
    }
    if (text_.compare(pos_, 4, "true") == 0) { pos_ += 4; return; }
    if (text_.compare(pos_, 5, "false") == 0) { pos_ += 5; return; }
    if (text_.compare(pos_, 4, "null") == 0) { pos_ += 4; return; }
    (void)read_number_token();
}

void JsonReader::expect_end() {
    skip_whitespace();
    if (pos_ != text_.size()) fail("лишние данные после JSON");
}

void JsonReader::fail(const std::string& message) const {
    throw std::runtime_error("JSON (позиция " + std::to_string(pos_) + "): " + message);
}
