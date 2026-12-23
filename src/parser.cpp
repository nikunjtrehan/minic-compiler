#include "parser.hpp"
#include <algorithm>
#include <ostream>
#include <utility>

namespace mc {
Node::Node(Tag tag, const Token& token, std::string type)
    : tag(tag), token(token), type(std::move(type)) {}

void Node::add(Node child) {
    // Grouped expressions can build a tall tree with shallow parser recursion.
    constexpr unsigned maxTreeHeight = 256;
    if (child.height >= maxTreeHeight)
        throw Error(token.at, "syntax tree nesting limit exceeded");
    height = std::max(height, child.height + 1);
    children.push_back(std::move(child));
}

namespace {
int precedence(std::string_view op) {
    if (op == "||") return 1;
    if (op == "&&") return 2;
    if (op == "==" || op == "!=") return 3;
    if (op == "<" || op == ">" || op == "<=" || op == ">=") return 4;
    if (op == "+" || op == "-") return 5;
    if (op == "*" || op == "/" || op == "%") return 6;
    return 0;
}

class Parser {
    const std::vector<Token>& tokens;
    std::size_t index = 0;
    const Token& peek() const { return tokens.at(index); }
    bool at(std::string_view text) const { return peek().text == text; }
    const Token& take() { return tokens.at(index++); }
    bool match(std::string_view text) {
        if (!at(text)) return false;
        take();
        return true;
    }
    [[noreturn]] void fail(const std::string& message) const {
        auto found = peek().kind == Kind::End ? "end of input" : "'" + peek().text + "'";
        throw Error(peek().at, message + ", found " + found);
    }
    void expect(const std::string& text) {
        if (!match(text)) fail("expected '" + text + "'");
    }
    const Token& name() {
        if (peek().kind != Kind::Identifier) fail("expected identifier");
        return take();
    }
    bool isType() const { return at("int") || at("bool"); }
    Node typed(Tag tag) {
        if (!isType()) fail("expected int or bool");
        const auto& type = take();
        return Node(tag, name(), type.text);
    }

    Node function() {
        Node fn = typed(Tag::Function);
        expect("(");
        if (!at(")")) {
            do { fn.add(typed(Tag::Param)); } while (match(","));
        }
        expect(")");
        fn.add(block(0));
        return fn;
    }

    // Limit parser recursion even when parentheses produce no AST nodes.
    void checkDepth(unsigned depth) const {
        if (depth > 128) fail("syntax nesting limit exceeded");
    }
    Node block(unsigned depth) {
        checkDepth(depth);
        Node body(Tag::Block, peek());
        expect("{");
        while (!match("}")) {
            if (peek().kind == Kind::End) fail("expected '}'");
            body.add(isType() ? declaration() : statement(depth + 1));
        }
        return body;
    }
    Node declaration() {
        Node decl = typed(Tag::Decl);
        if (match("=")) decl.add(expression());
        expect(";");
        return decl;
    }

    Node call(const Token& id, unsigned depth) {
        Node result(Tag::Call, id);
        expect("(");
        if (!at(")")) {
            do { result.add(expression(1, depth + 1)); } while (match(","));
        }
        expect(")");
        return result;
    }

    Node simple() {
        const auto& id = name();
        if (at("(")) return call(id, 0);
        Node assignment(Tag::Assign, id);
        expect("=");
        assignment.add(expression());
        return assignment;
    }

    Node parenthesized() {
        expect("(");
        Node test = expression();
        expect(")");
        return test;
    }

    Node forHeader(const Token& start) {
        Node loop(Tag::For, start);
        expect("(");
        if (isType()) loop.add(declaration());
        else {
            loop.add(at(";") ? Node(Tag::Empty, peek()) : simple());
            expect(";");
        }
        loop.add(at(";") ? Node(Tag::Empty, peek()) : expression());
        expect(";");
        loop.add(at(")") ? Node(Tag::Empty, peek()) : simple());
        expect(")");
        return loop;
    }

