#include "parser.hpp"
#include <iostream>
#include <sstream>
using namespace mc;

int failures = 0;
void check(bool ok, const char* label) {
    if (!ok) { std::cerr << "failed: " << label << '\n'; ++failures; }
}

Node body(const std::string& s) {
    auto root = parse(lex("int main(){" + s + "}"));
    return std::move(root.children.at(0).children.back());
}

void rejects(const std::string& source, std::string_view expected,
             unsigned line = 0, unsigned column = 0) {
    try {
        parse(lex(source));
        check(false, source.c_str());
    } catch (const Error& e) {
        check(std::string_view(e.what()).find(expected) != std::string_view::npos &&
              (!line || (e.at.line == line && e.at.column == column)), source.c_str());
    }
}

int main() {
    auto math = body("return 10-3-2*4;");
    std::ostringstream tree;
    printTree(tree, math);
    check(tree.str() ==
          "Block\n  Return\n    Binary -\n      Binary -\n        Integer 10\n"
          "        Integer 3\n      Binary *\n        Integer 2\n        Integer 4\n",
          "precedence and associativity");
    auto logic = body("bool b = !x || (2+3)*4 < -y && a != false;");
    const auto& expr = logic.children.at(0).children.at(0);
    check(expr.token.text == "||" && expr.children.at(0).tag == Tag::Unary &&
          expr.children.at(1).token.text == "&&", "logical order");
    const auto& cmp = expr.children.at(1).children.at(0);
    check(cmp.token.text == "<" && cmp.children.at(0).children.at(0).token.text == "+" &&
          cmp.children.at(1).tag == Tag::Unary, "parentheses and unary");
    auto branch = body("if(a) if(b) print(1); else print(2);");
    const auto& outer = branch.children.at(0);
    check(outer.children.size() == 2 && outer.children.at(1).children.size() == 3,
          "nearest if gets else");
    auto loops = body("for(;;) {while(true) break; continue;} for(i=0;i<3;i=i+1);");
    const auto& first = loops.children.at(0).children;
    check(first.size() == 4 && first.at(0).tag == Tag::Empty &&
          first.at(1).tag == Tag::Empty && first.at(2).tag == Tag::Empty &&
          first.at(3).children.at(0).tag == Tag::While, "empty clauses");
    check(loops.children.at(1).children.at(2).tag == Tag::Assign, "for update");
    auto program = parse(lex("bool f(int a,bool b){return b;} int main(){f(g(),true);return 0;}"));
    check(program.children.size() == 2 && program.children.at(0).type == "bool" &&
          program.children.at(0).children.at(1).type == "bool", "function parameters");
    const auto& call = program.children.at(1).children.back().children.at(0);
    check(call.tag == Tag::Call && call.children.at(0).tag == Tag::Call &&
          call.children.at(1).tag == Tag::Boolean, "nested call");
    rejects("", "function definition", 1, 1);
    rejects("int main(){\nreturn 1+;}", "expected expression", 2, 10);
    rejects("int main(){return 1}", "expected ';'", 1, 20);
    rejects("int main(){", "expected '}'", 1, 12);
    rejects("int main(){f(1,);}", "expected expression");
    rejects("int if(){}", "identifier");
    rejects("int main(){return (2+3;}", "expected ')'");
    rejects("int main(){if (a) int b;}", "statement");
    rejects("int main(){for(int i=0 i<3;i=i+1);}", "expected ';'");
    rejects("int main(){} garbage", "int or bool");
    rejects("int main(){return " + std::string(200, '!') + "true;}", "nesting limit");
    // Parentheses use the parser stack without adding any tree nodes.
    auto grouped = [](int count) {
        return "int main(){return " + std::string(count, '(') + "1" +
               std::string(count, ')') + ";}";
    };
    check(parse(lex(grouped(128))).children.size() == 1, "parser recursion boundary");
    rejects(grouped(129), "syntax nesting limit");
    // Four edges connect Program to the returned expression via Function,
    // Block and Return. Each addition extends the left spine by one edge.
    std::string chain = "1";
    for (int i = 0; i < 252; ++i) chain += "+1";
    check(parse(lex("int main(){return " + chain + ";}")).children.size() == 1,
          "tree height boundary");
    rejects("int main(){return " + chain + "+1;}", "syntax tree nesting limit");
    std::string nested = "1";
    for (int group = 0; group < 3; ++group) {
        nested = "(" + nested + ")";
        for (int i = 0; i < 100; ++i) nested += "+1";
    }
    rejects("int main(){return " + nested + ";}", "syntax tree nesting limit");
    return failures ? 1 : 0;
}
