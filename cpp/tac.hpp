#pragma once

#include "ast.hpp"
#include "semantic.hpp"
#include <sstream>
#include <string>

using namespace std;

namespace vision {

struct TACInstr {
    string op;
    string arg1;
    string arg2;
    string binOp;
    string result;
    StringList params;

    string format() const {
        if (op == "LABEL") return result + ":";
        if (op == "FUNC_BEGIN") return "\nfunc " + result + ":";
        if (op == "FUNC_END") return "endfunc " + result;
        if (op == "GOTO") return "  goto " + result;
        if (op == "IF_FALSE") return "  if_false " + arg1 + " goto " + result;
        if (op == "IF_TRUE") return "  if_true " + arg1 + " goto " + result;
        if (op == "ASSIGN") return "  " + result + " = " + arg1;
        if (op == "UNARY") return "  " + result + " = " + arg1 + " " + arg2;
        if (op == "BINOP") return "  " + result + " = " + arg1 + " " + binOp + " " + arg2;
        if (op == "PARAM") return "  param " + arg1;
        if (op == "CALL") return result.empty() ? "  call " + arg1 + ", " + arg2 : "  " + result + " = call " + arg1 + ", " + arg2;
        if (op == "RETURN") return arg1.empty() ? "  return" : "  return " + arg1;
        if (op == "ARR_ALLOC") return "  alloc " + result + "[" + arg1 + "]";
        if (op == "ARR_STORE") return "  " + result + "[" + arg1 + "] = " + arg2;
        if (op == "ARR_LOAD") return "  " + result + " = " + arg1 + "[" + arg2 + "]";
        if (op == "SHOW") return "  show " + arg1;
        if (op == "ASK") return "  hear " + result;
        if (op == "ASK_ARR") return "  hear " + result + "[" + arg1 + "]";
        return "  " + op;
    }
};

MAKE_LINKED_LIST(TACList, TACInstr)

class TACGenerator {
    TACList instructions_;
    int tempCount_ = 0;
    int labelCount_ = 0;
    StringList breakStack_;
    StringList skipStack_;
    const ExprStrMap& resolvedCalls_;

    string newTemp() { return "t" + to_string(++tempCount_); }
    string newLabel(const string& prefix = "L") { return prefix + to_string(++labelCount_); }
    void emit(const TACInstr& ins) { instructions_.push_back(ins); }

