#include "tac.hpp"
#include <iostream>
#include <sstream>
#include <unordered_set>
using namespace mc;

int failures = 0;
void check(bool ok, const char* label) {
    if (!ok) { std::cerr << "failed: " << label << '\n'; ++failures; }
}
ProgramIR compile(const std::string& source) {
    auto root = parse(lex(source));
    analyze(root);
    auto ir = lower(root);
    for (const auto& fn : ir) {
        std::unordered_set<std::string> labels;
        for (const auto& q : fn.code)
            if (q.op == "label") check(labels.insert(q.result).second, "unique labels");
        for (const auto& q : fn.code)
            if (q.op == "if" || q.op == "goto")
                check(labels.count(q.result) == 1, "valid target");
    }
    return ir;
}
int main() {
    auto basic = compile("int main(){int x=2+3*4;print(x);return 0;}");
    std::ostringstream text, table;
    printTac(text, basic);
    printTac(table, basic, true);
    check(text.str() == "function main()\n  %t0 = 3 * 4\n  %t1 = 2 + %t0\n"
                        "  x#1 = %t1\n  print x#1\n  return 0\n", "evaluation order");
    check(table.str().find("=\t%t1\t\tx#1\n") != std::string::npos, "assignment quadruple");

    auto calls = compile("int id(int x){return x;}int add(int a,int b){return a+b;}"
                         "int main(){return add(id(1),id(2));}");
    const auto& q = calls.back().code;
    check(q.size() == 8 && q.at(4).op == "param" && q.at(4).a == q.at(1).result &&
          q.at(5).a == q.at(3).result && q.at(6).a == "add" && q.at(6).b == "2",
          "nested arguments");
    auto loops = compile("int main(){for(;;){while(true){continue;break;}continue;break;}return 0;}");
    const auto& l = loops.front().code;
    check(l.at(7).result == l.at(3).result && l.at(8).result == l.at(10).result,
          "inner while continue and break");
    check(l.at(11).result == l.at(13).result && l.at(12).result == l.at(15).result,
          "outer for continue and break");
    for (std::string op : {"&&", "||"}) {
        auto guarded = compile("bool f(){return true;} int main(){bool b=true" + op +
                               "f();print(b);return 0;}");
        const auto& g = guarded.back().code;
        check(g.at(0).op == "if" && g.at(1).op == "goto" && g.at(2).op == "label" &&
              g.at(3).op == "call" && g.at(op == "&&" ? 0 : 1).result == g.at(2).result &&
              g.at(op == "&&" ? 1 : 0).result != g.at(2).result, "guard right operand");
        check(g.at(g.size()-2).b == "bool", "print type");
    }
    auto vars = compile("int main(){int x;{bool x;print(x);}return x;}");
    const auto& v = vars.front().code;
    check(v.at(0).a == "0" && v.at(1).a == "false" && v.at(2).a == "x#2" &&
          v.at(3).a == "x#1", "defaults and shadowing");
    return failures ? 1 : 0;
}