    // Finish parsing the header before descending into the body. This
    // releases the temporary nodes for all three for-clauses first.
    Node header() {
        const auto& start = take();
        if (start.text == "for") return forHeader(start);
        Node node(start.text == "if" ? Tag::If : Tag::While, start);
        node.add(parenthesized());
        return node;
    }

    Node statement(unsigned depth) {
        checkDepth(depth);
        if (at("{")) return block(depth);
        if (at("for") || at("if") || at("while")) {
            Node control = header();
            control.add(statement(depth + 1));
            if (control.tag == Tag::If && match("else"))
                control.add(statement(depth + 1));
            return control;
        }
        return terminated();
    }

    Node terminated() {
        const auto& start = peek();
        if (match(";")) return Node(Tag::Empty, start);
        Node result(Tag::Empty, start);
        if (match("return")) {
            result.tag = Tag::Return;
            result.add(expression());
        } else if (match("print")) {
            result.tag = Tag::Print;
            result.add(parenthesized());
        } else if (match("break")) result.tag = Tag::Break;
        else if (match("continue")) result.tag = Tag::Continue;
        else if (start.kind == Kind::Identifier) result = simple();
        else fail("expected statement");
        expect(";");
        return result;
    }

    Node prefix(unsigned depth) {
        const auto& t = peek();
        if (match("(")) {
            Node inner = expression(1, depth + 1);
            expect(")");
            return inner;
        }
        if (match("-") || match("!") || match("+")) {
            Node unary(Tag::Unary, t);
            unary.add(expression(7, depth + 1));
            return unary;
        }
        if (t.kind == Kind::Integer) return Node(Tag::Integer, take());
        if (match("true") || match("false")) return Node(Tag::Boolean, t);
        if (t.kind == Kind::Identifier) {
            take();
            return at("(") ? call(t, depth) : Node(Tag::Name, t);
        }
        fail("expected expression");
    }

    Node expression(int minimum = 1, unsigned depth = 0) {
        checkDepth(depth);
        Node left = prefix(depth);
        while (precedence(peek().text) >= minimum) {
            const auto& op = take();
            Node binary(Tag::Binary, op);
            binary.add(std::move(left));
            // Equal precedence belongs to the outer loop: a-b-c means (a-b)-c.
            binary.add(expression(precedence(op.text) + 1, depth + 1));
            left = std::move(binary);
        }
        return left;
    }

public:
    explicit Parser(const std::vector<Token>& input) : tokens(input) {}
    Node program() {
        Node root(Tag::Program, peek());
        if (peek().kind == Kind::End) fail("expected function definition");
        while (peek().kind != Kind::End) root.add(function());
        return root;
    }
};
}

Node parse(const std::vector<Token>& tokens) {
    if (tokens.empty() || tokens.back().kind != Kind::End)
        throw std::invalid_argument("parse requires an End token");
    return Parser(tokens).program();
}

void printTree(std::ostream& out, const Node& node, unsigned indent) {
    static constexpr const char* labels[] = {
        "Program","Function","Param","Block","Decl","Assign","If","While","For",
        "Break","Continue","Return","Print","Empty","Call","Binary","Unary",
        "Name","Integer","Boolean"
    };
    // LIFO order reverses siblings, so push the rightmost child first.
    struct Visit { const Node* node; unsigned spaces; };
    std::vector<Visit> pending{{&node, indent}};
    while (!pending.empty()) {
        auto visit = pending.back();
        pending.pop_back();
        const auto& current = *visit.node;
        out << std::string(visit.spaces, ' ') << labels[static_cast<unsigned>(current.tag)];
        if (!current.type.empty()) out << ' ' << current.type;
        if (!current.type.empty() || current.tag == Tag::Assign || current.tag >= Tag::Call)
            out << ' ' << current.token.text;
        out << '\n';
        for (auto it = current.children.rbegin(); it != current.children.rend(); ++it)
            pending.push_back({&*it, visit.spaces + 2});
    }
}
}