    void genStmt(const Stmt* stmt) {
        switch (stmt->kind) {
            case STMT_BLOCK:
                for (size_t i = 0; i < stmt->statements.size(); i++) genStmt(stmt->statements[i]);
                break;

            case STMT_VAR_DECL:
                if (stmt->init != nullptr) {
                    emit({"ASSIGN", genExpr(stmt->init), "", "", stmt->name});
                }
                break;

            case STMT_ARRAY_DECL: {
                int sz = (stmt->size != -1) ? stmt->size : (int)stmt->elements.size();
                emit({"ARR_ALLOC", to_string(sz), "", "", stmt->name});
                for (size_t i = 0; i < stmt->elements.size(); i++) {
                    emit({"ARR_STORE", to_string(i), genExpr(stmt->elements[i]), "", stmt->name});
                }
                break;
            }

            case STMT_ASSIGN: {
                string rhs = genExpr(stmt->value);
                if (stmt->op != "=") {
                    string cur = genExpr(stmt->target);
                    string tmp = newTemp();
                    emit({"BINOP", cur, rhs, string(1, stmt->op[0]), tmp});
                    rhs = tmp;
                }
                if (stmt->target->kind == EXPR_IDENT) {
                    emit({"ASSIGN", rhs, "", "", stmt->target->name});
                } else if (stmt->target->kind == EXPR_ARRAY) {
                    emit({"ARR_STORE", genExpr(stmt->target->index), rhs, "", stmt->target->name});
                }
                break;
            }

            case STMT_CHECK: {
                string elseLbl = newLabel("L_else");
                string endLbl = newLabel("L_end");
                string cond = genExpr(stmt->condition);
                if (!stmt->elseBody.empty()) {
                    emit({"IF_FALSE", cond, "", "", elseLbl});
                    for (size_t i = 0; i < stmt->thenBody.size(); i++) genStmt(stmt->thenBody[i]);
                    emit({"GOTO", "", "", "", endLbl});
                    emit({"LABEL", "", "", "", elseLbl});
                    for (size_t i = 0; i < stmt->elseBody.size(); i++) genStmt(stmt->elseBody[i]);
                    emit({"LABEL", "", "", "", endLbl});
                } else {
                    emit({"IF_FALSE", cond, "", "", endLbl});
                    for (size_t i = 0; i < stmt->thenBody.size(); i++) genStmt(stmt->thenBody[i]);
                    emit({"LABEL", "", "", "", endLbl});
                }
                break;
            }

            case STMT_SCAN: {
                string val = genExpr(stmt->expr);
                string endLbl = newLabel("L_recall_end");
                breakStack_.push_back(endLbl);
                StringList cLabels;
                int defaultIdx = -1;
                for (size_t i = 0; i < stmt->clauses.size(); i++) {
                    cLabels.push_back(newLabel("L_trace"));
                    if (stmt->clauses[i].value == nullptr) defaultIdx = (int)i;
                    else {
                        string cv = genExpr(stmt->clauses[i].value);
                        string cmp = newTemp();
                        emit({"BINOP", val, cv, "==", cmp});
                        emit({"IF_TRUE", cmp, "", "", cLabels[i]});
                    }
                }
                emit({"GOTO", "", "", "", defaultIdx != -1 ? cLabels[defaultIdx] : endLbl});
                for (size_t i = 0; i < stmt->clauses.size(); i++) {
                    emit({"LABEL", "", "", "", cLabels[i]});
                    for (size_t j = 0; j < stmt->clauses[i].body.size(); j++) genStmt(stmt->clauses[i].body[j]);
                }
                emit({"LABEL", "", "", "", endLbl});
                breakStack_.pop_back();
                break;
            }

            case STMT_WHILE: {
                string startLbl = newLabel("L_hold"), endLbl = newLabel("L_hold_end");
                breakStack_.push_back(endLbl);
                skipStack_.push_back(startLbl);
                emit({"LABEL", "", "", "", startLbl});
                emit({"IF_FALSE", genExpr(stmt->condition), "", "", endLbl});
                for (size_t i = 0; i < stmt->body.size(); i++) genStmt(stmt->body[i]);
                emit({"GOTO", "", "", "", startLbl});
                emit({"LABEL", "", "", "", endLbl});
                skipStack_.pop_back();
                breakStack_.pop_back();
                break;
            }

            case STMT_DOWHILE: {
                string startLbl = newLabel("L_act"), condLbl = newLabel("L_act_cond"), endLbl = newLabel("L_act_end");
                breakStack_.push_back(endLbl);
                skipStack_.push_back(condLbl);
                emit({"LABEL", "", "", "", startLbl});
                for (size_t i = 0; i < stmt->body.size(); i++) genStmt(stmt->body[i]);
                emit({"LABEL", "", "", "", condLbl});
                emit({"IF_TRUE", genExpr(stmt->condition), "", "", startLbl});
                emit({"LABEL", "", "", "", endLbl});
                skipStack_.pop_back();
                breakStack_.pop_back();
                break;
            }

            case STMT_FOR: {
                if (stmt->forInit != nullptr) genStmt(stmt->forInit);
                string condLbl = newLabel("L_cycle_cond"), stepLbl = newLabel("L_cycle_step"), endLbl = newLabel("L_cycle_end");
                breakStack_.push_back(endLbl);
                skipStack_.push_back(stepLbl);
                emit({"LABEL", "", "", "", condLbl});
                if (stmt->condition != nullptr) emit({"IF_FALSE", genExpr(stmt->condition), "", "", endLbl});
                for (size_t i = 0; i < stmt->body.size(); i++) genStmt(stmt->body[i]);
                emit({"LABEL", "", "", "", stepLbl});
                if (stmt->forStep != nullptr) genStmt(stmt->forStep);
                emit({"GOTO", "", "", "", condLbl});
                emit({"LABEL", "", "", "", endLbl});
                skipStack_.pop_back();
                breakStack_.pop_back();
                break;
            }

            case STMT_RETURN:
                emit({"RETURN", stmt->value ? genExpr(stmt->value) : ""});
                break;

            case STMT_BREAK:
                if (!breakStack_.empty()) emit({"GOTO", "", "", "", breakStack_.back()});
                break;

            case STMT_SKIP:
                if (!skipStack_.empty()) emit({"GOTO", "", "", "", skipStack_.back()});
                break;

            case STMT_SHOW:
                for (size_t i = 0; i < stmt->args.size(); i++) emit({"SHOW", genExpr(stmt->args[i])});
                break;

            case STMT_ASK:
                if (stmt->target->kind == EXPR_IDENT) emit({"ASK", "", "", "", stmt->target->name});
                else if (stmt->target->kind == EXPR_ARRAY) emit({"ASK_ARR", genExpr(stmt->target->index), "", "", stmt->target->name});
                break;

            case STMT_EXPR:
                genExpr(stmt->expr);
                break;
        }
    }

