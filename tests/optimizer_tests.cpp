#include "optimizer.hpp"
#include <sstream>
#include <iostream>

using namespace mc;

int main() {
    int failed = 0;
    auto expect = [&](const char* source, const char* fragment, bool present) {
        auto root = parse(lex(source));
        analyze(root);
        auto ir = lower(root);
        optimize(ir);
        std::ostringstream out;
        printTac(out, ir);
        if ((out.str().find(fragment) != std::string::npos) != present) {
            ++failed;
            std::cerr << "unexpected optimized IR for " << source << '\n' << out.str();
        }
    };
    expect("int main(){int a=7;int b=a*3;return b+1;}", "function main()\n  return 22\n", true);
    expect("int f(int n){return n*1+0;}int main(){return f(5);}", " * ", false);
    expect("int f(int n){return n*1+0;}int main(){return f(5);}", " + ", false);
    expect("int main(){int x=99;x=5;return x;}", "99", false);
    expect("int main(){int x=4/0;return 1;}", "4 / 0", true);
    expect("int main(){int x=2147483647+1;return 1;}", "2147483647 + 1", true);
    expect("int f(){print(1);return 2;}int main(){return f()*0;}", "call f", true);
    expect("int f(int a){int x=10;x=a;return x;}int main(){return f(3);}", " = 10", false);
    return failed ? 1 : 0;
}
