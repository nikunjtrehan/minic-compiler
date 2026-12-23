#pragma once
#include "semantic.hpp"

namespace mc {
struct Quad {
    std::string op, a, b, result;
    Position at;
};
struct FunctionIR {
    std::string name;
    std::vector<std::string> params;
    std::vector<Quad> code;
};
using ProgramIR = std::vector<FunctionIR>;

// Pass the tree annotated by analyze(). Each function owns its labels and slots.
ProgramIR lower(const Node& program);
void printTac(std::ostream& out, const ProgramIR& program, bool table = false);
}
