#pragma once

// DAG of one basic block (Phase 6: DAG-based optimization, Phase 7: DAG-based code generation).
//
// Every TAC instruction of the block is added to the DAG:
// A DAG only covers straight-line, side-effect-free code: it is cut at labels,
// jumps, hear, function calls and array accesses (see buildDAGs below).
//   - leaves are the starting values of variables / constants (a0, 5, "hi")
//   - an inner node is an operator with its operand nodes (n3 = n1 * n2)
//   - each node keeps the names (variables/temporaries) that hold its value
// If the same operator is applied to the same operand nodes again, the existing
// node is reused - this finds common subexpressions inside the block.

#include "tac.hpp"
#include <cctype>
#include <sstream>
#include <string>

using namespace std;

namespace vision {

struct BlockDAGNode {
    int id;
    string op;          // "leaf" or an operator: + - * / < == and ... neg not
    string value;       // leaf: variable or constant
    int left;
    int right;
    StringList names;   // names that currently hold this value
};
MAKE_LINKED_LIST(BlockDAGNodeList, BlockDAGNode)

class BlockDAG {
public:
    BlockDAGNodeList nodes;
    StringIntMap current;     // name -> node that holds its current value
    int reused = 0;           // instructions that found an existing node
    int tacCount = 0;         // instructions added to the DAG
    string where;             // label of the code this DAG belongs to

    static bool isConstant(const string& s) {
        if (s.empty() || s == "true" || s == "false") return true;
        char c = s[0];
        return isdigit((unsigned char)c) || c == '-' || c == '"' || c == '\'';
    }

    static bool isTempName(const string& s) {
        if (s.size() < 2 || s[0] != 't') return false;
        for (size_t i = 1; i < s.size(); i++) if (!isdigit((unsigned char)s[i])) return false;
        return true;
    }

    static bool isCommutative(const string& op) {
        return op == "+" || op == "*" || op == "==" || op == "!=" || op == "and" || op == "or";
    }

    int newNode(const string& op, const string& value, int left, int right) {
        BlockDAGNode n;
        n.id = (int)nodes.size();
        n.op = op;
        n.value = value;
        n.left = left;
        n.right = right;
        nodes.push_back(n);
        return n.id;
    }

    // Node for an operand: its current node, or a new leaf for its starting value.
    int leafFor(const string& operand) {
        const int* found = current.findPtr(operand);
        if (found) return *found;
        for (size_t i = 0; i < nodes.size(); i++) {
            if (nodes[i].op == "leaf" && nodes[i].value == operand) return (int)i;
        }
        int id = newNode("leaf", operand, -1, -1);
        if (!isConstant(operand)) current[operand] = id;
        return id;
    }

    // Find "op left right" (either order for + * ...) or create it.
    int findOrCreate(const string& op, int left, int right) {
        for (size_t i = 0; i < nodes.size(); i++) {
            const BlockDAGNode& n = nodes[i];
            if (n.op != op) continue;
            bool same = (n.left == left && n.right == right);
            bool swapped = isCommutative(op) && n.left == right && n.right == left;
            if (same || swapped) {
                reused++;
                return (int)i;
            }
        }
        return newNode(op, "", left, right);
    }

    // 'name' now holds the value of 'node' (remove it from the node it held before).
    void attach(const string& name, int node) {
        for (size_t i = 0; i < nodes.size(); i++) {
            StringList& list = nodes[i].names;
            for (size_t k = 0; k < list.size(); k++) {
                if (list[k] == name) { list.erase_at(k); break; }
            }
        }
        nodes[node].names.push_back(name);
        current[name] = node;
    }

    void add(const TACInstr& ins) {
        if (ins.op == "BINOP") {
            int l = leafFor(ins.arg1);
            int r = leafFor(ins.arg2);
            attach(ins.result, findOrCreate(ins.binOp, l, r));
        } else if (ins.op == "UNARY") {
            int l = leafFor(ins.arg2);
            attach(ins.result, findOrCreate(ins.arg1 == "-" ? "neg" : "not", l, -1));
        } else if (ins.op == "ASSIGN") {
            attach(ins.result, leafFor(ins.arg1));
        } else {
            return;   // show, param ... only read values; they are not DAG nodes
        }
        tacCount++;
    }

    bool hasOperatorNode() const {
        for (size_t i = 0; i < nodes.size(); i++) {
            if (nodes[i].op != "leaf") return true;
        }
        return false;
    }

    string nodeName(int id) const {
        const BlockDAGNode& n = nodes[id];
        if (n.op == "leaf") return isConstant(n.value) ? n.value : n.value + "0";
        return "n" + to_string(id);
    }

    string format() const {
        ostringstream os;
        for (size_t i = 0; i < nodes.size(); i++) {
            const BlockDAGNode& n = nodes[i];
            os << "      n" << n.id << ": ";
            if (n.op == "leaf") os << "leaf " << nodeName(n.id);
            else if (n.right == -1) os << n.op << " " << nodeName(n.left);
            else os << nodeName(n.left) << " " << n.op << " " << nodeName(n.right);
            if (!n.names.empty()) {
                os << "   holds: ";
                for (size_t k = 0; k < n.names.size(); k++) os << (k ? ", " : "") << n.names[k];
            }
            os << "\n";
        }
        return os.str();
    }
};

MAKE_LINKED_LIST(BlockDAGList, BlockDAG)

// These instructions end a DAG: control flow, or a side effect / value the
// DAG cannot see (input, function call, array memory).
inline bool endsDAG(const string& op) {
    return op == "LABEL" || op == "FUNC_BEGIN" || op == "FUNC_END" || op == "GOTO" ||
           op == "IF_FALSE" || op == "IF_TRUE" || op == "RETURN" || op == "ASK" || op == "ASK_ARR" ||
           op == "CALL" || op == "ARR_LOAD" || op == "ARR_STORE" || op == "ARR_ALLOC";
}

// Split TAC into straight-line pieces and build one DAG for each piece that
// contains at least one operator.
inline BlockDAGList buildDAGs(const TACList& code) {
    BlockDAGList list;
    BlockDAG cur;
    string lastLabel = "start";
    int piece = 0;
    for (size_t i = 0; i < code.size(); i++) {
        const TACInstr& ins = code[i];
        if (endsDAG(ins.op)) {
            if (cur.hasOperatorNode()) list.push_back(cur);
            cur = BlockDAG();
            if (ins.op == "LABEL" || ins.op == "FUNC_BEGIN") {
                lastLabel = ins.result;
                piece = 0;
            }
            continue;
        }
        if (cur.tacCount == 0) cur.where = lastLabel + "#" + to_string(++piece);
        cur.add(ins);
    }
    if (cur.hasOperatorNode()) list.push_back(cur);
    return list;
}

} // namespace vision
