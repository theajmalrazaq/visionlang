#pragma once

// Phase 3 - Bottom-up parsing theory.
// Builds LR(0), SLR(1), CLR(1) and LALR(1) parsing tables for the classic
// expression grammar, shows a shift-reduce parse using the SLR(1) table,
// and an operator-precedence parse.
//
//   0: S' -> E
//   1: E  -> E + T
//   2: E  -> T
//   3: T  -> T * F
//   4: T  -> F
//   5: F  -> ( E )
//   6: F  -> id

#include "grammar_tools.hpp"
#include <sstream>
#include <string>

using namespace std;

namespace vision {

struct LRProd {
    string lhs;
    StringList rhs;
};
MAKE_LINKED_LIST(LRProdList, LRProd)

// An LR item: production number, dot position and (for LR(1)) one lookahead.
struct LRItem {
    int prod;
    int dot;
    string look;   // "" for LR(0) items
};
MAKE_LINKED_LIST(LRItemList, LRItem)
MAKE_LINKED_LIST(LRStateList, LRItemList)

// goto(from, sym) = to
struct LREdge {
    int from;
    string sym;
    int to;
};
MAKE_LINKED_LIST(LREdgeList, LREdge)

class LRTableBuilder {
public:
    LRProdList prods;
    StringList terminals;      // columns of ACTION
    StringList nonTerminals;   // columns of GOTO
    SetMap first;
    SetMap follow;

    LRTableBuilder() {
        addProd("S'", "E");
        addProd("E", "E", "+", "T");
        addProd("E", "T");
        addProd("T", "T", "*", "F");
        addProd("T", "F");
        addProd("F", "(", "E", ")");
        addProd("F", "id");

        terminals.push_back("id");
        terminals.push_back("+");
        terminals.push_back("*");
        terminals.push_back("(");
        terminals.push_back(")");
        terminals.push_back("$");
        nonTerminals.push_back("E");
        nonTerminals.push_back("T");
        nonTerminals.push_back("F");

        computeFirstSets();
        computeFollowSets();
    }

    bool isNonTerminal(const string& s) const {
        if (s == "S'") return true;
        for (size_t i = 0; i < nonTerminals.size(); i++) {
            if (nonTerminals[i] == s) return true;
        }
        return false;
    }

    // ---------- grammar helpers ----------

    void addProd(const string& lhs, const string& a, const string& b = "", const string& c = "") {
        LRProd p;
        p.lhs = lhs;
        p.rhs.push_back(a);
        if (!b.empty()) p.rhs.push_back(b);
        if (!c.empty()) p.rhs.push_back(c);
        prods.push_back(p);
    }

    // This grammar has no empty productions, so FIRST is simple.
    void computeFirstSets() {
        for (size_t i = 0; i < nonTerminals.size(); i++) first[nonTerminals[i]] = StringSet();
        first["S'"] = StringSet();
        bool changed = true;
        while (changed) {
            changed = false;
            for (size_t p = 0; p < prods.size(); p++) {
                const string& head = prods[p].rhs[0];
                if (!isNonTerminal(head)) {
                    if (first[prods[p].lhs].insert(head)) changed = true;
                } else {
                    StringSet copy = first[head];
                    for (size_t k = 0; k < copy.size(); k++) {
                        if (first[prods[p].lhs].insert(copy[k])) changed = true;
                    }
                }
            }
        }
    }

    StringSet firstOfSymbol(const string& sym) {
        if (isNonTerminal(sym)) return first[sym];
        StringSet s;
        s.insert(sym);
        return s;
    }

    void computeFollowSets() {
        for (size_t i = 0; i < nonTerminals.size(); i++) follow[nonTerminals[i]] = StringSet();
        follow["S'"] = StringSet();
        follow["S'"].insert("$");
        bool changed = true;
        while (changed) {
            changed = false;
            for (size_t p = 0; p < prods.size(); p++) {
                const LRProd& pr = prods[p];
                for (size_t i = 0; i < pr.rhs.size(); i++) {
                    const string& b = pr.rhs[i];
                    if (!isNonTerminal(b)) continue;
                    StringSet add;
                    if (i + 1 < pr.rhs.size()) add = firstOfSymbol(pr.rhs[i + 1]);
                    else add = follow[pr.lhs];
                    for (size_t k = 0; k < add.size(); k++) {
                        if (follow[b].insert(add[k])) changed = true;
                    }
                }
            }
        }
    }

