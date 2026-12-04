#pragma once

#include "ast.hpp"
#include <string>

using namespace std;

namespace vision {

struct Symbol {
    string name, typeName, kind;
    int scopeLevel, line;
    int arraySize = -1;
};

MAKE_LINKED_LIST(SymbolList, Symbol)
MAKE_LINKED_MAP(SymbolMap, string, Symbol)

struct TaskSignature {
    string name, returnType, mangledName;
    StringList paramTypes;
    int line;
};

MAKE_LINKED_LIST(TaskSigList, TaskSignature)
MAKE_LINKED_MAP(TaskSigMap, string, TaskSigList)
MAKE_LINKED_MAP(ExprStrMap, const Expr*, string)

struct DAGNode {
    int id;
    string op, value, typeName;
    int left = -1, right = -1;
};

MAKE_LINKED_LIST(DAGNodeList, DAGNode)

class ExpressionDAGBuilder {
    StringIntMap memo_;

public:
    DAGNodeList nodes;

    int build(const Expr* expr) {
        if (expr->kind == EXPR_LITERAL) {
            string val;
            if (expr->typeName == "num") val = to_string(expr->intVal);
            else if (expr->typeName == "dec") val = to_string(expr->realVal);
            else if (expr->typeName == "truth") val = expr->boolVal ? "true" : "false";
            else val = expr->strVal;

            string key = "lit:" + expr->typeName + ":" + val;
            if (!memo_.has(key)) {
                int id = (int)nodes.size();
                nodes.push_back({id, "LIT", val, expr->inferredType.empty() ? expr->typeName : expr->inferredType, -1, -1});
                memo_[key] = id;
            }
            return memo_[key];
        }
        if (expr->kind == EXPR_IDENT) {
            string key = "id:" + expr->name;
            if (!memo_.has(key)) {
                int id = (int)nodes.size();
                nodes.push_back({id, "ID", expr->name, expr->inferredType, -1, -1});
                memo_[key] = id;
            }
            return memo_[key];
        }
        if (expr->kind == EXPR_UNARY) {
            int c = build(expr->operand);
            string key = "unary:" + expr->op + ":" + to_string(c);
            if (!memo_.has(key)) {
                int id = (int)nodes.size();
                nodes.push_back({id, expr->op, "", expr->inferredType, c, -1});
                memo_[key] = id;
            }
            return memo_[key];
        }
        if (expr->kind == EXPR_BINARY) {
            int l = build(expr->left);
            int r = build(expr->right);
            string key = "bin:" + expr->op + ":" + to_string(l) + ":" + to_string(r);
            if (!memo_.has(key)) {
                int id = (int)nodes.size();
                nodes.push_back({id, expr->op, "", expr->inferredType, l, r});
                memo_[key] = id;
            }
            return memo_[key];
        }
        if (expr->kind == EXPR_ARRAY) {
            int idx = build(expr->index);
            string key = "arr:" + expr->name + ":" + to_string(idx);
            if (!memo_.has(key)) {
                int id = (int)nodes.size();
                nodes.push_back({id, "INDEX", expr->name, expr->inferredType, idx, -1});
                memo_[key] = id;
            }
            return memo_[key];
        }
        int id = (int)nodes.size();
        nodes.push_back({id, "CALL", expr->name, expr->inferredType, -1, -1});
        return id;
    }
};

class Scope {
public:
    int level;
    Scope* parent;
    SymbolMap symbols;

    Scope(int lvl, Scope* p = nullptr) : level(lvl), parent(p) {}

    bool declare(const Symbol& sym) {
        if (symbols.has(sym.name)) return false;
        symbols[sym.name] = sym;
        return true;
    }

    const Symbol* lookup(const string& name) const {
        const Symbol* s = symbols.findPtr(name);
        if (s) return s;
        return parent ? parent->lookup(name) : nullptr;
    }
};

MAKE_LINKED_LIST(ScopePtrList, Scope*)

class SemanticAnalyzer {
    ScopePtrList scopes_;
    Scope* currentScope_ = nullptr;
    string currentReturnType_;
    bool inTask_ = false;
    int loopDepth_ = 0;
    int switchDepth_ = 0;

