#include "lexer.hpp"
#include <iostream>
using namespace mc;

int failures = 0;
void check(bool ok, const char* test) {
    if (!ok) { std::cerr << "failed: " << test << '\n'; ++failures; }
}
void rejects(const char* source, unsigned line, unsigned column) {
    try {
        lex(source);
        check(false, source);
    } catch (const Error& e) {
        check(e.at.line == line && e.at.column == column, source);
    }
}
int main() {
    auto a = lex("int int2 = 17;");
    check(a.size() == 6 && a[0].kind == Kind::Keyword &&
          a[1].kind == Kind::Identifier && a[1].text == "int2" &&
          a[3].kind == Kind::Integer && a[3].at.column == 12 &&
          a[4].kind == Kind::Punctuation && a[5].kind == Kind::End, "declaration");
    auto b = lex("// x\r\n/*y\nz*/ _n / 2");
    check(b.size() == 4 && b[0].at.line == 3 && b[0].at.column == 5 &&
          b[1].text == "/", "comments and division");
    auto c = lex("== != <= >= && || = ! < >");
    check(c.size() == 11 && c[0].text == "==" && c[5].text == "||" &&
          c[6].text == "=", "longest match");
    check(lex("").at(0).kind == Kind::End, "empty input");
    check(lex("// no newline").size() == 1, "comment at EOF");
    rejects("a\n  /*", 2, 3);
    rejects("12abc", 1, 1);
    rejects("x & y", 1, 3);
    rejects("\r\n@", 2, 1);
    return failures ? 1 : 0;
}