    // ---------- items and states ----------

    static bool sameItem(const LRItem& a, const LRItem& b) {
        return a.prod == b.prod && a.dot == b.dot && a.look == b.look;
    }

    static bool hasItem(const LRItemList& list, const LRItem& it) {
        for (size_t i = 0; i < list.size(); i++) {
            if (sameItem(list[i], it)) return true;
        }
        return false;
    }

    static bool hasCore(const LRItemList& list, int prod, int dot) {
        for (size_t i = 0; i < list.size(); i++) {
            if (list[i].prod == prod && list[i].dot == dot) return true;
        }
        return false;
    }

    static bool sameState(const LRItemList& a, const LRItemList& b) {
        if (a.size() != b.size()) return false;
        for (size_t i = 0; i < a.size(); i++) {
            if (!hasItem(b, a[i])) return false;
        }
        return true;
    }

    // Same core = same items when lookaheads are ignored (used by LALR).
    static bool sameCore(const LRItemList& a, const LRItemList& b) {
        for (size_t i = 0; i < a.size(); i++) if (!hasCore(b, a[i].prod, a[i].dot)) return false;
        for (size_t i = 0; i < b.size(); i++) if (!hasCore(a, b[i].prod, b[i].dot)) return false;
        return true;
    }

    // Symbol right after the dot ("" if the dot is at the end).
    string nextSymbol(const LRItem& it) const {
        const StringList& rhs = prods[it.prod].rhs;
        if (it.dot < (int)rhs.size()) return rhs[it.dot];
        return "";
    }

    // CLOSURE(I): for every item A -> a . B b (, x) add B -> . g (, every y in FIRST(b x)).
    LRItemList closure(const LRItemList& start, bool lr1) {
        LRItemList items = start;
        for (size_t i = 0; i < items.size(); i++) {      // items grows while we loop
            LRItem it = items[i];
            string b = nextSymbol(it);
            if (b.empty() || !isNonTerminal(b)) continue;

            StringSet looks;
            if (lr1) {
                const StringList& rhs = prods[it.prod].rhs;
                if (it.dot + 1 < (int)rhs.size()) looks = firstOfSymbol(rhs[it.dot + 1]);
                else looks.insert(it.look);
            } else {
                looks.insert("");
            }

            for (size_t p = 0; p < prods.size(); p++) {
                if (prods[p].lhs != b) continue;
                for (size_t k = 0; k < looks.size(); k++) {
                    LRItem n;
                    n.prod = (int)p;
                    n.dot = 0;
                    n.look = looks[k];
                    if (!hasItem(items, n)) items.push_back(n);
                }
            }
        }
        return items;
    }

    // GOTO(I, X): move the dot over X, then take the closure.
    LRItemList gotoState(const LRItemList& state, const string& x, bool lr1) {
        LRItemList moved;
        for (size_t i = 0; i < state.size(); i++) {
            if (nextSymbol(state[i]) == x) {
                LRItem n = state[i];
                n.dot++;
                moved.push_back(n);
            }
        }
        if (moved.empty()) return moved;
        return closure(moved, lr1);
    }

    // Canonical collection of LR(0) (lr1 = false) or LR(1) (lr1 = true) item sets.
    void buildCollection(bool lr1, LRStateList& states, LREdgeList& edges) {
        LRItem startItem;
        startItem.prod = 0;
        startItem.dot = 0;
        startItem.look = lr1 ? "$" : "";
        LRItemList start;
        start.push_back(startItem);
        states.push_back(closure(start, lr1));

        StringList symbols;
        for (size_t i = 0; i < terminals.size(); i++) if (terminals[i] != "$") symbols.push_back(terminals[i]);
        for (size_t i = 0; i < nonTerminals.size(); i++) symbols.push_back(nonTerminals[i]);

        for (size_t s = 0; s < states.size(); s++) {     // states grows while we loop
            for (size_t k = 0; k < symbols.size(); k++) {
                LRItemList next = gotoState(states[s], symbols[k], lr1);
                if (next.empty()) continue;
                int target = -1;
                for (size_t j = 0; j < states.size(); j++) {
                    if (sameState(states[j], next)) { target = (int)j; break; }
                }
                if (target == -1) {
                    states.push_back(next);
                    target = (int)states.size() - 1;
                }
                LREdge e;
                e.from = (int)s;
                e.sym = symbols[k];
                e.to = target;
                edges.push_back(e);
            }
        }
    }

