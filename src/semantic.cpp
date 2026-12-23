#include "semantic.hpp"
#include <charconv>
#include <cstdint>
#include <ostream>
#include <unordered_map>
#include <utility>

namespace mc {
namespace {
struct Scope {
    std::size_t number;
    std::unordered_map<std::string, std::size_t> names;
};

class Analyzer {
    Symbols symbols;
    std::vector<Scope> scopes{{0, {}}};
    std::size_t nextScope = 1;
    std::string returnType;
    unsigned loopDepth = 0;

    void enter() { scopes.push_back({nextScope++, {}}); }
    void leave() { scopes.pop_back(); }

    [[noreturn]] static void fail(const Node& n, const std::string& message) {
        throw Error(n.token.at, message);
    }

    void declare(Node& n, Role role) {
        auto& scope = scopes.back();
        const auto& name = n.token.text;
        auto inserted = scope.names.emplace(name, symbols.size());
        if (!inserted.second) {
            auto previous = symbols[inserted.first->second].at;
            fail(n, "redeclaration of '" + name + "', first declared at " +
                 std::to_string(previous.line) + ":" + std::to_string(previous.column));
        }
        n.symbol = symbols.size();
        symbols.push_back({role, name, n.type, n.token.at, scope.number, {}});
    }

    const Symbol& resolve(Node& n, bool call = false) {
        const auto& name = n.token.text;
        for (auto it = scopes.rbegin(); it != scopes.rend(); ++it) {
            auto found = it->names.find(name);
            if (found == it->names.end()) continue;
            n.symbol = found->second;
            const Symbol& s = symbols[found->second];
            if (call && s.role != Role::Function) fail(n, "'" + name + "' is not callable");
            if (!call && s.role == Role::Function) fail(n, "function '" + name + "' requires a call");
            return s;
        }
        fail(n, "undeclared name '" + name + "'");
    }

    void require(Node& n, const std::string& expected) {
        auto actual = expression(n);
        if (actual != expected) fail(n, "expected " + expected + ", got " + actual);
    }

    std::string expression(Node& n) {
        auto& args = n.children;
        const auto& op = n.token.text;
        switch (n.tag) {
        case Tag::Name:
            n.inferred = resolve(n).type;
            break;
        case Tag::Integer: {
            std::int32_t value;
            auto result = std::from_chars(op.data(), op.data() + op.size(), value);
            if (result.ec != std::errc{}) fail(n, "integer literal exceeds 2147483647");
            n.inferred = "int";
            break;
        }
        case Tag::Boolean:
            n.inferred = "bool";
            break;
        case Tag::Call: {
            const auto& fn = resolve(n, true);
            if (fn.parameters.size() != args.size())
                fail(n, "'" + op + "' expects " + std::to_string(fn.parameters.size()) +
                        " arguments, got " + std::to_string(args.size()));
            for (std::size_t i = 0; i < args.size(); ++i) require(args[i], fn.parameters[i]);
            n.inferred = fn.type;
            break;
        }
        case Tag::Unary:
            n.inferred = op == "!" ? "bool" : "int";
            require(args[0], n.inferred);
            break;
        case Tag::Binary:
            if (op == "==" || op == "!=") {
                auto left = expression(args[0]);
                require(args[1], left);
                n.inferred = "bool";
            } else {
                bool logical = op == "&&" || op == "||";
                bool compare = op == "<" || op == "<=" || op == ">" || op == ">=";
                require(args[0], logical ? "bool" : "int");
                require(args[1], logical ? "bool" : "int");
                n.inferred = logical || compare ? "bool" : "int";
            }
            break;
        default: throw std::logic_error("invalid expression node");
        }
        return n.inferred;
    }

    // A true result means control cannot reach the next statement.
    // Keep checking later statements for invalid names and types.
    bool sequence(Node& block) {
        bool stops = false;
        for (auto& child : block.children) {
            if (statement(child)) stops = true;
        }
        return stops;
    }

    bool statement(Node& n) {
        auto& c = n.children;
        switch (n.tag) {
        case Tag::Block: {
            enter();
            bool stops = sequence(n);
            leave();
            return stops;
        }
        case Tag::Decl:
            // A new local becomes visible only after its initializer.
            if (!c.empty()) require(c[0], n.type);
            declare(n, Role::Local);
            break;
        case Tag::Assign:
            require(c[0], resolve(n).type);
            break;
        case Tag::Call:
            expression(n);
            break;
        case Tag::Print:
            expression(c[0]);
            break;
        case Tag::If: {
            require(c[0], "bool");
            bool yes = statement(c[1]);
            bool no = c.size() == 3 && statement(c[2]);
            return yes && no;
        }
        case Tag::For:
            enter();
            statement(c[0]);
            if (c[1].tag != Tag::Empty) require(c[1], "bool");
            statement(c[2]);
            ++loopDepth;
            statement(c[3]);
            --loopDepth;
            leave();
            break;
        case Tag::While:
            require(c[0], "bool");
            ++loopDepth;
            statement(c[1]);
            --loopDepth;
            break;
        case Tag::Break:
        case Tag::Continue:
            if (!loopDepth) fail(n, n.token.text + " outside a loop");
            return true;
        case Tag::Return:
            require(c[0], returnType);
            return true;
        case Tag::Empty: break;
        default: throw std::logic_error("invalid statement node");
        }
        // Conservatively assume loops can exit.
        return false;
    }

public:
    Symbols run(Node& program) {
        // Collect all signatures before bodies to support mutual recursion.
        for (auto& fn : program.children) {
            declare(fn, Role::Function);
            for (auto& child : fn.children)
                if (child.tag == Tag::Param) symbols.back().parameters.push_back(child.type);
            if (fn.token.text == "main" && (fn.type != "int" || fn.children.size() != 1))
                fail(fn, "entry point must be int main()");
        }
        if (!scopes.front().names.count("main")) fail(program, "missing int main()");
        for (auto& fn : program.children) {
            enter();
            returnType = fn.type;
            for (auto& child : fn.children)
                if (child.tag == Tag::Param) declare(child, Role::Parameter);
            // Parameters share the outermost scope of the body.
            if (!sequence(fn.children.back()))
                fail(fn, "function '" + fn.token.text + "' may finish without returning");
            leave();
        }
        return std::move(symbols);
    }
};
}

Symbols analyze(Node& program) { return Analyzer().run(program); }

void printSymbols(std::ostream& out, const Symbols& symbols) {
    out << "id scope role type name location\n";
    for (std::size_t i = 0; i < symbols.size(); ++i) {
        const auto& s = symbols[i];
        auto role = s.role == Role::Function ? "function" :
                    s.role == Role::Parameter ? "parameter" : "local";
        out << i << ' ' << s.scope << ' ' << role << ' ' << s.type << ' ' << s.name;
        if (s.role == Role::Function) {
            out << '(';
            for (std::size_t j = 0; j < s.parameters.size(); ++j)
                out << (j ? "," : "") << s.parameters[j];
            out << ')';
        }
        out << ' ' << s.at.line << ':' << s.at.column << '\n';
    }
}
}
