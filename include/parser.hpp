#pragma once
#include "lexer.hpp"
#include <iosfwd>
#include <optional>

namespace mc {
enum class Tag {
    Program, Function, Param, Block, Decl, Assign, If, While, For, Break,
    Continue, Return, Print, Empty, Call, Binary, Unary, Name, Integer, Boolean
};

struct Node {
    Tag tag;
    Token token;  // Name, operator, literal or leading keyword for diagnostics
    std::string type; // Declared type for functions, parameters and variables
    std::vector<Node> children;
    std::optional<std::size_t> symbol; // Index into the analyzed symbol table
    std::string inferred; // Expression type after successful analysis

    Node(Tag tag, const Token& token, std::string type = {});
    void add(Node child);
private:
    unsigned height = 0; // Longest path in edges, measured as children are attached
};

// Input is the complete token stream returned by lex(), including End.
Node parse(const std::vector<Token>& tokens);
void printTree(std::ostream& out, const Node& node, unsigned indent = 0);
}
