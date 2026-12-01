#pragma once

#include "tokens.hpp"
#include <sstream>
#include <string>

using namespace std;

namespace vision {

MAKE_LINKED_LIST(ProdList, StringList)
MAKE_LINKED_MAP(Grammar, string, ProdList)
MAKE_LINKED_MAP(SetMap, string, StringSet)

inline StringList makeProd(const string& a, const string& b = "", const string& c = "") {
    StringList p;
    p.push_back(a);
    if (!b.empty()) p.push_back(b);
    if (!c.empty()) p.push_back(c);
    return p;
}

inline const Grammar& getLL1ExprGrammar() {
    static Grammar g;
    if (g.empty()) {
        g["E"].push_back(makeProd("T", "E'"));
        g["E'"].push_back(makeProd("+", "T", "E'"));
        g["E'"].push_back(makeProd("-", "T", "E'"));
        g["E'"].push_back(makeProd("ε"));
        g["T"].push_back(makeProd("F", "T'"));
        g["T'"].push_back(makeProd("*", "F", "T'"));
        g["T'"].push_back(makeProd("/", "F", "T'"));
        g["T'"].push_back(makeProd("ε"));
        g["F"].push_back(makeProd("(", "E", ")"));
        g["F"].push_back(makeProd("id"));
        g["F"].push_back(makeProd("num"));
    }
    return g;
}

inline SetMap computeFirst(const Grammar& g) {
    SetMap first;
    for (size_t i = 0; i < g.size(); i++) {
        first[g.entry(i).key] = StringSet();
    }
    bool changed = true;
    while (changed) {
        changed = false;
        for (size_t gi = 0; gi < g.size(); gi++) {
            const string& nt = g.entry(gi).key;
            const ProdList& prods = g.entry(gi).value;
            for (size_t p = 0; p < prods.size(); p++) {
                const StringList& prod = prods[p];
                if (prod.size() == 1 && prod[0] == "ε") {
                    if (first[nt].insert("ε")) changed = true;
                    continue;
                }
                bool nullable = true;
                for (size_t s = 0; s < prod.size(); s++) {
                    const string& sym = prod[s];
                    if (!g.has(sym)) {
                        if (first[nt].insert(sym)) changed = true;
                        nullable = false;
                        break;
                    }
                    const StringSet& fs = first[sym];
                    for (size_t f = 0; f < fs.size(); f++) {
                        if (fs[f] != "ε" && first[nt].insert(fs[f])) changed = true;
                    }
                    if (!fs.contains("ε")) {
                        nullable = false;
                        break;
                    }
                }
                if (nullable && first[nt].insert("ε")) changed = true;
            }
        }
    }
    return first;
}

inline SetMap computeFollow(const Grammar& g, const string& start, const SetMap& first) {
    SetMap follow;
    for (size_t i = 0; i < g.size(); i++) {
        follow[g.entry(i).key] = StringSet();
    }
    follow[start].insert("$");
    bool changed = true;
    while (changed) {
        changed = false;
        for (size_t gi = 0; gi < g.size(); gi++) {
            const string& nt = g.entry(gi).key;
            const ProdList& prods = g.entry(gi).value;
            for (size_t p = 0; p < prods.size(); p++) {
                const StringList& prod = prods[p];
                for (size_t i = 0; i < prod.size(); i++) {
                    const string& sym = prod[i];
                    if (!g.has(sym)) continue;
                    bool trailerNullable = true;
                    for (size_t j = i + 1; j < prod.size(); j++) {
                        const string& t = prod[j];
                        if (!g.has(t)) {
                            if (follow[sym].insert(t)) changed = true;
                            trailerNullable = false;
                            break;
                        }
                        const StringSet* ft = first.findPtr(t);
                        for (size_t f = 0; f < ft->size(); f++) {
                            if ((*ft)[f] != "ε" && follow[sym].insert((*ft)[f])) changed = true;
                        }
                        if (!ft->contains("ε")) {
                            trailerNullable = false;
                            break;
                        }
                    }
                    if (trailerNullable) {
                        const StringSet& fnt = follow[nt];
                        for (size_t f = 0; f < fnt.size(); f++) {
                            if (follow[sym].insert(fnt[f])) changed = true;
                        }
                    }
                }
            }
        }
    }
    return follow;
}

inline string formatGrammarReport() {
    const Grammar& g = getLL1ExprGrammar();
    SetMap first = computeFirst(g);
    SetMap follow = computeFollow(g, "E", first);
    ostringstream os;
    os << "=== LL(1) FIRST & FOLLOW SETS ===\n";
    for (size_t i = 0; i < g.size(); i++) {
        const string& nt = g.entry(i).key;
        os << "  FIRST(" << nt << ") = { ";
        for (size_t k = 0; k < first[nt].size(); k++) os << first[nt][k] << " ";
        os << "}\n  FOLLOW(" << nt << ") = { ";
        for (size_t k = 0; k < follow[nt].size(); k++) os << follow[nt][k] << " ";
        os << "}\n";
    }
    return os.str();
}

} // namespace vision