    // ---------- tables ----------

    enum TableKind { TABLE_LR0, TABLE_SLR, TABLE_LR1 };

    // Put an action in a cell; a second, different action is a conflict.
    static void setAction(StringMap& table, const string& key, const string& value, int& conflicts) {
        const string* old = table.findPtr(key);
        if (old == nullptr) {
            table[key] = value;
        } else if (*old != value && old->find(value) == string::npos) {
            table[key] = *old + "/" + value;
            conflicts++;
        }
    }

    static string cellKey(int state, const string& sym) { return to_string(state) + "|" + sym; }

    int buildTable(const LRStateList& states, const LREdgeList& edges, TableKind kind,
                   StringMap& action, StringMap& gotoTable) {
        int conflicts = 0;
        for (size_t i = 0; i < edges.size(); i++) {
            const LREdge& e = edges[i];
            if (isNonTerminal(e.sym)) gotoTable[cellKey(e.from, e.sym)] = to_string(e.to);
            else setAction(action, cellKey(e.from, e.sym), "s" + to_string(e.to), conflicts);
        }
        for (size_t s = 0; s < states.size(); s++) {
            const LRItemList& items = states[s];
            for (size_t i = 0; i < items.size(); i++) {
                const LRItem& it = items[i];
                if (!nextSymbol(it).empty()) continue;            // dot not at the end
                if (it.prod == 0) {
                    setAction(action, cellKey((int)s, "$"), "acc", conflicts);
                    continue;
                }
                string r = "r" + to_string(it.prod);
                if (kind == TABLE_LR0) {                          // reduce on every terminal
                    for (size_t t = 0; t < terminals.size(); t++) setAction(action, cellKey((int)s, terminals[t]), r, conflicts);
                } else if (kind == TABLE_SLR) {                   // reduce on FOLLOW(A)
                    const StringSet& f = follow[prods[it.prod].lhs];
                    for (size_t t = 0; t < f.size(); t++) setAction(action, cellKey((int)s, f[t]), r, conflicts);
                } else {                                          // reduce on the item's lookahead
                    setAction(action, cellKey((int)s, it.look), r, conflicts);
                }
            }
        }
        return conflicts;
    }

    // ---------- printing ----------

    string formatProd(int p) const {
        string s = prods[p].lhs + " ->";
        for (size_t i = 0; i < prods[p].rhs.size(); i++) s += " " + prods[p].rhs[i];
        return s;
    }

    // Prints items; LR(1) items with the same core are shown together: [E -> E . + T , $/+]
    string formatState(const LRItemList& items) const {
        ostringstream os;
        for (size_t i = 0; i < items.size(); i++) {
            bool printedBefore = false;
            for (size_t j = 0; j < i; j++) {
                if (items[j].prod == items[i].prod && items[j].dot == items[i].dot) printedBefore = true;
            }
            if (printedBefore) continue;

            const LRProd& p = prods[items[i].prod];
            os << "      [" << p.lhs << " ->";
            for (size_t k = 0; k < p.rhs.size(); k++) {
                if ((int)k == items[i].dot) os << " .";
                os << " " << p.rhs[k];
            }
            if (items[i].dot == (int)p.rhs.size()) os << " .";
            if (!items[i].look.empty()) {
                os << " , ";
                bool firstLook = true;
                for (size_t j = i; j < items.size(); j++) {
                    if (items[j].prod == items[i].prod && items[j].dot == items[i].dot) {
                        if (!firstLook) os << "/";
                        os << items[j].look;
                        firstLook = false;
                    }
                }
            }
            os << "]\n";
        }
        return os.str();
    }