    static bool isNumeric(const string& t) { return t == "num" || t == "dec"; }

    static bool isAssignable(const string& target, const string& val) {
        if (target.empty() || val.empty()) return true;
        if (target == val) return true;
        return target == "dec" && val == "num";
    }

    void error(const string& msg, int line, int col) {
        errors.push_back("SemanticError at " + to_string(line) + ":" + to_string(col) + ": " + msg);
    }

    void pushScope() {
        int lvl = currentScope_ ? currentScope_->level + 1 : 0;
        Scope* s = new Scope(lvl, currentScope_);
        scopes_.push_back(s);
        currentScope_ = s;
    }

    void popScope() {
        if (currentScope_ && currentScope_->parent) currentScope_ = currentScope_->parent;
    }

    void declareSymbol(const string& name, const string& typeName, const string& kind,
                       int line, int col, int arrSize = -1) {
        Symbol sym{name, typeName, kind, currentScope_->level, line, arrSize};
        if (!currentScope_->declare(sym)) {
            error("Redeclaration of '" + name + "' in the same scope", line, col);
        } else {
            allSymbols.push_back(sym);
            sdtTrace.push_back("[L-attr] Declare " + kind + " " + name + ": " + typeName);
        }
    }

    // Returns true if this list of statements always reaches a 'giveup'.
    // Rules: a 'giveup' returns; an if/else returns only if BOTH sides return;
    // a { block } returns if its statements return. Loops are not trusted
    // because their body may run zero times.
    bool alwaysReturns(const StmtList& list) {
        for (size_t i = 0; i < list.size(); i++) {
            const Stmt* s = list[i];
            if (s->kind == STMT_RETURN) return true;
            if (s->kind == STMT_BLOCK && alwaysReturns(s->statements)) return true;
            if (s->kind == STMT_CHECK && !s->elseBody.empty() &&
                alwaysReturns(s->thenBody) && alwaysReturns(s->elseBody)) return true;
        }
        return false;
    }

