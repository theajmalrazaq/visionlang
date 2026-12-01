#pragma once

#include "tokens.hpp"
#include <string>

using namespace std;

namespace vision {

enum ExprKind {
    EXPR_LITERAL,
    EXPR_IDENT,
    EXPR_ARRAY,
    EXPR_UNARY,
    EXPR_BINARY,
    EXPR_CALL
};

struct Expr;
MAKE_LINKED_LIST(ExprList, Expr*)

struct Expr {
    ExprKind kind;
    int line = 0;
    int column = 0;
    string inferredType;

    string typeName;
    long long intVal = 0;
    double realVal = 0.0;
    bool boolVal = false;
    string strVal;

    string name;
    Expr* index = nullptr;
    ExprList args;

    string op;
    Expr* operand = nullptr;
    Expr* left = nullptr;
    Expr* right = nullptr;
};

enum StmtKind {
    STMT_BLOCK,
    STMT_VAR_DECL,
    STMT_ARRAY_DECL,
    STMT_ASSIGN,
    STMT_CHECK,
    STMT_SCAN,
    STMT_WHILE,
    STMT_DOWHILE,
    STMT_FOR,
    STMT_RETURN,
    STMT_BREAK,
    STMT_SKIP,
    STMT_SHOW,
    STMT_ASK,
    STMT_EXPR
};

struct Stmt;
MAKE_LINKED_LIST(StmtList, Stmt*)

struct MatchClause {
    int line = 0;
    int column = 0;
    Expr* value = nullptr;
    StmtList body;
};

MAKE_LINKED_LIST(MatchClauseList, MatchClause)

struct Stmt {
    StmtKind kind;
    int line = 0;
    int column = 0;

    string typeName;
    string name;
    int size = -1;
    Expr* init = nullptr;
    ExprList elements;
    Expr* target = nullptr;
    string op;
    Expr* value = nullptr;

    Expr* condition = nullptr;
    StmtList statements;
    StmtList thenBody;
    StmtList elseBody;
    Expr* expr = nullptr;
    MatchClauseList clauses;
    StmtList body;

    Stmt* forInit = nullptr;
    Stmt* forStep = nullptr;

    ExprList args;
};

struct Param {
    int line = 0;
    int column = 0;
    string typeName;
    string name;
};

MAKE_LINKED_LIST(ParamList, Param)

struct TaskDecl {
    int line = 0;
    int column = 0;
    string returnType;
    string name;
    ParamList params;
    StmtList body;
};

MAKE_LINKED_LIST(TaskDeclList, TaskDecl)

struct Program {
    int line = 0;
    int column = 0;
    string name;
    TaskDeclList tasks;
    StmtList statements;
};

} // namespace vision
