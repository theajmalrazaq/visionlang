#pragma once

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
    int cursor_ = 0;

    static string regName(int idx) {
        return "R" + to_string(idx);
    }

public:
    void reset() {
        varToReg_.clear();
        for (int i = 0; i < 8; i++) regToVar_[i] = "";
        cursor_ = 0;
    }

    bool hasVar(const string& name) const { return varToReg_.has(name); }

    string getReg(const string& name) {
        const string* found = varToReg_.findPtr(name);
        if (found) return *found;
        for (int i = 0; i < 8; i++) {
            if (regToVar_[i].empty()) {
                regToVar_[i] = name;
                varToReg_[name] = regName(i);
                return regName(i);
            }
        }
        int idx = cursor_ % 8;
        cursor_++;
        if (!regToVar_[idx].empty()) varToReg_.eraseKey(regToVar_[idx]);
        regToVar_[idx] = name;
        varToReg_[name] = regName(idx);
        return regName(idx);
    }
};

class TargetCodeGenerator {
    TargetList code_;
    RegisterAllocator regAlloc_;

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

    string loadOperand(const string& val) {
        if (isLiteral(val)) {
            string reg = regAlloc_.getReg("__imm_" + val);
            emit("MOV", reg, val);
            return reg;
        }
        if (regAlloc_.hasVar(val)) return regAlloc_.getReg(val);
        string reg = regAlloc_.getReg(val);
        emit("LOAD", reg, val);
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

public:
    TargetResult generate(const TACList& tac) {
        for (size_t i = 0; i < tac.size(); i++) {
            const TACInstr& ins = tac[i];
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
                    r = regAlloc_.getReg(ins.result);
                    emit("MOV", r, ins.arg1);
                } else {
                    string src = loadOperand(ins.arg1);
                    r = regAlloc_.getReg(ins.result);
                    if (r != src) emit("MOV", r, src);
                }
                if (!isTemp(ins.result)) emit("STORE", ins.result, r);
            } else if (ins.op == "UNARY") {
                string src = loadOperand(ins.arg2);
                string dst = regAlloc_.getReg(ins.result);
                emit(ins.arg1 == "-" ? "NEG" : "NOT", dst, src);
            } else if (ins.op == "BINOP") {
                string r1 = loadOperand(ins.arg1);
                string r2 = loadOperand(ins.arg2);
                string dst = regAlloc_.getReg(ins.result);
                emit(binopOpcode(ins.binOp), dst, r1, r2);
            } else if (ins.op == "ARR_ALLOC") {
                emit("ALLOC", ins.result, ins.arg1);
            } else if (ins.op == "ARR_STORE") {
                string ri = loadOperand(ins.arg1);
                string rv = loadOperand(ins.arg2);
                emit("ASTORE", ins.result, ri, rv);
            } else if (ins.op == "ARR_LOAD") {
                string ri = loadOperand(ins.arg2);
                string dst = regAlloc_.getReg(ins.result);
                emit("ALOAD", dst, ins.arg1, ri);
            } else if (ins.op == "PARAM") {
                emit("PUSH", loadOperand(ins.arg1));
            } else if (ins.op == "CALL") {
                regAlloc_.reset();
                string dst = ins.result.empty() ? "_" : regAlloc_.getReg(ins.result);
                emit("CALL", dst, ins.arg1, ins.arg2);
            } else if (ins.op == "RETURN") {
                if (!ins.arg1.empty()) emit("RET", loadOperand(ins.arg1));
                else emit("RET");
            } else if (ins.op == "SHOW") {
                emit("OUT", loadOperand(ins.arg1));
            } else if (ins.op == "ASK") {
                string dst = regAlloc_.getReg(ins.result);
                emit("IN", dst);
                emit("STORE", ins.result, dst);
            } else if (ins.op == "ASK_ARR") {
                string ri = loadOperand(ins.arg1);
                string tmp = regAlloc_.getReg("__ask_tmp");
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
