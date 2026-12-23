#include "tac.hpp"
#include <ostream>
#include <utility>

namespace mc {
namespace {
using std::string;
string slot(const Node& n) {
    return n.token.text + "#" + std::to_string(n.symbol.value());
}

class Builder {
    FunctionIR fn;
    unsigned temps = 0, labels = 0;
    struct Loop { string next, exit; };
    std::vector<Loop> loops;
    string temp() { return "%t" + std::to_string(temps++); }
    string label() { return "L" + std::to_string(labels++); }
    void emit(const Node& n, string op, string a = {}, string b = {}, string result = {}) {
        fn.code.push_back({std::move(op), std::move(a), std::move(b), std::move(result), n.token.at});
    }
    void mark(const Node& n, const string& target) { emit(n, "label", {}, {}, target); }
    void jump(const Node& n, const string& target) { emit(n, "goto", {}, {}, target); }

    // Only reach the second operand when the first one cannot decide the result.
    void branch(const Node& n, const string& yes, const string& no) {
        const auto& op = n.token.text;
        if (n.tag == Tag::Unary && op == "!") {
            branch(n.children[0], no, yes);
        } else if (n.tag == Tag::Binary && (op == "&&" || op == "||")) {
            auto rhs = label();
            if (op == "&&") branch(n.children[0], rhs, no);
            else branch(n.children[0], yes, rhs);
            mark(n, rhs);
            branch(n.children[1], yes, no);
        } else {
            emit(n, "if", value(n), {}, yes);
            jump(n, no);
        }
    }

    string value(const Node& n) {
        const auto& op = n.token.text;
        const auto& c = n.children;
        switch (n.tag) {
        case Tag::Name: return slot(n);
        case Tag::Integer:
        case Tag::Boolean: return op;
        case Tag::Call: {
            // Finish inner calls before emitting this call's contiguous arguments.
            std::vector<string> args;
            for (const auto& arg : c) args.push_back(value(arg));
            for (const auto& arg : args) emit(n, "param", arg);
            auto t = temp();
            emit(n, "call", op, std::to_string(args.size()), t);
            return t;
        }
        case Tag::Unary: {
            auto x = value(c[0]);
            if (op == "+") return x;
            auto t = temp();
            emit(n, op == "-" ? "neg" : "!", x, {}, t);
            return t;
        }
        case Tag::Binary: {
            if (op == "&&" || op == "||") {
                auto yes = label(), no = label(), end = label();
                auto t = temp();
                branch(n, yes, no);
                mark(n, yes);
                emit(n, "=", "true", {}, t);
                jump(n, end);
                mark(n, no);
                emit(n, "=", "false", {}, t);
                mark(n, end);
                return t;
            }
            auto left = value(c[0]);
            auto right = value(c[1]);
            auto t = temp();
            emit(n, op, left, right, t);
            return t;
        }
        default: throw std::logic_error("expected expression in TAC");
        }
    }

    void statement(const Node& n) {
        const auto& c = n.children;
        switch (n.tag) {
        case Tag::Block:
            for (const auto& child : c) statement(child);
            break;
        case Tag::Decl:
        case Tag::Assign: {
            string x = c.empty() ? (n.type == "bool" ? "false" : "0") : value(c[0]);
            emit(n, "=", x, {}, slot(n));
            break;
        }
        case Tag::If: {
            auto yes = label(), no = label();
            branch(c[0], yes, no);
            mark(n, yes);
            statement(c[1]);
            if (c.size() == 3) {
                auto end = label();
                jump(n, end);
                mark(n, no);
                statement(c[2]);
                mark(n, end);
            } else mark(n, no);
            break;
        }
        case Tag::While:
        case Tag::For: {
            bool isFor = n.tag == Tag::For;
            auto test = label(), body = label(), end = label();
            auto next = isFor ? label() : test;
            if (isFor) statement(c[0]);
            mark(n, test);
            const auto& condition = c[isFor ? 1 : 0];
            if (condition.tag == Tag::Empty) jump(n, body);
            else branch(condition, body, end);
            mark(n, body);
            loops.push_back({next, end});
            statement(c.back());
            loops.pop_back();
            if (isFor) {
                mark(n, next);
                statement(c[2]);
            }
            jump(n, test);
            mark(n, end);
            break;
        }
        case Tag::Break: jump(n, loops.back().exit); break;
        case Tag::Continue: jump(n, loops.back().next); break;
        case Tag::Print: emit(n, "print", value(c[0]), c[0].inferred); break;
        case Tag::Return: emit(n, "return", value(c[0])); break;
        case Tag::Call: value(n); break;
        case Tag::Empty: break;
        default: throw std::logic_error("expected statement in TAC");
        }
    }
public:
    FunctionIR build(const Node& function) {
        fn.name = function.token.text;
        for (const auto& child : function.children)
            if (child.tag == Tag::Param) fn.params.push_back(slot(child));
        statement(function.children.back());
        return std::move(fn);
    }
};
}

ProgramIR lower(const Node& program) {
    ProgramIR result;
    for (const auto& fn : program.children) result.push_back(Builder().build(fn));
    return result;
}

void printTac(std::ostream& out, const ProgramIR& program, bool table) {
    for (const auto& fn : program) {
        out << "function " << fn.name << '(';
        for (std::size_t i = 0; i < fn.params.size(); ++i)
            out << (i ? ", " : "") << fn.params[i];
        out << ")\n";
        if (table) out << "op\targ1\targ2\tresult\n";
        for (const auto& q : fn.code) {
            if (table) {
                out << q.op << '\t' << q.a << '\t' << q.b << '\t' << q.result << '\n';
                continue;
            }
            if (q.op == "label") out << q.result << ':';
            else if (q.op == "goto") out << "  goto " << q.result;
            else if (q.op == "if") out << "  if " << q.a << " goto " << q.result;
            else if (q.op == "call") out << "  " << q.result << " = call " << q.a << ", " << q.b;
            else if (q.result.empty()) out << "  " << q.op << ' ' << q.a;
            else {
                out << "  " << q.result << " = ";
                if (q.op == "=") out << q.a;
                else if (q.b.empty()) out << (q.op == "neg" ? "-" : "!") << q.a;
                else out << q.a << ' ' << q.op << ' ' << q.b;
            }
            out << '\n';
        }
    }
}
}
