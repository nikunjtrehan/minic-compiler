#pragma once
#include "parser.hpp"

namespace mc {
enum class Role { Function, Parameter, Local };

struct Symbol {
    Role role;
    std::string name;
    std::string type;
    Position at;
    std::size_t scope;
    std::vector<std::string> parameters; // Only for function signatures
};
using Symbols = std::vector<Symbol>;

// Annotates declarations, references and calls with stable indices.
// Use the resulting tree only if analysis succeeded.
Symbols analyze(Node& program);
void printSymbols(std::ostream& out, const Symbols& symbols);
}
