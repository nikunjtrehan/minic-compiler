#include "vm.hpp"
#include <charconv>
#include <limits>
#include <ostream>
#include <unordered_map>

namespace mc {
using std::string;
using Index = std::unordered_map<string, Word>;

Op arithmetic(const string& token) {
    static const std::unordered_map<string, Op> ops{
        {"neg",Op::Neg},{"!",Op::Not},{"+",Op::Add},{"-",Op::Sub},{"*",Op::Mul},
        {"/",Op::Div},{"%",Op::Mod},{"==",Op::Eq},{"!=",Op::Ne},{"<",Op::Lt},
        {"<=",Op::Le},{">",Op::Gt},{">=",Op::Ge}
    };
    return ops.at(token);
}

namespace {
Word indexOf(std::size_t size) {
    if (size > std::size_t(std::numeric_limits<Word>::max()))
        throw std::length_error("bytecode index too large");
    return static_cast<Word>(size);
}

Function encode(const FunctionIR& fn, const Index& names) {
    Function result{fn.name, fn.params.size(), 0, {}};
    auto& code = result.code;
    Index locals, labels;
    std::vector<std::pair<std::size_t, string>> jumps;
    auto slot = [&](const string& name) {
        return locals.emplace(name, indexOf(locals.size())).first->second;
    };
    for (const auto& param : fn.params) slot(param);

    for (const auto& q : fn.code) {
        auto emit = [&](Op op, Word operand = 0) {
            code.push_back({op, operand, q.at});
        };
        auto load = [&](const string& x) {
            if (x == "true" || x == "false") emit(Op::Push, x == "true");
            else if (x.find('#') != string::npos || x.at(0) == '%') emit(Op::Load, slot(x));
            else {
                Word v;
                auto end = x.data() + x.size();
                auto r = std::from_chars(x.data(), end, v);
                if (r.ec != std::errc{} || r.ptr != end) throw std::logic_error("bad literal");
                emit(Op::Push, v);
            }
        };
        if (q.op == "label") {
            if (!labels.emplace(q.result, indexOf(code.size())).second)
                throw std::logic_error("duplicate label");
        } else if (q.op == "goto" || q.op == "if") {
            if (q.op == "if") load(q.a);
            jumps.emplace_back(code.size(), q.result);
            emit(q.op == "if" ? Op::JumpTrue : Op::Jump);
        } else if (q.op == "param") load(q.a);
        else if (q.op == "return") {
            load(q.a);
            emit(Op::Return);
        } else if (q.op == "print") {
            load(q.a);
            emit(q.b == "bool" ? Op::PrintBool : Op::PrintInt);
        } else {
            if (q.op == "call") emit(Op::Call, names.at(q.a));
            else {
                load(q.a);
                if (!q.b.empty()) load(q.b);
                if (q.op != "=") emit(arithmetic(q.op));
            }
            emit(Op::Store, slot(q.result));
        }
    }
    for (const auto& jump : jumps)
        code.at(jump.first).operand = labels.at(jump.second);
    result.slots = locals.size();
    return result;
}
}

Bytecode assemble(const ProgramIR& ir) {
    Index names;
    for (const auto& fn : ir) names.emplace(fn.name, indexOf(names.size()));
    Bytecode program;
    program.entry = names.at("main");
    for (const auto& fn : ir) program.functions.push_back(encode(fn, names));
    return program;
}

void disassemble(std::ostream& out, const Bytecode& program) {
    static constexpr const char* names[] = {
        "PUSH","LOAD","STORE","JUMP","JUMP_TRUE","CALL","RETURN","PRINT_INT","PRINT_BOOL",
        "NEG","NOT","ADD","SUB","MUL","DIV","MOD","EQ","NE","LT","LE","GT","GE"
    };
    for (const auto& fn : program.functions) {
        out << "function " << fn.name << " arity " << fn.arity << " slots " << fn.slots << '\n';
        for (std::size_t pc = 0; pc < fn.code.size(); ++pc) {
            const auto& i = fn.code[pc];
            out << pc << "  " << names[static_cast<unsigned>(i.op)];
            if (i.op == Op::Call) out << ' ' << program.functions.at(i.operand).name;
            else if (i.op <= Op::JumpTrue) out << ' ' << i.operand;
            out << '\n';
        }
    }
}
}
