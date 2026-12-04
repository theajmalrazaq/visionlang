#pragma once

#include "codegen.hpp"
#include <iostream>
#include <sstream>
#include <stdexcept>
#include <string>

using namespace std;

namespace vision {

enum ValType { VAL_INT, VAL_REAL, VAL_BOOL, VAL_STR };

struct Value {
    ValType type = VAL_INT;
    long long intVal = 0;
    double realVal = 0.0;
    bool boolVal = false;
    string strVal;

    static Value makeInt(long long v) { Value x; x.type = VAL_INT; x.intVal = v; return x; }
    static Value makeReal(double v) { Value x; x.type = VAL_REAL; x.realVal = v; return x; }
    static Value makeBool(bool v) { Value x; x.type = VAL_BOOL; x.boolVal = v; return x; }
    static Value makeStr(const string& v) { Value x; x.type = VAL_STR; x.strVal = v; return x; }
};

MAKE_LINKED_LIST(ValueList, Value)
MAKE_LINKED_MAP(ValueMap, string, Value)
MAKE_LINKED_MAP(ArrayMap, string, ValueList)

struct FuncInfo {
    size_t idx = 0;
    StringList params;
};
MAKE_LINKED_MAP(FuncMap, string, FuncInfo)

struct CallFrame {
    size_t retPc = 0;
    string dstReg;
    ValueMap regs;
    ValueMap mem;
};
MAKE_LINKED_LIST(CallStack, CallFrame)

inline string valToString(const Value& v) {
    if (v.type == VAL_INT) return to_string(v.intVal);
    if (v.type == VAL_REAL) {
        ostringstream os;
        os << v.realVal;
        return os.str();
    }
    if (v.type == VAL_BOOL) return v.boolVal ? "true" : "false";
    return v.strVal;
}

inline double asDouble(const Value& v) {
    if (v.type == VAL_INT) return (double)v.intVal;
    if (v.type == VAL_REAL) return v.realVal;
    return 0.0;
}

inline bool asBool(const Value& v) {
    if (v.type == VAL_BOOL) return v.boolVal;
    if (v.type == VAL_INT) return v.intVal != 0;
    return false;
}

class VisionVM {
    TargetList program_;
    StringList inputs_;
    StringSizeMap labels_;
    FuncMap funcs_;
    const TargetInstr** code_ = nullptr;   // plain array view of program_ (fast jumps)

    static Value decodeLit(const string& s) {
        if (s == "true") return Value::makeBool(true);
        if (s == "false") return Value::makeBool(false);
        if (s.size() >= 2 && ((s.front() == '"' && s.back() == '"') || (s.front() == '\'' && s.back() == '\''))) {
            return Value::makeStr(s.substr(1, s.size() - 2));
        }
        if (s.find('.') != string::npos) return Value::makeReal(stod(s));
        return Value::makeInt(stoll(s));
    }

    // Stop runaway programs (e.g. an endless 'hold' loop).
    static const long long MAX_STEPS = 50000000;

    static size_t checkIndex(const ValueList& arr, long long idx, const string& name) {
        if (idx < 0 || (size_t)idx >= arr.size()) {
            throw runtime_error("Array index " + to_string(idx) + " out of range for '" + name +
                                "' (size " + to_string(arr.size()) + ")");
        }
        return (size_t)idx;
    }

public:
    StringList output;
    bool printLive = false;   // true: print each 'show' at once (so prompts appear before 'hear')

    ~VisionVM() { delete[] code_; }

    VisionVM(const TargetList& prog, const StringList& inputs = StringList())
        : program_(prog), inputs_(inputs) {
        for (size_t i = 0; i < program_.size(); i++) {
            if (program_[i].opcode == "LABEL") {
                labels_[program_[i].operands[0]] = i;
            } else if (program_[i].opcode == "FUNC") {
                FuncInfo info;
                info.idx = i;
                for (size_t k = 1; k < program_[i].operands.size(); k++) {
                    info.params.push_back(program_[i].operands[k]);
                }
                funcs_[program_[i].operands[0]] = info;
            }
        }
    }

