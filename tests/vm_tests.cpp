#include "optimizer.hpp"
#include "vm.hpp"
#include <iostream>
#include <sstream>

using namespace mc;
using std::string;
int tests = 0, failures = 0;

Bytecode compile(const string& source, bool optimized) {
    auto tree = parse(lex(source));
    analyze(tree);
    auto ir = lower(tree);
    if (optimized) optimize(ir);
    return assemble(ir);
}

void run(const string& source, const string& output, Word result,
         const string& error = "", unsigned line = 0, unsigned col = 0,
         std::size_t steps = 1000000, std::size_t frames = 4096) {
    for (bool optimized : {false, true}) {
        ++tests;
        auto program = compile(source, optimized);
        std::ostringstream captured;
        bool pass;
        try {
            auto actual = execute(program, captured, steps, frames);
            pass = error.empty() && actual.result == result && actual.steps > 0;
        } catch (const RuntimeError& e) {
            pass = error == e.what() && (!line || (e.at.line == line && e.at.column == col));
        }
        if (!pass || captured.str() != output) {
            std::cerr << "VM failure at -O" << optimized << " in " << source << "\noutput: " << captured.str() << '\n';
            ++failures;
        }
    }
}

int main() {
    run("int main(){int x=1;int y=x;x=9;return y+x;}", "",10);
    run("int main(){int x=1;while(x<5){x=x+1;}return x;}", "",5);
    run("int f(bool b){int x=7;if(b)x=1;return x;}int main(){return f(true)+f(false);}", "",8);
    run("int f(int n){int x=7;x=n;return x;}int main(){return f(11);}", "",11);
    run("int main(){if(false)print(1/0);return 42;}", "",42);
    run("int main(){int x=1;{int x=2;print(x);}return x;}", "2\n",1);
    run("int f(){print(7);return 9;}int main(){int x=f()*0;x=12;return x;}", "7\n",12);
    run("int main(){int x=0*(1/0);return 0;}", "",0,"division by zero",1,22);
    run("int main(){int x=2147483647+1;x=4;return x;}", "",0,"integer overflow",1,28);
    run("int f(int x){return 0/x;}int main(){return f(0);}", "",0,"division by zero",1,22);
    run("int f(int x){return x/x;}int main(){return f(0);}", "",0,"division by zero",1,22);
    run("int f(int x){return x*1+0;}int main(){return f(-4);}", "",-4);
    run("int main(){bool x=true;bool y=x&&false;print(y);return 0;}", "false\n",0);
    run("int main(){int n=0;while(n<3){print(n);n=n+1;}return n;}", "0\n1\n2\n",3);
    run("int main(){int x=5;print(x);x=6;print(x);return x;}", "5\n6\n",6);
    run("int main(){return 21-4*3;}", "", 9);
    run("int main(){int x;bool b;print(x);print(b);{int x=8;print(x);}return x;}",
        "0\nfalse\n8\n", 0);
    run("int main(){print(-7/3);print(-7%3);print(7%-3);return 1-8;}", "-2\n-1\n1\n",-7);
    run("int main(){print(3>=2);print(3<2);print(2==2);print(1!=1);return 0;}",
        "true\nfalse\ntrue\nfalse\n", 0);
    run("int main(){print(false && (1/0==0));print(true || (1/0==0));return 0;}",
        "false\ntrue\n", 0);
    run("int main(){int i=0;int sum=0;for(;i<5;i=i+1){if(i==1)continue;"
        "if(i==4)break;int j=0;while(true){j=j+1;if(j==1)continue;"
        "sum=sum+i;break;}}return sum;}", "", 5);
    run("int main(){int n=0;for(;;){int a;a=a+1;n=n+a;if(n>=3)break;}return n;}", "", 3);
    run("int main(){return fact(5);}int fact(int n){if(n<=1)return 1;return n*fact(n-1);}",
        "",120);
    run("int fib(int n){if(n<2)return n;return fib(n-1)+fib(n-2);}int main(){return fib(10);}",
        "",55);
    run("int f(int x){print(x);return x;}int sub(int a,int b){return a-b;}"
        "int main(){f(3);return sub(f(8),f(2));}", "3\n8\n2\n",6);
    run("bool even(int n){if(n==0)return true;return odd(n-1);}"
        "bool odd(int n){if(n==0)return false;return even(n-1);}"
        "int main(){print(even(15));return 0;}", "false\n",0);
    run("int main(){print(8);\nint x=1/0;return 0;}", "8\n",0,"division by zero",2,8);
    run("int main(){return 5%0;}", "",0,"remainder by zero");
    run("int main(){return -2147483647-1;}", "",-2147483647-1);
    for (string expr : {"2147483647+1","-2147483647-2","50000*50000",
                        "-(-2147483647-1)","(-2147483647-1)/-1","(-2147483647-1)%-1"})
        run("int main(){return " + expr + ";}", "",0,"integer overflow");
    run("int main(){while(true);return 0;}", "",0,"instruction limit exceeded",0,0,100);
    run("int main(){return main();}", "",0,"call depth limit exceeded",0,0,100,4);
    // The last allowed instruction may finish the program.
    run("int main(){return 5;}", "",5,"",0,0,2);
    run("int main(){return 5;}", "",0,"instruction limit exceeded",1,12,1);
    // A short-circuit result has two possible definitions at the join.
    run("bool mark(int n){print(n);return n>0;}"
        "bool test(bool b){return (b&&mark(1))||mark(2);}"
        "int main(){print(test(true));print(test(false));return 0;}",
        "1\ntrue\n2\ntrue\n",0);
    run("int f(int x){print(x);return x;}"
        "int main(){return f(1)/(f(2)-2)+f(3);}", "1\n2\n",0,"division by zero",1,55);
    string countdown = "int f(int n){if(n==0)return 7;return f(n-1);}int main(){return f(2000);}";
    run(countdown,"",7,"",0,0,100000,2002);
    run(countdown,"",0,"call depth limit exceeded",0,0,100000,2001);
    std::cout << tests << " VM checks, " << failures << " failures\n";
    return failures ? 1 : 0;
}
