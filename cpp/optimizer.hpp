#pragma once

#include "tac.hpp"
#include <cctype>
#include <string>

using namespace std;

namespace vision {

struct BasicBlock {
    int id;
    string label;
    TACList instrs;
    IntList succs;
};

MAKE_LINKED_LIST(BasicBlockList, BasicBlock)

struct OptimizationReport {
    size_t originalCount = 0;
    size_t optimizedCount = 0;
    BasicBlockList blocks;
    StringList appliedPasses;
    TACList optimizedTac;
};

class TACOptimizer {
    TACList original_;
    StringList passesLog_;

    static bool isIntLit(const string& s) {
        if (s.empty()) return false;
        size_t i = (s[0] == '-') ? 1 : 0;
        if (i >= s.size()) return false;
        for (; i < s.size(); i++) if (!isdigit((unsigned char)s[i])) return false;
        return true;
    }

    static bool isBoolLit(const string& s) { return s == "true" || s == "false"; }

    static bool isTemp(const string& s) {
        if (s.size() < 2 || s[0] != 't') return false;
        for (size_t i = 1; i < s.size(); i++) if (!isdigit((unsigned char)s[i])) return false;
        return true;
    }

    static string evalBinop(const string& op, const string& a, const string& b, bool& ok) {
        ok = false;
        if (isIntLit(a) && isIntLit(b)) {
            long long x = stoll(a), y = stoll(b);
            ok = true;
            if (op == "+") return to_string(x + y);
            if (op == "-") return to_string(x - y);
            if (op == "*") return to_string(x * y);
            if (op == "/" && y != 0) return to_string(x / y);
            if (op == "%" && y != 0) return to_string(x % y);
            if (op == ">") return (x > y) ? "true" : "false";
            if (op == "<") return (x < y) ? "true" : "false";
            if (op == ">=") return (x >= y) ? "true" : "false";
            if (op == "<=") return (x <= y) ? "true" : "false";
            if (op == "==") return (x == y) ? "true" : "false";
            if (op == "!=") return (x != y) ? "true" : "false";
            ok = false;
        } else if (isBoolLit(a) && isBoolLit(b)) {
            bool x = (a == "true"), y = (b == "true");
            ok = true;
            if (op == "and") return (x && y) ? "true" : "false";
            if (op == "or") return (x || y) ? "true" : "false";
            if (op == "==") return (x == y) ? "true" : "false";
            if (op == "!=") return (x != y) ? "true" : "false";
            ok = false;
        }
        return "";
    }

    static string substituteVal(const StringMap& env, const string& v, int& propCount) {
        const string* p = env.findPtr(v);
        if (p) {
            propCount++;
            return *p;
        }
        return v;
    }

    static void invalidateEnv(StringMap& env, const string& name) {
        for (size_t i = env.size(); i-- > 0;) {
            if (env.entry(i).key == name || env.entry(i).value == name) {
                env.eraseAt(i);
            }
        }
    }

    // A CSE key looks like "op|arg1|arg2". This checks if 'name' is arg1 or arg2.
    static bool keyUsesName(const string& key, const string& name) {
        size_t p1 = key.find('|');
        if (p1 == string::npos) return false;
        size_t p2 = key.find('|', p1 + 1);
        if (p2 == string::npos) return false;
        string a = key.substr(p1 + 1, p2 - p1 - 1);
        string b = key.substr(p2 + 1);
        return a == name || b == name;
    }

    // When 'name' gets a new value, every saved expression that reads 'name'
    // (or was stored in 'name') is no longer valid, so remove it.
    static void invalidateExprTable(StringMap& table, const string& name) {
        for (size_t i = table.size(); i-- > 0;) {
            const string& key = table.entry(i).key;
            const string& value = table.entry(i).value;
            if (key == name || value == name || keyUsesName(key, name)) {
                table.eraseAt(i);
            }
        }
    }

