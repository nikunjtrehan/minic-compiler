#pragma once
#include "tac.hpp"
#include <cstdint>

namespace mc {
using Word = std::int32_t;
enum class Op {
    Push, Load, Store, Jump, JumpTrue, Call, Return, PrintInt, PrintBool,
    Neg, Not, Add, Sub, Mul, Div, Mod, Eq, Ne, Lt, Le, Gt, Ge
};
struct Instruction {
    Op op;
    Word operand;
    Position at;
};
struct Function {
    std::string name;
    std::size_t arity, slots;
    std::vector<Instruction> code;
};
struct Bytecode {
    std::vector<Function> functions;
    std::size_t entry = 0;
};
struct Execution {
    Word result;
    std::size_t steps;
    std::size_t peakFrames;
};
struct RuntimeError : Error { using Error::Error; };
Bytecode assemble(const ProgramIR& ir);
void disassemble(std::ostream& out, const Bytecode& program);
Execution execute(const Bytecode& program, std::ostream& out,
                  std::size_t maxSteps = 10000000, std::size_t maxFrames = 4096);
Word calculate(Op op, Word a, Word b, Position at);
Op arithmetic(const std::string& token);
}
