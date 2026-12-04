#pragma once

#include "dag.hpp"
#include "tac.hpp"
#include <cctype>
#include <sstream>
#include <string>

using namespace std;

namespace vision {

struct TargetInstr {
    string opcode;
    StringList operands;
    int cost = 1;

    string format() const {
        if (opcode == "LABEL") return operands[0] + ":";
        if (opcode == "FUNC") return "\n.func " + operands[0];
        if (opcode == "ENDFUNC") return ".endfunc " + operands[0];
        ostringstream os;
        os << "  " << opcode;
        if (!operands.empty()) {
            for (size_t k = opcode.size(); k < 8; k++) os << ' ';
            for (size_t i = 0; i < operands.size(); i++) {
                if (i) os << ", ";
                os << operands[i];
            }
        }
        return os.str();
    }
};

MAKE_LINKED_LIST(TargetList, TargetInstr)

struct TargetResult {
    TargetList code;
    int totalCost = 0;
};

class RegisterAllocator {
    StringMap varToReg_;
    string regToVar_[8];
    bool pinned_[8] = {false, false, false, false, false, false, false, false};
    int cursor_ = 0;

    static string regName(int idx) {
        return "R" + to_string(idx);
    }

public:
    // Name that lost its register in the last getReg() call ("" if none).
    // The code generator must save it to memory if it is still needed.
    string lastEvicted;

    void reset() {
        varToReg_.clear();
        for (int i = 0; i < 8; i++) regToVar_[i] = "";
        unpinAll();
        cursor_ = 0;
        lastEvicted = "";
    }

    // A pinned register is in use by the current instruction and must not be taken.
    void pin(const string& reg) { pinned_[stoi(reg.substr(1))] = true; }
    void unpinAll() { for (int i = 0; i < 8; i++) pinned_[i] = false; }

    bool hasVar(const string& name) const { return varToReg_.has(name); }

    string getReg(const string& name) {
        lastEvicted = "";
        const string* found = varToReg_.findPtr(name);
        if (found) return *found;
        for (int i = 0; i < 8; i++) {
            if (regToVar_[i].empty()) {
                regToVar_[i] = name;
                varToReg_[name] = regName(i);
                return regName(i);
            }
        }
        // All registers full: take the next one (round robin) that is not pinned.
        int idx = cursor_ % 8;
        for (int tries = 0; tries < 8; tries++) {
            idx = cursor_ % 8;
            cursor_++;
            if (!pinned_[idx]) break;
        }
        if (!regToVar_[idx].empty()) {
            lastEvicted = regToVar_[idx];
            varToReg_.eraseKey(regToVar_[idx]);
        }
        regToVar_[idx] = name;
        varToReg_[name] = regName(idx);
        return regName(idx);
    }
};

// Working state while generating code from one basic-block DAG.
struct DagGenState {
    const BlockDAG* dag;
    TargetResult* res;
    int* regOfNode;      // register index holding each node (-1 = none)
    string* savedAs;     // memory name holding each node's value ("" = none)
    int holder[8];       // node held by each register (-1 = free)
    bool pinned[8];
    int cursor;
};

class TargetCodeGenerator {
    TargetList code_;
    RegisterAllocator regAlloc_;
    StringSet keepInMemory_;   // temporaries that are used after a jump/label/call

    // Get a register for 'name'. If another temporary had to give up that
    // register, save the old temporary to memory first (a "spill").
    string allocReg(const string& name) {
        string reg = regAlloc_.getReg(name);
        if (isTemp(regAlloc_.lastEvicted)) emit("STORE", regAlloc_.lastEvicted, reg);
        return reg;
    }

    // After a temporary gets its value, also save it to memory when it is
    // needed later in another basic block (registers are reset at labels/calls).
    void afterDefine(const string& name, const string& reg) {
        if (isTemp(name) && keepInMemory_.contains(name)) emit("STORE", name, reg);
    }

    // Does this TAC instruction read 'name'? (operands are always in arg1/arg2)
    static bool usesName(const TACInstr& ins, const string& name) {
        return ins.arg1 == name || ins.arg2 == name;
    }

    static bool isBoundary(const string& op) {
        return op == "LABEL" || op == "GOTO" || op == "IF_FALSE" || op == "IF_TRUE" || op == "CALL";
    }