    static string pad(const string& s, size_t width) {
        string r = s;
        while (r.size() < width) r += " ";
        return r;
    }

    string formatTable(size_t stateCount, StringMap& action, StringMap& gotoTable, const string& prefix = "I") const {
        ostringstream os;
        os << "    " << pad("State", 7) << "| ";
        for (size_t t = 0; t < terminals.size(); t++) os << pad(terminals[t], 8);
        os << "| ";
        for (size_t n = 0; n < nonTerminals.size(); n++) os << pad(nonTerminals[n], 4);
        os << "\n    " << string(7 + 2 + terminals.size() * 8 + 2 + nonTerminals.size() * 4, '-') << "\n";
        for (size_t s = 0; s < stateCount; s++) {
            os << "    " << pad(prefix + to_string(s), 7) << "| ";
            for (size_t t = 0; t < terminals.size(); t++) {
                const string* v = action.findPtr(cellKey((int)s, terminals[t]));
                os << pad(v ? *v : ".", 8);
            }
            os << "| ";
            for (size_t n = 0; n < nonTerminals.size(); n++) {
                const string* v = gotoTable.findPtr(cellKey((int)s, nonTerminals[n]));
                os << pad(v ? *v : ".", 4);
            }
            os << "\n";
        }
        return os.str();
    }

    // Shift-reduce parse of "id + id * id" with a finished table.
    string shiftReduceTrace(StringMap& action, StringMap& gotoTable) {
        StringList input;
        input.push_back("id"); input.push_back("+"); input.push_back("id");
        input.push_back("*"); input.push_back("id"); input.push_back("$");

        IntList stateStack;
        StringList symbolStack;
        stateStack.push_back(0);
        size_t ip = 0;

        ostringstream os;
        os << "    " << pad("Stack", 34) << pad("Input", 16) << "Action\n";
        for (int step = 0; step < 50; step++) {
            string stackText = "0";
            for (size_t i = 0; i < symbolStack.size(); i++) {
                stackText += " " + symbolStack[i] + " " + to_string(stateStack[i + 1]);
            }
            string inputText;
            for (size_t i = ip; i < input.size(); i++) inputText += input[i] + " ";

            int s = stateStack.back();
            const string* act = action.findPtr(cellKey(s, input[ip]));
            os << "    " << pad(stackText, 34) << pad(inputText, 16);
            if (act == nullptr) { os << "ERROR\n"; break; }
            const string& a = *act;
            if (a == "acc") { os << "accept\n"; break; }
            if (a[0] == 's') {
                os << "shift " << input[ip] << ", goto I" << a.substr(1) << "\n";
                symbolStack.push_back(input[ip]);
                stateStack.push_back(stoi(a.substr(1)));
                ip++;
            } else {
                int p = stoi(a.substr(1));
                for (size_t k = 0; k < prods[p].rhs.size(); k++) {
                    symbolStack.pop_back();
                    stateStack.pop_back();
                }
                int top = stateStack.back();
                int next = stoi(gotoTable[cellKey(top, prods[p].lhs)]);
                symbolStack.push_back(prods[p].lhs);
                stateStack.push_back(next);
                os << "reduce by " << formatProd(p) << "\n";
            }
        }
        return os.str();
    }

    // ---------- operator-precedence parsing ----------

    // Precedence relation between terminal a (stack top) and b (input).
    // '<' = shift (a yields to b), '>' = reduce (a takes precedence), '=' = match, ' ' = error.
    static char precedence(const string& a, const string& b) {
        static const char* order[6] = {"id", "+", "*", "(", ")", "$"};
        static const char table[6][7] = {
            //  id   +    *    (    )    $
            {  ' ', '>', '>', ' ', '>', '>' },   // id
            {  '<', '>', '<', '<', '>', '>' },   // +
            {  '<', '>', '>', '<', '>', '>' },   // *
            {  '<', '<', '<', '<', '=', ' ' },   // (
            {  ' ', '>', '>', ' ', '>', '>' },   // )
            {  '<', '<', '<', '<', ' ', ' ' },   // $
        };
        int r = -1, c = -1;
        for (int i = 0; i < 6; i++) {
            if (a == order[i]) r = i;
            if (b == order[i]) c = i;
        }
        if (r == -1 || c == -1) return ' ';
        return table[r][c];
    }

