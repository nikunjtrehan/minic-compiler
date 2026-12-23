#include "semantic.hpp"
#include <iostream>
#include <sstream>
using namespace mc;

int failures = 0, checks = 0;
void check(bool ok, const std::string& label) {
    ++checks;
    if (!ok) {
        ++failures;
        std::cerr << "failed: " << label << '\n';
    }
}
void accepts(const std::string& source) {
    auto root = parse(lex(source));
    try {
        analyze(root);
        check(true, source);
    } catch (const Error& e) {
        check(false, source + " => " + e.what());
    }
}
void rejects(const std::string& source, std::string_view expected,
             unsigned line = 0, unsigned column = 0) {
    auto root = parse(lex(source)); // A syntax error must not pass a semantic test.
    try {
        analyze(root);
        check(false, source);
    } catch (const Error& e) {
        check(std::string_view(e.what()).find(expected) != std::string_view::npos &&
              (!line || (line == e.at.line && column == e.at.column)),
              source + " => " + e.what());
    }
}
int main() {
    auto tree = parse(lex("int main(){int x=7; {bool x=x>0;print(x);} return x;}"));
    auto symbols = analyze(tree);
    auto& body = tree.children.at(0).children.back().children;
    auto& inner = body.at(1).children;
    auto& init = inner.at(0).children.at(0);
    check(symbols.size() == 3 && symbols.at(1).scope != symbols.at(2).scope, "distinct scopes");
    check(init.inferred == "bool" && init.children.at(0).symbol == 1, "outer in initializer");
    check(inner.at(1).children.at(0).symbol == 2, "inner in print");
    check(body.at(2).children.at(0).symbol == 1, "outer in return");
    std::ostringstream table;
    printSymbols(table, symbols);
    check(table.str().find("2 2 local bool x") != std::string::npos, "table order");
    accepts("int main(){print(even(2));return 0;}"
            "bool even(int n){if(n==0)return true;else return odd(n-1);}"
            "bool odd(int n){if(n==0)return false;return even(n-1);}");
    accepts("int main(){for(int i=0;i<3;i=i+1){while(true){break;}continue;}"
            "int i; i=2147483647; return i;}");
    accepts("int main(){for(;;)break;bool b; b=!false && true || false;"
            "print(b==true);return -1+2*3/4%5;}");
    accepts("int f(int n){ {int n=n+1;print(n);}return n;}int main(){f(1);return 0;}");
    rejects("bool main(){return false;}", "int main()");
    rejects("int main(int n){return n;}", "int main()");
    rejects("int f(){return 1;}", "missing int main()");
    rejects("int main(){return 0;}int main(){return 1;}", "redeclaration");
    rejects("int main(){\n int x;\n bool x;return 0;}", "first declared at 2:6", 3, 7);
    rejects("int main(){return 0;}int f(int a,int a){return a;}", "redeclaration");
    rejects("int main(){return 0;}int f(int a){int a;return a;}", "redeclaration");
    rejects("int main(){int n=n;return n;}", "undeclared");
    rejects("int main(){{int n=1;}return n;}", "undeclared");
    rejects("int main(){for(int i=0;i<1;i=i+1);return i;}", "undeclared");
    rejects("int main(){\n  absent=1;return 0;}", "undeclared", 2, 3);
    rejects("int main(){return 0;print(missing);}", "undeclared");
    rejects("int main(){return g();}", "undeclared");
    rejects("int main(){int main=2;return main();}", "not callable");
    rejects("int main(){return main;}", "requires a call");
    rejects("int main(){return main(1);}", "expects 0 arguments");
    rejects("int f(bool b){return 0;}int main(){return f(2);}", "expected bool");
    rejects("int main(){if(true)return 0;}", "without returning");
    rejects("int main(){while(true)return 1;}", "without returning");
    rejects("int main(){break;return 0;}", "outside a loop");
    rejects("int main(){for(;;)break;continue;return 0;}", "outside a loop");
    rejects("int main(){int i=false;return i;}", "expected int");
    rejects("int main(){bool b;b=0;return 0;}", "expected bool");
    rejects("int main(){return true;}", "expected int");
    rejects("int main(){if(1);return 0;}", "expected bool");
    rejects("int main(){while(0);return 0;}", "expected bool");
    rejects("int main(){for(;0;);return 0;}", "expected bool");
    rejects("int main(){return 1+false;}", "expected int");
    rejects("int main(){return -true;}", "expected int");
    rejects("int main(){print(!1);return 0;}", "expected bool");
    rejects("int main(){print(true<false);return 0;}", "expected int");
    rejects("int main(){print(false==1);return 0;}", "expected bool");
    rejects("int main(){print(false && 0);return 0;}", "expected bool");
    rejects("int main(){return 2147483648;}", "exceeds");
    std::cout << checks << " semantic checks, " << failures << " failures\n";
    return failures ? 1 : 0;
}