    // Find temporaries whose value must survive a label, jump or call.
    void findLongLivedTemps(const TACList& tac) {
        size_t n = tac.size();
        const TACInstr** list = new const TACInstr*[n];
        for (size_t i = 0; i < n; i++) list[i] = &tac[i];

        for (size_t i = 0; i < n; i++) {
            const string& t = list[i]->result;
            if (!isTemp(t)) continue;
            bool crossed = false;
            for (size_t j = i + 1; j < n; j++) {
                if (list[j]->op == "FUNC_END") break;
                if (usesName(*list[j], t) && crossed) keepInMemory_.insert(t);
                if (isBoundary(list[j]->op)) crossed = true;
            }
        }
        delete[] list;
    }

    static int costOf(const string& op) {
        if (op == "LABEL" || op == "FUNC" || op == "ENDFUNC") return 0;
        if (op == "MUL") return 3;
        if (op == "DIV" || op == "MOD" || op == "CALL") return 4;
        if (op == "ALOAD" || op == "ASTORE") return 3;
        if (op == "LOAD" || op == "STORE" || op == "JZ" || op == "JNZ" || op == "ALLOC" ||
            op == "PUSH" || op == "RET" || op == "OUT" || op == "IN") return 2;
        return 1;
    }

    static bool isTemp(const string& s) {
        if (s.size() < 2 || s[0] != 't') return false;
        for (size_t i = 1; i < s.size(); i++) if (!isdigit((unsigned char)s[i])) return false;
        return true;
    }

    static bool isLiteral(const string& s) {
        if (s.empty()) return false;
        if (s == "true" || s == "false") return true;
        if ((s.front() == '"' && s.back() == '"') || (s.front() == '\'' && s.back() == '\'')) return true;
        size_t i = (s[0] == '-') ? 1 : 0;
        if (i >= s.size()) return false;
        bool hasDot = false;
        for (; i < s.size(); i++) {
            if (s[i] == '.' && !hasDot) { hasDot = true; continue; }
            if (!isdigit((unsigned char)s[i])) return false;
        }
        return true;
    }

    void emit(const string& op, const string& a = "", const string& b = "", const string& c = "") {
        TargetInstr ti;
        ti.opcode = op;
        if (!a.empty()) ti.operands.push_back(a);
        if (!b.empty()) ti.operands.push_back(b);
        if (!c.empty()) ti.operands.push_back(c);
        ti.cost = costOf(op);
        code_.push_back(ti);
    }

    void emitList(const string& op, const StringList& ops) {
        TargetInstr ti;
        ti.opcode = op;
        ti.operands = ops;
        ti.cost = costOf(op);
        code_.push_back(ti);
    }

    // Put a value into a register and pin it, so the same instruction
    // cannot take this register again for its other operand.
    string loadOperand(const string& val) {
        string reg;
        if (isLiteral(val)) {
            reg = allocReg("__imm_" + val);
            emit("MOV", reg, val);
        } else if (regAlloc_.hasVar(val)) {
            reg = regAlloc_.getReg(val);
        } else {
            reg = allocReg(val);
            emit("LOAD", reg, val);
        }
        regAlloc_.pin(reg);
        return reg;
    }

    static string binopOpcode(const string& op) {
        if (op == "+") return "ADD";
        if (op == "-") return "SUB";
        if (op == "*") return "MUL";
        if (op == "/") return "DIV";
        if (op == "%") return "MOD";
        if (op == ">") return "CMP_GT";
        if (op == "<") return "CMP_LT";
        if (op == ">=") return "CMP_GE";
        if (op == "<=") return "CMP_LE";
        if (op == "==") return "CMP_EQ";
        if (op == "!=") return "CMP_NE";
        if (op == "and") return "AND";
        if (op == "or") return "OR";
        return "NOP";
    }

    // ---------- DAG-based code generation (one basic block) ----------

    void dagEmit(DagGenState& st, const string& op, const string& a, const string& b = "", const string& c = "") {
        TargetInstr ti;
        ti.opcode = op;
        ti.operands.push_back(a);
        if (!b.empty()) ti.operands.push_back(b);
        if (!c.empty()) ti.operands.push_back(c);
        ti.cost = costOf(op);
        st.res->code.push_back(ti);
        st.res->totalCost += ti.cost;
    }