    void analyzeStmt(Stmt* stmt) {
        switch (stmt->kind) {
            case STMT_BLOCK:
                pushScope();
                for (size_t i = 0; i < stmt->statements.size(); i++) analyzeStmt(stmt->statements[i]);
                popScope();
                break;

            case STMT_VAR_DECL:
                declareSymbol(stmt->name, stmt->typeName, "var", stmt->line, stmt->column);
                if (stmt->init != nullptr) {
                    string rhs = analyzeExpr(stmt->init);
                    if (!isAssignable(stmt->typeName, rhs)) {
                        error("Cannot assign '" + rhs + "' to '" + stmt->typeName + "' variable '" + stmt->name + "'", stmt->line, stmt->column);
                    }
                }
                break;

            case STMT_ARRAY_DECL: {
                int sz = (stmt->size != -1) ? stmt->size : (int)stmt->elements.size();
                if (sz <= 0) error("Array '" + stmt->name + "' must have positive size", stmt->line, stmt->column);
                if (stmt->size != -1 && (int)stmt->elements.size() > stmt->size) {
                    error("Too many initializers for array '" + stmt->name + "'", stmt->line, stmt->column);
                }
                declareSymbol(stmt->name, stmt->typeName, "array", stmt->line, stmt->column, sz);
                for (size_t i = 0; i < stmt->elements.size(); i++) {
                    string et = analyzeExpr(stmt->elements[i]);
                    if (!isAssignable(stmt->typeName, et)) {
                        error("Array element type '" + et + "' incompatible with '" + stmt->typeName + "'",
                              stmt->elements[i]->line, stmt->elements[i]->column);
                    }
                }
                break;
            }

            case STMT_ASSIGN: {
                string lt = analyzeExpr(stmt->target);
                string rt = analyzeExpr(stmt->value);
                if (stmt->op != "=") {
                    if (!isNumeric(lt) || !isNumeric(rt)) {
                        error("Compound operator '" + stmt->op + "' requires numeric operands", stmt->line, stmt->column);
                    }
                } else if (!isAssignable(lt, rt)) {
                    error("Type mismatch in assignment: cannot assign '" + rt + "' to '" + lt + "'", stmt->line, stmt->column);
                }
                break;
            }

            case STMT_CHECK: {
                string ct = analyzeExpr(stmt->condition);
                if (!ct.empty() && ct != "truth") {
                    error("'if' condition must be 'truth', got '" + ct + "'", stmt->condition->line, stmt->condition->column);
                }
                pushScope();
                for (size_t i = 0; i < stmt->thenBody.size(); i++) analyzeStmt(stmt->thenBody[i]);
                popScope();
                if (!stmt->elseBody.empty()) {
                    pushScope();
                    for (size_t i = 0; i < stmt->elseBody.size(); i++) analyzeStmt(stmt->elseBody[i]);
                    popScope();
                }
                break;
            }

            case STMT_SCAN: {
                string et = analyzeExpr(stmt->expr);
                if (!et.empty() && et != "num" && et != "char" && et != "text") {
                    error("'recall' expression must be num, char, or text, got '" + et + "'", stmt->expr->line, stmt->expr->column);
                }
                switchDepth_++;
                for (size_t i = 0; i < stmt->clauses.size(); i++) {
                    MatchClause& cl = stmt->clauses[i];
                    if (cl.value != nullptr) {
                        string ct = analyzeExpr(cl.value);
                        if (!et.empty() && !ct.empty() && ct != et) {
                            error("'trace' value type '" + ct + "' does not match 'recall' type '" + et + "'", cl.line, cl.column);
                        }
                    }
                    pushScope();
                    for (size_t j = 0; j < cl.body.size(); j++) analyzeStmt(cl.body[j]);
                    popScope();
                }
                switchDepth_--;
                break;
            }

            case STMT_WHILE: {
                string ct = analyzeExpr(stmt->condition);
                if (!ct.empty() && ct != "truth") {
                    error("'hold' condition must be 'truth', got '" + ct + "'", stmt->condition->line, stmt->condition->column);
                }
                loopDepth_++;
                pushScope();
                for (size_t i = 0; i < stmt->body.size(); i++) analyzeStmt(stmt->body[i]);
                popScope();
                loopDepth_--;
                break;
            }

            case STMT_DOWHILE: {
                loopDepth_++;
                pushScope();
                for (size_t i = 0; i < stmt->body.size(); i++) analyzeStmt(stmt->body[i]);
                popScope();
                loopDepth_--;
                string ct = analyzeExpr(stmt->condition);
                if (!ct.empty() && ct != "truth") {
                    error("'act-hold' condition must be 'truth', got '" + ct + "'", stmt->condition->line, stmt->condition->column);
                }
                break;
            }

            case STMT_FOR:
                pushScope();
                if (stmt->forInit != nullptr) analyzeStmt(stmt->forInit);
                if (stmt->condition != nullptr) {
                    string ct = analyzeExpr(stmt->condition);
                    if (!ct.empty() && ct != "truth") {
                        error("'cycle' condition must be 'truth', got '" + ct + "'", stmt->condition->line, stmt->condition->column);
                    }
                }
                if (stmt->forStep != nullptr) analyzeStmt(stmt->forStep);
                loopDepth_++;
                for (size_t i = 0; i < stmt->body.size(); i++) analyzeStmt(stmt->body[i]);
                loopDepth_--;
                popScope();
                break;

            case STMT_RETURN:
                if (!inTask_) { error("'giveup' used outside of a func", stmt->line, stmt->column); break; }
                if (stmt->value == nullptr) {
                    if (currentReturnType_ != "void") error("Expected giveup value of type '" + currentReturnType_ + "'", stmt->line, stmt->column);
                } else {
                    string vt = analyzeExpr(stmt->value);
                    if (!isAssignable(currentReturnType_, vt)) {
                        error("Return type mismatch: expected '" + currentReturnType_ + "', got '" + vt + "'", stmt->line, stmt->column);
                    }
                }
                break;

            case STMT_BREAK:
                if (loopDepth_ == 0 && switchDepth_ == 0) error("'halt' used outside of loop or recall", stmt->line, stmt->column);
                break;

            case STMT_SKIP:
                if (loopDepth_ == 0) error("'next' used outside of loop", stmt->line, stmt->column);
                break;

            case STMT_SHOW:
                for (size_t i = 0; i < stmt->args.size(); i++) analyzeExpr(stmt->args[i]);
                break;

            case STMT_ASK:
                analyzeExpr(stmt->target);
                break;

            case STMT_EXPR:
                analyzeExpr(stmt->expr);
                break;
        }
    }

