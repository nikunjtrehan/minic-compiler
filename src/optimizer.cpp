#include "optimizer.hpp"
#include "vm.hpp"
#include <algorithm>
#include <charconv>
#include <unordered_map>
#include <unordered_set>

namespace mc {
namespace {
using std::string;

std::optional<Word> literal(const string& s) {
    if (s == "true") return 1;
    if (s == "false") return 0;
    if (s.empty()) return {};
    Word n;
    auto end = s.data() + s.size();
    auto r = std::from_chars(s.data(), end, n);
    if (r.ec != std::errc{} || r.ptr != end) return {};
    return n;
}

bool boundary(const Quad& q) {
    return q.op == "label" || q.op == "if" || q.op == "goto" || q.op == "return";
}

bool booleanOp(const string& op) {
    return op == "!" || op == "==" || op == "!=" || op == "<" ||
           op == ">" || op == "<=" || op == ">=";
}

void simplify(Quad& q) {
    auto a = literal(q.a), b = literal(q.b);
    string replacement;
    if (a && (b || q.b.empty())) {
        try {
            Word result = calculate(arithmetic(q.op), *a, b.value_or(0), q.at);
            if (booleanOp(q.op)) replacement = result ? "true" : "false";
            else replacement = std::to_string(result);
        } catch (const RuntimeError&) {
            // The VM must decide whether this instruction is reached.
            return;
        }
    } else if (((q.op == "+" || q.op == "-") && b == 0) ||
               ((q.op == "*" || q.op == "/") && b == 1)) {
        replacement = q.a;
    } else if ((q.op == "+" && a == 0) || (q.op == "*" && a == 1)) {
        replacement = q.b;
    } else if (q.op == "*" && (a == 0 || b == 0)) {
        // Any operand call or trapping operation has its own earlier row.
        replacement = "0";
    } else return;
    q = {"=", replacement, {}, q.result, q.at};
}

void propagate(FunctionIR& fn) {
    std::unordered_map<string, string> known;
    auto substitute = [&](string& x) {
        auto it = known.find(x);
        if (it != known.end()) x = it->second;
    };
    for (auto& q : fn.code) {
        if (q.op != "call") {
            substitute(q.a);
            substitute(q.b);
        }
        if (boundary(q)) {
            known.clear();
            continue;
        }
        if (q.result.empty()) continue; // print or param
        if (q.op != "=" && q.op != "call") simplify(q);
        // Calls cannot modify caller slots. Only their result is unknown.
        if (q.op == "=" && literal(q.a)) known[q.result] = q.a;
        else known.erase(q.result);
    }
}

void removeDeadStores(FunctionIR& fn) {
    // Count reads across the entire function, including back edges.
    std::unordered_map<string, std::size_t> reads;
    for (const auto& q : fn.code) {
        if (!q.a.empty()) ++reads[q.a];
        if (!q.b.empty()) ++reads[q.b];
    }
    std::unordered_set<string> overwritten;
    std::vector<Quad> kept;
    for (auto it = fn.code.rbegin(); it != fn.code.rend(); ++it) {
        const auto& q = *it;
        if (boundary(q)) overwritten.clear();
        else if (!q.result.empty()) {
            bool dead = !reads.count(q.result) || overwritten.count(q.result);
            if (dead && (q.op == "=" || booleanOp(q.op))) {
                for (const auto* arg : {&q.a, &q.b})
                    if (!arg->empty() && --reads.at(*arg) == 0) reads.erase(*arg);
                continue;
            }
            overwritten.insert(q.result);
        }
        overwritten.erase(q.a);
        overwritten.erase(q.b);
        kept.push_back(std::move(*it));
    }
    std::reverse(kept.begin(), kept.end());
    fn.code = std::move(kept);
}
}

void optimize(ProgramIR& ir) {
    for (auto& fn : ir) {
        propagate(fn);
        removeDeadStores(fn);
    }
}
}