    // Get a free register. If all are busy, take one (round robin) that is not
    // pinned, and save its value to memory first if nothing else keeps it.
    int dagFreeReg(DagGenState& st) {
        for (int r = 0; r < 8; r++) {
            if (st.holder[r] == -1) return r;
        }
        int r = st.cursor % 8;
        for (int tries = 0; tries < 8; tries++) {
            r = st.cursor % 8;
            st.cursor++;
            if (!st.pinned[r]) break;
        }
        int old = st.holder[r];
        if (st.savedAs[old].empty()) {
            st.savedAs[old] = "_n" + to_string(old);
            dagEmit(st, "STORE", st.savedAs[old], "R" + to_string(r));
        }
        st.regOfNode[old] = -1;
        st.holder[r] = -1;
        return r;
    }

    // Make sure a node's value is in a register (load it if needed).
    int dagLoad(DagGenState& st, int node) {
        if (st.regOfNode[node] != -1) return st.regOfNode[node];
        int r = dagFreeReg(st);
        const BlockDAGNode& n = st.dag->nodes[node];
        if (n.op == "leaf" && BlockDAG::isConstant(n.value)) dagEmit(st, "MOV", "R" + to_string(r), n.value);
        else dagEmit(st, "LOAD", "R" + to_string(r), st.savedAs[node]);
        st.regOfNode[node] = r;
        st.holder[r] = node;
        return r;
    }

    bool isLeafVariable(const BlockDAG& dag, const string& name) const {
        for (size_t i = 0; i < dag.nodes.size(); i++) {
            if (dag.nodes[i].op == "leaf" && dag.nodes[i].value == name) return true;
        }
        return false;
    }

    // Store every variable that holds a node's value. Temporaries are not stored.
    // pass 0: names that are not starting values used in this block
    // pass 1: names that ARE starting values (stored last, so their old value
    //         is still in memory while other nodes are computed/loaded)
    void dagStoreNames(DagGenState& st, int pass) {
        const BlockDAG& dag = *st.dag;
        for (size_t i = 0; i < dag.nodes.size(); i++) {
            const BlockDAGNode& n = dag.nodes[i];
            for (size_t k = 0; k < n.names.size(); k++) {
                const string& name = n.names[k];
                if (isTemp(name)) continue;
                if (n.op == "leaf" && n.value == name) continue;      // value did not change
                if ((pass == 1) != isLeafVariable(dag, name)) continue;
                int r = dagLoad(st, (int)i);
                dagEmit(st, "STORE", name, "R" + to_string(r));
            }
        }
    }

public:
    // DAG-based code generation for one basic block:
    //   1) compute each operator node once, children before parents
    //      (shared nodes are computed only once),
    //   2) store the variables changed by the block.
    TargetResult generateFromDAG(const BlockDAG& dag) {
        TargetResult res;
        size_t n = dag.nodes.size();
        DagGenState st;
        st.dag = &dag;
        st.res = &res;
        st.regOfNode = new int[n];
        st.savedAs = new string[n];
        st.cursor = 0;
        for (int r = 0; r < 8; r++) { st.holder[r] = -1; st.pinned[r] = false; }
        for (size_t i = 0; i < n; i++) {
            st.regOfNode[i] = -1;
            const BlockDAGNode& node = dag.nodes[i];
            if (node.op == "leaf") st.savedAs[i] = node.value;
        }

        for (size_t i = 0; i < n; i++) {
            const BlockDAGNode& node = dag.nodes[i];
            if (node.op == "leaf") continue;
            int rl = dagLoad(st, node.left);
            st.pinned[rl] = true;
            int rr = -1;
            if (node.right != -1) {
                rr = dagLoad(st, node.right);
                st.pinned[rr] = true;
            }
            int dst = dagFreeReg(st);
            string opcode;
            if (node.op == "neg") opcode = "NEG";
            else if (node.op == "not") opcode = "NOT";
            else opcode = binopOpcode(node.op);
            if (rr == -1) dagEmit(st, opcode, "R" + to_string(dst), "R" + to_string(rl));
            else dagEmit(st, opcode, "R" + to_string(dst), "R" + to_string(rl), "R" + to_string(rr));
            st.regOfNode[i] = dst;
            st.holder[dst] = (int)i;
            for (int r = 0; r < 8; r++) st.pinned[r] = false;
        }
        dagStoreNames(st, 0);
        dagStoreNames(st, 1);

        delete[] st.regOfNode;
        delete[] st.savedAs;
        return res;
    }