    string analyzeExpr(Expr* expr) {
        if (expr->kind == EXPR_LITERAL) {
            expr->inferredType = expr->typeName;
            dagBuilder.build(expr);
            return expr->inferredType;
        }
        if (expr->kind == EXPR_IDENT) {
            const Symbol* sym = currentScope_->lookup(expr->name);
            if (!sym) { error("Undeclared identifier '" + expr->name + "'", expr->line, expr->column); return ""; }
            expr->inferredType = sym->typeName;
            dagBuilder.build(expr);
            return sym->typeName;
        }
        if (expr->kind == EXPR_ARRAY) {
            const Symbol* sym = currentScope_->lookup(expr->name);
            if (!sym) { error("Undeclared array '" + expr->name + "'", expr->line, expr->column); return ""; }
            if (sym->kind != "array") { error("'" + expr->name + "' is not an array", expr->line, expr->column); return ""; }
            string it = analyzeExpr(expr->index);
            if (!it.empty() && it != "num") error("Array index must be 'num', got '" + it + "'", expr->index->line, expr->index->column);
            expr->inferredType = sym->typeName;
            dagBuilder.build(expr);
            return sym->typeName;
        }
        if (expr->kind == EXPR_UNARY) {
            string ot = analyzeExpr(expr->operand);
            if (expr->op == "-" && isNumeric(ot)) expr->inferredType = ot;
            else if (expr->op == "not" && ot == "truth") expr->inferredType = "truth";
            else if (!ot.empty()) error("Invalid unary operator '" + expr->op + "'", expr->line, expr->column);
            dagBuilder.build(expr);
            return expr->inferredType;
        }
        if (expr->kind == EXPR_BINARY) {
            string lt = analyzeExpr(expr->left);
            string rt = analyzeExpr(expr->right);
            if (lt.empty() || rt.empty()) return "";
            if (expr->op == "+" && lt == "text" && rt == "text") {
                expr->inferredType = "text";
                sdtTrace.push_back("[S-attr] Overloaded '+' on text + text -> text");
            } else if (expr->op == "+" || expr->op == "-" || expr->op == "*" || expr->op == "/") {
                if (isNumeric(lt) && isNumeric(rt)) expr->inferredType = (lt == "dec" || rt == "dec") ? "dec" : "num";
                else error("Arithmetic '" + expr->op + "' invalid for '" + lt + "' and '" + rt + "'", expr->line, expr->column);
            } else if (expr->op == "%") {
                if (lt == "num" && rt == "num") expr->inferredType = "num";
                else error("Modulo '%' requires 'num' operands", expr->line, expr->column);
            } else if (expr->op == ">" || expr->op == "<" || expr->op == ">=" || expr->op == "<=") {
                if (isNumeric(lt) && isNumeric(rt)) expr->inferredType = "truth";
                else error("Relational '" + expr->op + "' requires numeric operands", expr->line, expr->column);
            } else if (expr->op == "==" || expr->op == "!=") {
                if (lt == rt || (isNumeric(lt) && isNumeric(rt))) expr->inferredType = "truth";
                else error("Equality '" + expr->op + "' incompatible", expr->line, expr->column);
            } else if (expr->op == "and" || expr->op == "or") {
                if (lt == "truth" && rt == "truth") expr->inferredType = "truth";
                else error("Logical '" + expr->op + "' requires 'truth' operands", expr->line, expr->column);
            }
            dagBuilder.build(expr);
            return expr->inferredType;
        }
        if (expr->kind == EXPR_CALL) {
            StringList argTypes;
            for (size_t i = 0; i < expr->args.size(); i++) argTypes.push_back(analyzeExpr(expr->args[i]));
            const TaskSigList* candidates = tasks.findPtr(expr->name);
            if (!candidates) { error("Call to undefined mind '" + expr->name + "'", expr->line, expr->column); return ""; }
            const TaskSignature* matched = nullptr;
            for (size_t i = 0; i < candidates->size(); i++) {
                if (stringListEquals((*candidates)[i].paramTypes, argTypes)) { matched = &(*candidates)[i]; break; }
            }
            if (!matched) {
                for (size_t i = 0; i < candidates->size(); i++) {
                    const TaskSignature& sig = (*candidates)[i];
                    if (sig.paramTypes.size() == argTypes.size()) {
                        bool ok = true;
                        for (size_t j = 0; j < argTypes.size(); j++) {
                            if (!isAssignable(sig.paramTypes[j], argTypes[j])) { ok = false; break; }
                        }
                        if (ok) { matched = &sig; break; }
                    }
                }
            }
            if (!matched) { error("No matching overload for '" + expr->name + "'", expr->line, expr->column); return ""; }
            expr->inferredType = matched->returnType;
            resolvedCalls[expr] = matched->mangledName;
            dagBuilder.build(expr);
            return matched->returnType;
        }
        return "";
    }

public:
    SymbolList allSymbols;
    TaskSigMap tasks;
    StringList errors;
    StringList sdtTrace;
    ExpressionDAGBuilder dagBuilder;
    ExprStrMap resolvedCalls;

