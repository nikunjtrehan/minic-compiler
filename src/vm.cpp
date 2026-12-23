#include "vm.hpp"
#include <algorithm>
#include <limits>
#include <ostream>

namespace mc {
Word calculate(Op op, Word a, Word b, Position at) {
    const std::int64_t x = a, y = b;
    constexpr auto min = std::numeric_limits<Word>::min();
    constexpr auto max = std::numeric_limits<Word>::max();
    std::int64_t result;
    switch (op) {
    case Op::Neg: result = -x; break;
    case Op::Not: return !x;
    case Op::Add: result = x + y; break;
    case Op::Sub: result = x - y; break;
    case Op::Mul: result = x * y; break;
    case Op::Div:
    case Op::Mod:
        if (y == 0) throw RuntimeError(at, op == Op::Div ? "division by zero" : "remainder by zero");
        if (x == min && y == -1) throw RuntimeError(at, "integer overflow");
        result = op == Op::Div ? x / y : x % y;
        break;
    case Op::Eq: return x == y;
    case Op::Ne: return x != y;
    case Op::Lt: return x < y;
    case Op::Le: return x <= y;
    case Op::Gt: return x > y;
    case Op::Ge: return x >= y;
    default: throw std::logic_error("invalid arithmetic operation");
    }
    if (result < min || result > max) throw RuntimeError(at, "integer overflow");
    return static_cast<Word>(result);
}

Execution execute(const Bytecode& program, std::ostream& out,
                  std::size_t maxSteps, std::size_t maxFrames) {
    struct Frame {
        const Function* fn;
        std::size_t pc, base;
    };
    std::vector<Frame> calls;
    std::vector<Word> data;
    std::size_t steps = 0, peak = 0;
    // The caller has already pushed the arguments, in parameter order.
    auto enter = [&](const Function& fn, Position at) {
        if (calls.size() >= maxFrames) throw RuntimeError(at, "call depth limit exceeded");
        if (data.size() < fn.arity || fn.arity > fn.slots)
            throw std::logic_error("invalid frame");
        auto base = data.size() - fn.arity;
        constexpr std::size_t maxWords = 4 * 1024 * 1024;
        if (base > maxWords || fn.slots > maxWords - base)
            throw RuntimeError(at, "VM slot limit exceeded");
        data.resize(base + fn.slots);
        calls.push_back({&fn, 0, base});
        peak = std::max(peak, calls.size());
    };
    enter(program.functions.at(program.entry), {});
    for (;;) {
        auto& f = calls.back();
        const auto& ins = f.fn->code.at(f.pc++);
        if (steps == maxSteps) throw RuntimeError(ins.at, "instruction limit exceeded");
        ++steps;
        auto pop = [&]() {
            if (data.size() <= f.base + f.fn->slots)
                throw std::logic_error("operand stack underflow");
            auto value = data.back();
            data.pop_back();
            return value;
        };
        switch (ins.op) {
        case Op::Push: data.push_back(ins.operand); break;
        case Op::Load: data.push_back(data.at(f.base + ins.operand)); break;
        case Op::Store: {
            auto value = pop();
            data.at(f.base + ins.operand) = value;
            break;
        }
        case Op::Jump: f.pc = ins.operand; break;
        case Op::JumpTrue: if (pop()) f.pc = ins.operand; break;
        case Op::Call:
            enter(program.functions.at(ins.operand), ins.at);
            break; // enter may invalidate f
        case Op::Return: {
            auto value = pop();
            data.resize(f.base);
            calls.pop_back();
            if (calls.empty()) return {value, steps, peak};
            data.push_back(value);
            break;
        }
        case Op::PrintInt: out << pop() << '\n'; break;
        case Op::PrintBool: out << (pop() ? "true" : "false") << '\n'; break;
        case Op::Neg: case Op::Not:
            data.push_back(calculate(ins.op, pop(), 0, ins.at));
            break;
        default: {
            auto right = pop();
            auto left = pop();
            data.push_back(calculate(ins.op, left, right, ins.at));
        }
        }
    }
}
}