    string genExpr(const Expr* expr) {
        if (expr->kind == EXPR_LITERAL) {
            if (expr->typeName == "num") return to_string(expr->intVal);
            if (expr->typeName == "dec") {
                ostringstream os;
                os << expr->realVal;
                return os.str();
            }
            if (expr->typeName == "truth") return expr->boolVal ? "true" : "false";
            if (expr->typeName == "char") return "'" + expr->strVal + "'";
            return "\"" + expr->strVal + "\"";
        }
        if (expr->kind == EXPR_IDENT) return expr->name;
        if (expr->kind == EXPR_ARRAY) {
            string tmp = newTemp();
            emit({"ARR_LOAD", expr->name, genExpr(expr->index), "", tmp});
            return tmp;
        }
        if (expr->kind == EXPR_UNARY) {
            string tmp = newTemp();
            emit({"UNARY", expr->op, genExpr(expr->operand), "", tmp});
            return tmp;
        }
        if (expr->kind == EXPR_BINARY) {
            string lhs = genExpr(expr->left), rhs = genExpr(expr->right);
            string tmp = newTemp();
            emit({"BINOP", lhs, rhs, expr->op, tmp});
            return tmp;
        }
        if (expr->kind == EXPR_CALL) {
            StringList vals;
            for (size_t i = 0; i < expr->args.size(); i++) vals.push_back(genExpr(expr->args[i]));
            for (size_t i = 0; i < vals.size(); i++) emit({"PARAM", vals[i]});
            const string* found = resolvedCalls_.findPtr(expr);
            string mangled = found ? *found : expr->name;
            string tmp = (expr->inferredType != "void") ? newTemp() : "";
            emit({"CALL", mangled, to_string(vals.size()), "", tmp});
            return tmp;
        }
        return "";
    }

public:
    explicit TACGenerator(const ExprStrMap& rc) : resolvedCalls_(rc) {}

    TACList generate(const Program& prog) {
        emit({"FUNC_BEGIN", "", "", "", "quest_" + prog.name});
        for (size_t i = 0; i < prog.statements.size(); i++) genStmt(prog.statements[i]);
        emit({"FUNC_END", "", "", "", "quest_" + prog.name});
        for (size_t i = 0; i < prog.tasks.size(); i++) {
            const TaskDecl& t = prog.tasks[i];
            string mangled = t.name + "__";
            StringList pNames;
            for (size_t j = 0; j < t.params.size(); j++) {
                mangled += (j ? "_" : "") + t.params[j].typeName;
                pNames.push_back(t.params[j].name);
            }
            if (t.params.empty()) mangled += "void";
            TACInstr fb{"FUNC_BEGIN", "", "", "", mangled};
            fb.params = pNames;
            emit(fb);
            for (size_t j = 0; j < t.body.size(); j++) genStmt(t.body[j]);
            emit({"FUNC_END", "", "", "", mangled});
        }
        return instructions_;
    }
};

} // namespace vision
