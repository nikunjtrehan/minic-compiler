#include "lexer.hpp"
#include <set>

namespace mc {
namespace {
bool digit(char c) { return c >= '0' && c <= '9'; }
bool letter(char c) {
    return c == '_' || (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z');
}
const std::set<std::string_view> keywords{
    "int","bool","true","false","if","else","for","while",
    "return","break","continue","print"
};
const std::set<std::string_view> pairs{"==","!=","<=",">=","&&","||"};
constexpr std::string_view singles = "+-*/%=!<>";
constexpr std::string_view punctuation = "(){};,";
}

std::vector<Token> lex(std::string_view s) {
    std::vector<Token> out;
    Position pos;
    std::size_t i = 0;
    // Consume one source character, counting CRLF as one newline.
    auto advance = [&]() {
        char c = s[i++];
        if (c == '\r' && i < s.size() && s[i] == '\n') ++i;
        if (c == '\r' || c == '\n') {
            ++pos.line;
            pos.column = 1;
        } else ++pos.column;
    };
    while (i < s.size()) {
        const auto start = i;
        const Position at = pos;
        const char c = s[i];
        const auto pair = s.substr(i, 2);
        auto emit = [&](Kind kind) {
            out.push_back({kind, std::string(s.substr(start, i - start)), at});
        };
        if (c == ' ' || c == '\t' || c == '\r' || c == '\n') {
            advance();
        } else if (pair == "//") {
            while (i < s.size() && s[i] != '\n' && s[i] != '\r') advance();
        } else if (pair == "/*") {
            advance(); advance();
            while (i < s.size() && s.substr(i, 2) != "*/") advance();
            if (i == s.size()) throw Error(at, "unterminated block comment");
            advance(); advance();
        } else if (letter(c)) {
            do { advance(); } while (i < s.size() && (letter(s[i]) || digit(s[i])));
            emit(keywords.count(s.substr(start, i - start)) ? Kind::Keyword : Kind::Identifier);
        } else if (digit(c)) {
            do { advance(); } while (i < s.size() && digit(s[i]));
            if (i < s.size() && letter(s[i])) throw Error(at, "invalid integer literal");
            emit(Kind::Integer);
        } else if (pairs.count(pair)) {
            advance(); advance(); emit(Kind::Operator);
        } else if (singles.find(c) != std::string_view::npos) {
            advance(); emit(Kind::Operator);
        } else if (punctuation.find(c) != std::string_view::npos) {
            advance(); emit(Kind::Punctuation);
        } else {
            throw Error(at, "unexpected character");
        }
    }
    out.push_back({Kind::End, "", pos});
    return out;
}
} // namespace mc