    SemanticAnalyzer() { pushScope(); }

    void analyze(const Program& prog) {
        for (size_t i = 0; i < prog.tasks.size(); i++) {
            const TaskDecl& t = prog.tasks[i];
            StringList pTypes;
            string mangled = t.name + "__";
            for (size_t j = 0; j < t.params.size(); j++) {
                pTypes.push_back(t.params[j].typeName);
                mangled += (j ? "_" : "") + t.params[j].typeName;
            }
            if (t.params.empty()) mangled += "void";
            TaskSigList& vec = tasks[t.name];
            bool dup = false;
            for (size_t j = 0; j < vec.size(); j++) {
                if (stringListEquals(vec[j].paramTypes, pTypes)) dup = true;
            }
            if (dup) error("Duplicate mind overload '" + t.name + "'", t.line, t.column);
            else vec.push_back({t.name, t.returnType, mangled, pTypes, t.line});
        }
        for (size_t i = 0; i < prog.tasks.size(); i++) {
            const TaskDecl& t = prog.tasks[i];
            pushScope();
            inTask_ = true;
            currentReturnType_ = t.returnType;
            for (size_t j = 0; j < t.params.size(); j++) {
                declareSymbol(t.params[j].name, t.params[j].typeName, "param", t.params[j].line, t.params[j].column);
            }
            for (size_t j = 0; j < t.body.size(); j++) analyzeStmt(t.body[j]);
            if (t.returnType != "void" && !alwaysReturns(t.body)) {
                error("func '" + t.name + "' must end with 'giveup' of type '" + t.returnType +
                      "' on every path", t.line, t.column);
            }
            inTask_ = false;
            popScope();
        }
        inTask_ = false;
        for (size_t i = 0; i < prog.statements.size(); i++) analyzeStmt(prog.statements[i]);
    }
};

} // namespace vision
