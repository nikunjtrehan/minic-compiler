#include "optimizer.hpp"
#include "vm.hpp"
#include <algorithm>
#include <fstream>
#include <iostream>
#include <iterator>

namespace {
using namespace mc;

void inspect(const std::string& source, std::string_view mode, bool optimized) {
    auto tokens = lex(source);
    if (mode == "--tokens") {
        constexpr const char* names[]{"keyword","identifier","integer","operator","punctuation","end"};
        for (const auto& t : tokens)
            std::cout << t.at.line << ':' << t.at.column << ' '
                      << names[static_cast<unsigned>(t.kind)] << ' ' << t.text << '\n';
        return;
    }
    auto tree = parse(tokens);
    if (mode == "--ast") return printTree(std::cout, tree);
    auto symbols = analyze(tree);
    if (mode == "--symbols") return printSymbols(std::cout, symbols);
    if (mode == "--check") {
        std::cout << "OK\n";
        return;
    }
    auto ir = lower(tree);
    if (optimized) optimize(ir);
    if (mode == "--tac" || mode == "--quads") return printTac(std::cout, ir, mode == "--quads");
    auto program = assemble(ir);
    if (mode == "--bytecode") return disassemble(std::cout, program);
    auto result = execute(program, std::cout);
    if (mode == "--stats") {
        std::size_t instructions = 0;
        for (const auto& fn : program.functions) instructions += fn.code.size();
        std::cerr << "instructions=" << instructions << " steps=" << result.steps
                  << " peak_frames=" << result.peakFrames << " result=" << result.result << '\n';
    }
}
}

int main(int argc, char** argv) {
    constexpr std::string_view modes[]{"--tokens","--ast","--symbols","--check",
                                       "--tac","--quads","--bytecode","--run","--stats"};
    const std::string_view level = argc == 4 ? argv[1] : "-O0";
    const std::string_view mode = argc == 3 || argc == 4 ? argv[argc - 2] : "";
    if ((level != "-O0" && level != "-O1") ||
        std::find(std::begin(modes), std::end(modes), mode) == std::end(modes)) {
        std::cerr << "usage: minic [-O0|-O1] MODE FILE\nmodes:";
        for (auto m : modes) std::cerr << ' ' << m;
        std::cerr << '\n';
        return 2;
    }
    const char* path = argv[argc - 1];
    try {
        std::ifstream file(path, std::ios::binary);
        if (!file) {
            std::cerr << "cannot open " << path << '\n';
            return 2;
        }
        std::string source{std::istreambuf_iterator<char>(file), {}};
        inspect(source, mode, level == "-O1");
        // A redirected stream may report a write failure only when flushed.
        if (!std::cout.flush()) {
            std::cerr << "cannot write standard output\n";
            return 2;
        }
    } catch (const std::ios_base::failure&) {
        std::cerr << "cannot read " << path << '\n';
        return 2;
    } catch (const mc::RuntimeError& e) {
        std::cerr << path << ':' << e.at.line << ':' << e.at.column
                  << ": runtime error: " << e.what() << '\n';
        return 3;
    } catch (const mc::Error& e) {
        std::cerr << path << ':' << e.at.line << ':' << e.at.column
                  << ": error: " << e.what() << '\n';
        return 1;
    }
}