    TACList constantFolding(const TACList& code) {
        TACList out;
        int folded = 0;
        for (size_t i = 0; i < code.size(); i++) {
            const TACInstr& ins = code[i];
            if (ins.op == "BINOP") {
                bool ok = false;
                string res = evalBinop(ins.binOp, ins.arg1, ins.arg2, ok);
                if (ok) {
                    out.push_back({"ASSIGN", res, "", "", ins.result});
                    folded++;
                    continue;
                }
            } else if (ins.op == "UNARY") {
                if (ins.arg1 == "-" && isIntLit(ins.arg2)) {
                    out.push_back({"ASSIGN", to_string(-stoll(ins.arg2)), "", "", ins.result});
                    folded++;
                    continue;
                }
                if (ins.arg1 == "not" && isBoolLit(ins.arg2)) {
                    out.push_back({"ASSIGN", (ins.arg2 == "true" ? "false" : "true"), "", "", ins.result});
                    folded++;
                    continue;
                }
            }
            out.push_back(ins);
        }
        if (folded) passesLog_.push_back("Constant Folding: folded " + to_string(folded) + " expression(s)");
        return out;
    }

    TACList propagation(const TACList& code) {
        TACList out;
        StringMap env;
        int prop = 0;

        for (size_t i = 0; i < code.size(); i++) {
            TACInstr ins = code[i];
            if (ins.op == "LABEL" || ins.op == "FUNC_BEGIN" || ins.op == "FUNC_END" || ins.op == "CALL") {
                env.clear();
                out.push_back(ins);
                continue;
            }
            if (ins.op == "GOTO") { out.push_back(ins); continue; }
            if (ins.op == "IF_FALSE" || ins.op == "IF_TRUE") {
                ins.arg1 = substituteVal(env, ins.arg1, prop);
                out.push_back(ins);
                continue;
            }
            if (ins.op == "ASSIGN") {
                ins.arg1 = substituteVal(env, ins.arg1, prop);
                out.push_back(ins);
                invalidateEnv(env, ins.result);
                if (!ins.arg1.empty() && ins.arg1[0] != '"' && ins.arg1[0] != '\'') env[ins.result] = ins.arg1;
                continue;
            }
            if (ins.op == "BINOP") {
                ins.arg1 = substituteVal(env, ins.arg1, prop);
                ins.arg2 = substituteVal(env, ins.arg2, prop);
                out.push_back(ins);
                invalidateEnv(env, ins.result);
                continue;
            }
            if (ins.op == "UNARY") {
                ins.arg2 = substituteVal(env, ins.arg2, prop);
                out.push_back(ins);
                invalidateEnv(env, ins.result);
                continue;
            }
            if (ins.op == "PARAM" || ins.op == "SHOW" || ins.op == "RETURN") {
                if (!ins.arg1.empty()) ins.arg1 = substituteVal(env, ins.arg1, prop);
                out.push_back(ins);
                continue;
            }
            if (ins.op == "ARR_STORE") {
                ins.arg1 = substituteVal(env, ins.arg1, prop);
                ins.arg2 = substituteVal(env, ins.arg2, prop);
                out.push_back(ins);
                continue;
            }
            if (ins.op == "ARR_LOAD") {
                ins.arg2 = substituteVal(env, ins.arg2, prop);
                out.push_back(ins);
                invalidateEnv(env, ins.result);
                continue;
            }
            if (ins.op == "ASK") invalidateEnv(env, ins.result);
            out.push_back(ins);
        }
        if (prop) passesLog_.push_back("Constant & Copy Propagation: substituted " + to_string(prop) + " operand(s)");
        return out;
    }

    TACList cse(const TACList& code) {
        TACList out;
        StringMap exprTable;
        int elim = 0;
        for (size_t i = 0; i < code.size(); i++) {
            const TACInstr& ins = code[i];
            if (ins.op == "LABEL" || ins.op == "FUNC_BEGIN" || ins.op == "FUNC_END" ||
                ins.op == "GOTO" || ins.op == "IF_FALSE" || ins.op == "IF_TRUE" || ins.op == "CALL") {
                exprTable.clear();
                out.push_back(ins);
                continue;
            }
            if (ins.op == "BINOP") {
                string key = ins.binOp + "|" + ins.arg1 + "|" + ins.arg2;
                const string* prev = exprTable.findPtr(key);
                if (prev) {
                    out.push_back({"ASSIGN", *prev, "", "", ins.result});
                    elim++;
                    continue;
                }
                invalidateExprTable(exprTable, ins.result);
                // Do not remember "x = x + 1" style results (x changed, so the key is stale).
                if (ins.result != ins.arg1 && ins.result != ins.arg2) exprTable[key] = ins.result;
            } else if (!ins.result.empty()) {
                invalidateExprTable(exprTable, ins.result);
            }
            out.push_back(ins);
        }
        if (elim) passesLog_.push_back("Common Subexpression Elimination (CSE): eliminated " + to_string(elim) + " op(s)");
        return out;
    }

