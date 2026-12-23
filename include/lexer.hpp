#pragma once
#include <cstddef>
#include <stdexcept>
#include <string>
#include <string_view>
#include <vector>

namespace mc {
struct Position {
    std::size_t line = 1, column = 1;
};
enum class Kind { Keyword, Identifier, Integer, Operator, Punctuation, End };
struct Token {
    Kind kind;
    std::string text;
    Position at;
};
struct Error : std::runtime_error {
    Position at;
    Error(Position p, const std::string& message)
        : std::runtime_error(message), at(p) {}
};
std::vector<Token> lex(std::string_view source);
} // namespace mc