    string operatorPrecedenceReport() {
        ostringstream os;
        static const char* order[6] = {"id", "+", "*", "(", ")", "$"};
        os << "  Precedence relations (row = stack top, column = input):\n";
        os << "        ";
        for (int c = 0; c < 6; c++) os << pad(order[c], 4);
        os << "\n";
        for (int r = 0; r < 6; r++) {
            os << "    " << pad(order[r], 4);
            for (int c = 0; c < 6; c++) {
                char rel = precedence(order[r], order[c]);
                os << pad(rel == ' ' ? "." : string(1, rel), 4);
            }
            os << "\n";
        }

        // Parse "id + id * id": shift on < or =, reduce (pop a handle) on >.
        StringList input;
        input.push_back("id"); input.push_back("+"); input.push_back("id");
        input.push_back("*"); input.push_back("id"); input.push_back("$");
        StringList stack;
        stack.push_back("$");
        size_t ip = 0;

        os << "\n  Operator-precedence parse of: id + id * id\n";
        os << "    " << pad("Stack (terminals)", 22) << pad("Input", 16) << "Action\n";
        for (int step = 0; step < 50; step++) {
            string stackText;
            for (size_t i = 0; i < stack.size(); i++) stackText += stack[i] + " ";
            string inputText;
            for (size_t i = ip; i < input.size(); i++) inputText += input[i] + " ";
            os << "    " << pad(stackText, 22) << pad(inputText, 16);

            string top = stack.back();     // copies: the stack changes below
            string in = input[ip];
            if (top == "$" && in == "$") { os << "accept\n"; break; }
            char rel = precedence(top, in);
            if (rel == '<' || rel == '=') {
                os << "shift (" << top << " " << rel << " " << in << ")\n";
                stack.push_back(in);
                ip++;
            } else if (rel == '>') {
                // pop until the terminal below is '<' the one just popped
                string handle;
                string popped;
                do {
                    popped = stack.back();
                    stack.pop_back();
                    handle = popped + (handle.empty() ? "" : " " + handle);
                } while (precedence(stack.back(), popped) != '<');
                os << "reduce handle [" << handle << "] (" << top << " > " << in << ")\n";
            } else {
                os << "ERROR\n";
                break;
            }
        }
        return os.str();
    }

    // ---------- full report ----------