    TargetResult generate(const TACList& tac) {
        findLongLivedTemps(tac);
        for (size_t i = 0; i < tac.size(); i++) {
            const TACInstr& ins = tac[i];
            regAlloc_.unpinAll();
            if (ins.op == "FUNC_BEGIN") {
                regAlloc_.reset();
                StringList ops;
                ops.push_back(ins.result);
                for (size_t j = 0; j < ins.params.size(); j++) ops.push_back(ins.params[j]);
                emitList("FUNC", ops);
            } else if (ins.op == "FUNC_END") {
                if (ins.result.rfind("quest_", 0) == 0) emit("HALT");
                emit("ENDFUNC", ins.result);
            } else if (ins.op == "LABEL") {
                regAlloc_.reset();
                emit("LABEL", ins.result);
            } else if (ins.op == "GOTO") {
                emit("JMP", ins.result);
            } else if (ins.op == "IF_FALSE") {
                emit("JZ", loadOperand(ins.arg1), ins.result);
            } else if (ins.op == "IF_TRUE") {
                emit("JNZ", loadOperand(ins.arg1), ins.result);
            } else if (ins.op == "ASSIGN") {
                string r;
                if (isLiteral(ins.arg1)) {
                    r = allocReg(ins.result);
                    emit("MOV", r, ins.arg1);
                } else {
                    string src = loadOperand(ins.arg1);
                    r = allocReg(ins.result);
                    if (r != src) emit("MOV", r, src);
                }
                if (!isTemp(ins.result)) emit("STORE", ins.result, r);
                else afterDefine(ins.result, r);
            } else if (ins.op == "UNARY") {
                string src = loadOperand(ins.arg2);
                string dst = allocReg(ins.result);
                emit(ins.arg1 == "-" ? "NEG" : "NOT", dst, src);
                afterDefine(ins.result, dst);
            } else if (ins.op == "BINOP") {
                string r1 = loadOperand(ins.arg1);
                string r2 = loadOperand(ins.arg2);
                string dst = allocReg(ins.result);
                emit(binopOpcode(ins.binOp), dst, r1, r2);
                afterDefine(ins.result, dst);
            } else if (ins.op == "ARR_ALLOC") {
                emit("ALLOC", ins.result, ins.arg1);
            } else if (ins.op == "ARR_STORE") {
                string ri = loadOperand(ins.arg1);
                string rv = loadOperand(ins.arg2);
                emit("ASTORE", ins.result, ri, rv);
            } else if (ins.op == "ARR_LOAD") {
                string ri = loadOperand(ins.arg2);
                string dst = allocReg(ins.result);
                emit("ALOAD", dst, ins.arg1, ri);
                afterDefine(ins.result, dst);
            } else if (ins.op == "PARAM") {
                emit("PUSH", loadOperand(ins.arg1));
            } else if (ins.op == "CALL") {
                regAlloc_.reset();
                string dst = ins.result.empty() ? "_" : regAlloc_.getReg(ins.result);
                emit("CALL", dst, ins.arg1, ins.arg2);
                if (!ins.result.empty()) afterDefine(ins.result, dst);
            } else if (ins.op == "RETURN") {
                if (!ins.arg1.empty()) emit("RET", loadOperand(ins.arg1));
                else emit("RET");
            } else if (ins.op == "SHOW") {
                emit("OUT", loadOperand(ins.arg1));
            } else if (ins.op == "ASK") {
                string dst = allocReg(ins.result);
                emit("IN", dst);
                emit("STORE", ins.result, dst);
            } else if (ins.op == "ASK_ARR") {
                string ri = loadOperand(ins.arg1);
                string tmp = allocReg("__ask_tmp");
                emit("IN", tmp);
                emit("ASTORE", ins.result, ri, tmp);
            }
        }

        int totalCost = 0;
        for (size_t i = 0; i < code_.size(); i++) totalCost += code_[i].cost;
        TargetResult res;
        res.code = code_;
        res.totalCost = totalCost;
        return res;
    }
};

} // namespace vision