    TACList strengthReduction(const TACList& code) {
        TACList out;
        int red = 0;
        for (size_t i = 0; i < code.size(); i++) {
            const TACInstr& ins = code[i];
            if (ins.op == "BINOP") {
                if (ins.binOp == "*" && ins.arg2 == "2") {
                    out.push_back({"BINOP", ins.arg1, ins.arg1, "+", ins.result});
                    red++; continue;
                }
                if (ins.binOp == "*" && ins.arg2 == "1") {
                    out.push_back({"ASSIGN", ins.arg1, "", "", ins.result});
                    red++; continue;
                }
                if (ins.binOp == "+" && ins.arg2 == "0") {
                    out.push_back({"ASSIGN", ins.arg1, "", "", ins.result});
                    red++; continue;
                }
            }
            out.push_back(ins);
        }
        if (red) passesLog_.push_back("Strength Reduction: simplified " + to_string(red) + " op(s)");
        return out;
    }

    TACList deadCodeElimination(const TACList& code) {
        StringSet used;
        for (size_t i = 0; i < code.size(); i++) {
            if (!code[i].arg1.empty()) used.insert(code[i].arg1);
            if (!code[i].arg2.empty()) used.insert(code[i].arg2);
        }
        TACList out;
        int rem = 0;
        for (size_t i = 0; i < code.size(); i++) {
            const TACInstr& ins = code[i];
            if ((ins.op == "ASSIGN" || ins.op == "BINOP" || ins.op == "UNARY" || ins.op == "ARR_LOAD") &&
                isTemp(ins.result) && !used.contains(ins.result)) {
                rem++; continue;
            }
            out.push_back(ins);
        }
        if (rem) passesLog_.push_back("Dead-Code Elimination: removed " + to_string(rem) + " dead temporary(s)");
        return out;
    }

    BasicBlockList buildCFG(const TACList& code) {
        BasicBlockList blocks;
        BasicBlock cur;
        cur.id = 0;
        cur.label = "B0_entry";
        StringIntMap lblToBlk;

        for (size_t i = 0; i < code.size(); i++) {
            const TACInstr& ins = code[i];
            if (ins.op == "LABEL" || ins.op == "FUNC_BEGIN") {
                if (!cur.instrs.empty()) blocks.push_back(cur);
                int bid = (int)blocks.size();
                cur = BasicBlock();
                cur.id = bid;
                cur.label = ins.result;
                cur.instrs.push_back(ins);
                lblToBlk[ins.result] = bid;
            } else {
                cur.instrs.push_back(ins);
                if (ins.op == "GOTO" || ins.op == "IF_FALSE" || ins.op == "IF_TRUE" || ins.op == "RETURN" || ins.op == "FUNC_END") {
                    blocks.push_back(cur);
                    int bid = (int)blocks.size();
                    cur = BasicBlock();
                    cur.id = bid;
                    cur.label = "B" + to_string(bid);
                }
            }
        }
        if (!cur.instrs.empty()) blocks.push_back(cur);

        for (size_t i = 0; i < blocks.size(); i++) {
            if (blocks[i].instrs.empty()) continue;
            const TACInstr& last = blocks[i].instrs.back();
            if (last.op == "GOTO") {
                if (lblToBlk.has(last.result)) blocks[i].succs.push_back(lblToBlk[last.result]);
            } else if (last.op == "IF_FALSE" || last.op == "IF_TRUE") {
                if (lblToBlk.has(last.result)) blocks[i].succs.push_back(lblToBlk[last.result]);
                if (i + 1 < blocks.size()) blocks[i].succs.push_back((int)i + 1);
            } else if (last.op != "RETURN" && last.op != "FUNC_END") {
                if (i + 1 < blocks.size()) blocks[i].succs.push_back((int)i + 1);
            }
        }
        return blocks;
    }

public:
    explicit TACOptimizer(const TACList& instrs) : original_(instrs) {}

    OptimizationReport optimize() {
        TACList code = original_;
        for (int i = 0; i < 3; i++) {
            code = constantFolding(code);
            code = propagation(code);
            code = cse(code);
            code = strengthReduction(code);
            code = deadCodeElimination(code);
        }
        OptimizationReport rep;
        rep.originalCount = original_.size();
        rep.optimizedCount = code.size();
        rep.blocks = buildCFG(code);
        rep.appliedPasses = passesLog_;
        rep.optimizedTac = code;
        return rep;
    }
};

} // namespace vision