    StringList run() {
        size_t pc = 0;
        for (size_t i = 0; i < funcs_.size(); i++) {
            if (funcs_.entry(i).key.rfind("quest_", 0) == 0) {
                pc = funcs_.entry(i).value.idx + 1;
                break;
            }
        }

        ValueMap regs, mem;
        ArrayMap arrays;
        ValueList argStack;
        CallStack callStack;

        // Copy the program into a plain array once, so jumping to an
        // instruction is fast (the linked list would walk from the head every time).
        size_t count = program_.size();
        delete[] code_;
        code_ = new const TargetInstr*[count];
        for (size_t i = 0; i < count; i++) code_[i] = &program_[i];

        long long steps = 0;
        while (pc < count) {
            if (++steps > MAX_STEPS) throw runtime_error("step limit exceeded (possible infinite loop)");
            const TargetInstr& ins = *code_[pc];
            const string& op = ins.opcode;
            const StringList& ops = ins.operands;

            if (op == "LABEL" || op == "FUNC" || op == "ENDFUNC") {
                if (op == "ENDFUNC" && !callStack.empty()) {
                    CallFrame f = callStack.back();
                    callStack.pop_back();
                    regs = f.regs;
                    mem = f.mem;
                    pc = f.retPc;
                    continue;
                }
                pc++;
                continue;
            }
            if (op == "HALT") break;

            if (op == "MOV") {
                regs[ops[0]] = regs.has(ops[1]) ? regs[ops[1]] : decodeLit(ops[1]);
            } else if (op == "LOAD") {
                regs[ops[0]] = mem.has(ops[1]) ? mem[ops[1]] : Value::makeInt(0);
            } else if (op == "STORE") {
                mem[ops[0]] = regs[ops[1]];
            } else if (op == "ADD") {
                const Value& a = regs[ops[1]];
                const Value& b = regs[ops[2]];
                // text + anything joins them as text (hear() turns "4" into a number)
                if (a.type == VAL_STR || b.type == VAL_STR) regs[ops[0]] = Value::makeStr(valToString(a) + valToString(b));
                else if (a.type == VAL_REAL || b.type == VAL_REAL) regs[ops[0]] = Value::makeReal(asDouble(a) + asDouble(b));
                else regs[ops[0]] = Value::makeInt(a.intVal + b.intVal);
            } else if (op == "SUB") {
                const Value& a = regs[ops[1]];
                const Value& b = regs[ops[2]];
                if (a.type == VAL_REAL || b.type == VAL_REAL) regs[ops[0]] = Value::makeReal(asDouble(a) - asDouble(b));
                else regs[ops[0]] = Value::makeInt(a.intVal - b.intVal);
            } else if (op == "MUL") {
                const Value& a = regs[ops[1]];
                const Value& b = regs[ops[2]];
                if (a.type == VAL_REAL || b.type == VAL_REAL) regs[ops[0]] = Value::makeReal(asDouble(a) * asDouble(b));
                else regs[ops[0]] = Value::makeInt(a.intVal * b.intVal);
            } else if (op == "DIV") {
                const Value& a = regs[ops[1]];
                const Value& b = regs[ops[2]];
                if (asDouble(b) == 0.0) throw runtime_error("division by zero");
                if (a.type == VAL_REAL || b.type == VAL_REAL) regs[ops[0]] = Value::makeReal(asDouble(a) / asDouble(b));
                else regs[ops[0]] = Value::makeInt(a.intVal / b.intVal);
            } else if (op == "MOD") {
                if (regs[ops[2]].intVal == 0) throw runtime_error("modulo by zero");
                regs[ops[0]] = Value::makeInt(regs[ops[1]].intVal % regs[ops[2]].intVal);
            } else if (op == "CMP_GT") regs[ops[0]] = Value::makeBool(asDouble(regs[ops[1]]) > asDouble(regs[ops[2]]));
            else if (op == "CMP_LT") regs[ops[0]] = Value::makeBool(asDouble(regs[ops[1]]) < asDouble(regs[ops[2]]));
            else if (op == "CMP_GE") regs[ops[0]] = Value::makeBool(asDouble(regs[ops[1]]) >= asDouble(regs[ops[2]]));
            else if (op == "CMP_LE") regs[ops[0]] = Value::makeBool(asDouble(regs[ops[1]]) <= asDouble(regs[ops[2]]));
            else if (op == "CMP_EQ") regs[ops[0]] = Value::makeBool(valToString(regs[ops[1]]) == valToString(regs[ops[2]]));
            else if (op == "CMP_NE") regs[ops[0]] = Value::makeBool(valToString(regs[ops[1]]) != valToString(regs[ops[2]]));
            else if (op == "AND") regs[ops[0]] = Value::makeBool(asBool(regs[ops[1]]) && asBool(regs[ops[2]]));
            else if (op == "OR") regs[ops[0]] = Value::makeBool(asBool(regs[ops[1]]) || asBool(regs[ops[2]]));
            else if (op == "NEG") {
                const Value& a = regs[ops[1]];
                regs[ops[0]] = (a.type == VAL_REAL) ? Value::makeReal(-a.realVal) : Value::makeInt(-a.intVal);
            } else if (op == "NOT") {
                regs[ops[0]] = Value::makeBool(!asBool(regs[ops[1]]));
            } else if (op == "JMP") {
                pc = labels_[ops[0]];
                continue;
            } else if (op == "JZ") {
                if (!asBool(regs[ops[0]])) { pc = labels_[ops[1]]; continue; }
            } else if (op == "JNZ") {
                if (asBool(regs[ops[0]])) { pc = labels_[ops[1]]; continue; }
            } else if (op == "ALLOC") {
                arrays[ops[0]] = ValueList(stoul(ops[1]), Value::makeInt(0));
            } else if (op == "ASTORE") {
                ValueList& arr = arrays[ops[0]];
                size_t idx = checkIndex(arr, regs[ops[1]].intVal, ops[0]);
                arr[idx] = regs[ops[2]];
            } else if (op == "ALOAD") {
                ValueList& arr = arrays[ops[1]];
                size_t idx = checkIndex(arr, regs[ops[2]].intVal, ops[1]);
                regs[ops[0]] = arr[idx];
            } else if (op == "PUSH") {
                argStack.push_back(regs[ops[0]]);
            } else if (op == "CALL") {
                const FuncInfo& info = funcs_[ops[1]];
                size_t argc = stoul(ops[2]);
                ValueList passed(argc);
                for (size_t i = argc; i-- > 0;) {
                    passed[i] = argStack.back();
                    argStack.pop_back();
                }
                CallFrame frame;
                frame.retPc = pc + 1;
                frame.dstReg = ops[0];
                frame.regs = regs;
                frame.mem = mem;
                callStack.push_back(frame);
                regs.clear();
                mem.clear();
                for (size_t i = 0; i < info.params.size() && i < passed.size(); i++) {
                    mem[info.params[i]] = passed[i];
                }
                pc = info.idx + 1;
                continue;
            } else if (op == "RET") {
                Value rv = ops.empty() ? Value::makeInt(0) : regs[ops[0]];
                CallFrame f = callStack.back();
                callStack.pop_back();
                regs = f.regs;
                mem = f.mem;
                if (f.dstReg != "_") regs[f.dstReg] = rv;
                pc = f.retPc;
                continue;
            } else if (op == "OUT") {
                output.push_back(valToString(regs[ops[0]]));
                if (printLive) cout << output.back() << endl;
            } else if (op == "IN") {
                string raw;
                if (!inputs_.empty()) { raw = inputs_.front(); inputs_.erase_at(0); }
                else getline(cin, raw);
                try {
                    if (raw == "true") regs[ops[0]] = Value::makeBool(true);
                    else if (raw == "false") regs[ops[0]] = Value::makeBool(false);
                    else if (!raw.empty() && (isdigit((unsigned char)raw[0]) || raw[0] == '-')) {
                        regs[ops[0]] = (raw.find('.') != string::npos) ? Value::makeReal(stod(raw)) : Value::makeInt(stoll(raw));
                    } else {
                        regs[ops[0]] = Value::makeStr(raw);
                    }
                } catch (...) {
                    regs[ops[0]] = Value::makeStr(raw);
                }
            }
            pc++;
        }
        return output;
    }
};

} // namespace vision