    string report() {
        ostringstream os;
        os << "\n=== BOTTOM-UP PARSING: LR(0), SLR(1), CLR(1), LALR(1) ===\n";
        os << "  Augmented grammar:\n";
        for (size_t p = 0; p < prods.size(); p++) os << "    " << p << ": " << formatProd((int)p) << "\n";
        os << "  FOLLOW(E) = { ";
        for (size_t k = 0; k < follow["E"].size(); k++) os << follow["E"][k] << " ";
        os << "}  FOLLOW(T) = FOLLOW(F) = { ";
        for (size_t k = 0; k < follow["T"].size(); k++) os << follow["T"][k] << " ";
        os << "}\n";

        // LR(0) items + LR(0) table + SLR(1) table (same item sets)
        LRStateList lr0;
        LREdgeList lr0Edges;
        buildCollection(false, lr0, lr0Edges);
        os << "\n  Canonical LR(0) item sets (" << lr0.size() << " states):\n";
        for (size_t s = 0; s < lr0.size(); s++) {
            os << "    I" << s << ":\n" << formatState(lr0[s]);
        }
        os << "  GOTO edges:";
        for (size_t i = 0; i < lr0Edges.size(); i++) {
            if (i % 6 == 0) os << "\n   ";
            os << " I" << lr0Edges[i].from << " -" << lr0Edges[i].sym << "-> I" << lr0Edges[i].to << ";";
        }
        os << "\n";

        StringMap a0, g0;
        int c0 = buildTable(lr0, lr0Edges, TABLE_LR0, a0, g0);
        os << "\n  LR(0) table (reduce on every terminal):\n" << formatTable(lr0.size(), a0, g0);
        os << "  LR(0) conflicts: " << c0 << (c0 ? "  -> NOT LR(0) (shift/reduce conflicts shown as sX/rY)\n" : "  -> grammar is LR(0)\n");

        StringMap a1, g1;
        int c1 = buildTable(lr0, lr0Edges, TABLE_SLR, a1, g1);
        os << "\n  SLR(1) table (reduce A -> a only on FOLLOW(A)):\n" << formatTable(lr0.size(), a1, g1);
        os << "  SLR(1) conflicts: " << c1 << (c1 ? "  -> NOT SLR(1)\n" : "  -> grammar is SLR(1)\n");

        // LR(1) items + CLR(1) table
        LRStateList lr1;
        LREdgeList lr1Edges;
        buildCollection(true, lr1, lr1Edges);
        os << "\n  Canonical LR(1) item sets (" << lr1.size() << " states):\n";
        for (size_t s = 0; s < lr1.size(); s++) {
            os << "    I" << s << ":\n" << formatState(lr1[s]);
        }
        StringMap a2, g2;
        int c2 = buildTable(lr1, lr1Edges, TABLE_LR1, a2, g2);
        os << "\n  CLR(1) table (reduce only on the item's lookahead):\n" << formatTable(lr1.size(), a2, g2);
        os << "  CLR(1) conflicts: " << c2 << (c2 ? "  -> NOT LR(1)\n" : "  -> grammar is LR(1)\n");

        // LALR(1): merge LR(1) states that have the same core
        IntList groupOf;                 // LR(1) state -> LALR state
        LRStateList lalr;
        for (size_t s = 0; s < lr1.size(); s++) {
            int g = -1;
            for (size_t j = 0; j < lalr.size(); j++) {
                if (sameCore(lalr[j], lr1[s])) { g = (int)j; break; }
            }
            if (g == -1) {
                lalr.push_back(lr1[s]);
                g = (int)lalr.size() - 1;
            } else {
                for (size_t k = 0; k < lr1[s].size(); k++) {
                    if (!hasItem(lalr[g], lr1[s][k])) lalr[g].push_back(lr1[s][k]);
                }
            }
            groupOf.push_back(g);
        }
        LREdgeList lalrEdges;
        for (size_t i = 0; i < lr1Edges.size(); i++) {
            LREdge e;
            e.from = groupOf[lr1Edges[i].from];
            e.sym = lr1Edges[i].sym;
            e.to = groupOf[lr1Edges[i].to];
            bool dup = false;
            for (size_t j = 0; j < lalrEdges.size(); j++) {
                if (lalrEdges[j].from == e.from && lalrEdges[j].sym == e.sym) dup = true;
            }
            if (!dup) lalrEdges.push_back(e);
        }
        os << "\n  LALR(1): merge LR(1) states with the same core (" << lr1.size() << " -> " << lalr.size() << " states):\n";
        for (size_t g = 0; g < lalr.size(); g++) {
            string members;
            int count = 0;
            for (size_t s = 0; s < groupOf.size(); s++) {
                if (groupOf[s] == (int)g) {
                    members += (count ? " + I" : "I") + to_string(s);
                    count++;
                }
            }
            if (count > 1) os << "    L" << g << " = " << members << "\n";
        }
        StringMap a3, g3;
        int c3 = buildTable(lalr, lalrEdges, TABLE_LR1, a3, g3);
        os << "\n  LALR(1) table (states numbered L0..):\n" << formatTable(lalr.size(), a3, g3, "L");
        os << "  LALR(1) conflicts: " << c3 << (c3 ? "  -> NOT LALR(1)\n" : "  -> grammar is LALR(1)\n");

        os << "\n=== SHIFT-REDUCE PARSE (SLR(1) table) of: id + id * id ===\n";
        os << shiftReduceTrace(a1, g1);

        os << "\n=== OPERATOR-PRECEDENCE PARSING ===\n";
        os << operatorPrecedenceReport();
        return os.str();
    }
};

inline string formatLRReport() {
    LRTableBuilder builder;
    return builder.report();
}

} // namespace vision
