#pragma once

#include "ast.hpp"
#include "tokens.hpp"
#include <stdexcept>
#include <string>

using namespace std;

namespace vision {

class ParseError : public runtime_error {
public:
    int line;
    int column;
    ParseError(const string& msg, int l, int c)
        : runtime_error("SyntaxError at " + to_string(l) + ":" + to_string(c) + ": " + msg),
          line(l), column(c) {}
};

class Parser {
    const TokenList& tokens_;
    size_t pos_ = 0;

    static bool isTypeToken(TokenType t) {
        return t == TokenType::NUM || t == TokenType::REAL || t == TokenType::CHAR ||
               t == TokenType::ECHO || t == TokenType::TRUTH || t == TokenType::VOID;
    }

    static bool isAssignOp(TokenType t) {
        return t == TokenType::ASSIGN || t == TokenType::PLUS_ASSIGN ||
               t == TokenType::MINUS_ASSIGN || t == TokenType::STAR_ASSIGN || t == TokenType::SLASH_ASSIGN;
    }

    const Token& peek(size_t offset = 0) const {
        size_t idx = pos_ + offset;
        if (idx >= tokens_.size()) return tokens_.back();
        return tokens_[idx];
    }

    const Token& advance() {
        const Token& tok = peek();
        if (tok.type != TokenType::EOF_TOK) pos_++;
        return tok;
    }

    bool match(TokenType t) {
        if (peek().type == t) {
            advance();
            return true;
        }
        return false;
    }

    const Token& expect(TokenType t, const string& msg) {
        const Token& tok = peek();
        if (tok.type == t) return advance();
        ParseError err(msg + " (got '" + tok.lexeme + "')", tok.line, tok.column);
        errors.push_back(err.what());
        throw err;
    }

    void synchronize() {
        while (peek().type != TokenType::EOF_TOK) {
            if (peek().type == TokenType::SEMI) { advance(); return; }
            TokenType t = peek().type;
            if (t == TokenType::RBRACE || t == TokenType::SENSE || t == TokenType::RECALL ||
                t == TokenType::CYCLE || t == TokenType::HOLD || t == TokenType::ACT ||
                t == TokenType::SPEAK || t == TokenType::HEAR || t == TokenType::GIVE ||
                t == TokenType::MIND) {
                return;
            }
            advance();
        }
    }

    const Token& parseTypeToken() {
        const Token& tok = peek();
        if (isTypeToken(tok.type)) return advance();
        ParseError err("Expected type name, got '" + tok.lexeme + "'", tok.line, tok.column);
        errors.push_back(err.what());
        throw err;
    }

    Param parseParam() {
        const Token& t = parseTypeToken();
        const Token& n = expect(TokenType::IDENT, "Expected parameter name");
        Param p;
        p.line = t.line;
        p.column = t.column;
        p.typeName = t.lexeme;
        p.name = n.lexeme;
        return p;
    }

    TaskDecl parseMindDecl() {
        const Token& tok = expect(TokenType::MIND, "Expected 'func'");
        const Token& ret = parseTypeToken();
        const Token& name = expect(TokenType::IDENT, "Expected function name");
        expect(TokenType::LPAREN, "Expected '(' after function name");

        TaskDecl td;
        td.line = tok.line;
        td.column = tok.column;
        td.returnType = ret.lexeme;
        td.name = name.lexeme;

        if (peek().type != TokenType::RPAREN) {
            td.params.push_back(parseParam());
            while (match(TokenType::COMMA)) {
                td.params.push_back(parseParam());
            }
        }
        expect(TokenType::RPAREN, "Expected ')' after parameters");
        td.body = parseBlockStmts();
        return td;
    }

    StmtList parseBlockStmts() {
        expect(TokenType::LBRACE, "Expected '{'");
        StmtList stmts;
        while (peek().type != TokenType::RBRACE && peek().type != TokenType::EOF_TOK) {
            try {
                stmts.push_back(parseStmt());
            } catch (const ParseError&) {
                synchronize();
            }
        }
        expect(TokenType::RBRACE, "Expected '}'");
        return stmts;
    }

    Stmt* parseStmt() {
        const Token& tok = peek();
        if (isTypeToken(tok.type) && tok.type != TokenType::VOID) return parseDeclStmt();
        if (tok.type == TokenType::SENSE) return parseSenseStmt();
        if (tok.type == TokenType::RECALL) return parseRecallStmt();
        if (tok.type == TokenType::HOLD) return parseHoldStmt();
        if (tok.type == TokenType::ACT) return parseActHoldStmt();
        if (tok.type == TokenType::CYCLE) return parseCycleStmt();
        if (tok.type == TokenType::GIVE) return parseGiveStmt();
        if (tok.type == TokenType::HALT) {
            advance();
            expect(TokenType::SEMI, "Expected ';' after 'halt'");
            Stmt* s = new Stmt();
            s->kind = STMT_BREAK;
            s->line = tok.line;
            s->column = tok.column;
            return s;
        }
        if (tok.type == TokenType::NEXT) {
            advance();
            expect(TokenType::SEMI, "Expected ';' after 'next'");
            Stmt* s = new Stmt();
            s->kind = STMT_SKIP;
            s->line = tok.line;
            s->column = tok.column;
            return s;
        }
        if (tok.type == TokenType::SPEAK) return parseSpeakStmt();
        if (tok.type == TokenType::HEAR) return parseHearStmt();
        if (tok.type == TokenType::LBRACE) {
            Stmt* s = new Stmt();
            s->kind = STMT_BLOCK;
            s->line = tok.line;
            s->column = tok.column;
            s->statements = parseBlockStmts();
            return s;
        }
        return parseExprOrAssignStmt();
    }

    Stmt* parseDeclStmt(bool consumeSemi = true) {
        const Token& t = parseTypeToken();
        const Token& n = expect(TokenType::IDENT, "Expected variable or array name");
        if (match(TokenType::LBRACKET)) {
            Stmt* arr = new Stmt();
            arr->kind = STMT_ARRAY_DECL;
            arr->line = t.line;
            arr->column = t.column;
            arr->typeName = t.lexeme;
            arr->name = n.lexeme;
            if (peek().type == TokenType::INT_LIT) {
                arr->size = (int)advance().intVal;
            }
            expect(TokenType::RBRACKET, "Expected ']' in array declaration");
            if (match(TokenType::ASSIGN)) {
                expect(TokenType::LBRACE, "Expected '{' for array initializer");
                if (peek().type != TokenType::RBRACE) {
                    arr->elements.push_back(parseExpr());
                    while (match(TokenType::COMMA)) {
                        arr->elements.push_back(parseExpr());
                    }
                }
                expect(TokenType::RBRACE, "Expected '}' after array initializer");
            }
            if (consumeSemi) expect(TokenType::SEMI, "Expected ';' after array declaration");
            return arr;
        }
        Stmt* var = new Stmt();
        var->kind = STMT_VAR_DECL;
        var->line = t.line;
        var->column = t.column;
        var->typeName = t.lexeme;
        var->name = n.lexeme;
        if (match(TokenType::ASSIGN)) var->init = parseExpr();
        if (consumeSemi) expect(TokenType::SEMI, "Expected ';' after variable declaration");
        return var;
    }

    Stmt* parseSenseStmt() {
        const Token& tok = expect(TokenType::SENSE, "Expected 'if'");
        expect(TokenType::LPAREN, "Expected '(' after 'if'");
        Expr* cond = parseExpr();
        expect(TokenType::RPAREN, "Expected ')' after condition");

        Stmt* s = new Stmt();
        s->kind = STMT_CHECK;
        s->line = tok.line;
        s->column = tok.column;
        s->condition = cond;
        s->thenBody = parseBlockStmts();
        if (match(TokenType::ELSE)) {
            if (peek().type == TokenType::SENSE) {
                s->elseBody.push_back(parseSenseStmt());
            } else {
                s->elseBody = parseBlockStmts();
            }
        }
        return s;
    }

    Stmt* parseRecallStmt() {
        const Token& tok = expect(TokenType::RECALL, "Expected 'recall'");
        expect(TokenType::LPAREN, "Expected '(' after 'recall'");
        Expr* expr = parseExpr();
        expect(TokenType::RPAREN, "Expected ')' after recall expression");
        expect(TokenType::LBRACE, "Expected '{' for recall body");

        Stmt* s = new Stmt();
        s->kind = STMT_SCAN;
        s->line = tok.line;
        s->column = tok.column;
        s->expr = expr;

        while (peek().type == TokenType::TRACE || peek().type == TokenType::BASE) {
            const Token& ctok = advance();
            MatchClause mc;
            mc.line = ctok.line;
            mc.column = ctok.column;
            if (ctok.type == TokenType::TRACE) mc.value = parseExpr();
            expect(TokenType::COLON, "Expected ':' after trace/base");
            while (peek().type != TokenType::TRACE && peek().type != TokenType::BASE &&
                   peek().type != TokenType::RBRACE && peek().type != TokenType::EOF_TOK) {
                mc.body.push_back(parseStmt());
            }
            s->clauses.push_back(mc);
        }
        expect(TokenType::RBRACE, "Expected '}' after recall body");
        return s;
    }

    Stmt* parseHoldStmt() {
        const Token& tok = expect(TokenType::HOLD, "Expected 'hold'");
        expect(TokenType::LPAREN, "Expected '(' after 'hold'");
        Expr* cond = parseExpr();
        expect(TokenType::RPAREN, "Expected ')' after hold condition");

        Stmt* s = new Stmt();
        s->kind = STMT_WHILE;
        s->line = tok.line;
        s->column = tok.column;
        s->condition = cond;
        s->body = parseBlockStmts();
        return s;
    }

    Stmt* parseActHoldStmt() {
        const Token& tok = expect(TokenType::ACT, "Expected 'act'");
        StmtList body = parseBlockStmts();
        expect(TokenType::HOLD, "Expected 'hold' after act block");
        expect(TokenType::LPAREN, "Expected '(' after 'hold'");
        Expr* cond = parseExpr();
        expect(TokenType::RPAREN, "Expected ')' after act-hold condition");
        expect(TokenType::SEMI, "Expected ';' after act-hold");

        Stmt* s = new Stmt();
        s->kind = STMT_DOWHILE;
        s->line = tok.line;
        s->column = tok.column;
        s->body = body;
        s->condition = cond;
        return s;
    }

    Stmt* parseCycleStmt() {
        const Token& tok = expect(TokenType::CYCLE, "Expected 'cycle'");
        expect(TokenType::LPAREN, "Expected '(' after 'cycle'");

        Stmt* s = new Stmt();
        s->kind = STMT_FOR;
        s->line = tok.line;
        s->column = tok.column;

        if (peek().type != TokenType::SEMI) {
            if (isTypeToken(peek().type) && peek().type != TokenType::VOID) {
                s->forInit = parseDeclStmt(false);
            } else {
                s->forInit = parseExprOrAssignStmt(false);
            }
        }
        expect(TokenType::SEMI, "Expected ';' after cycle-init");

        if (peek().type != TokenType::SEMI) s->condition = parseExpr();
        expect(TokenType::SEMI, "Expected ';' after cycle-condition");

        if (peek().type != TokenType::RPAREN) s->forStep = parseExprOrAssignStmt(false);
        expect(TokenType::RPAREN, "Expected ')' after cycle-step");

        s->body = parseBlockStmts();
        return s;
    }

    Stmt* parseGiveStmt() {
        const Token& tok = expect(TokenType::GIVE, "Expected 'giveup'");
        Stmt* s = new Stmt();
        s->kind = STMT_RETURN;
        s->line = tok.line;
        s->column = tok.column;
        if (peek().type != TokenType::SEMI) s->value = parseExpr();
        expect(TokenType::SEMI, "Expected ';' after giveup");
        return s;
    }

    Stmt* parseSpeakStmt() {
        const Token& tok = expect(TokenType::SPEAK, "Expected 'show'");
        expect(TokenType::LPAREN, "Expected '(' after 'show'");
        Stmt* s = new Stmt();
        s->kind = STMT_SHOW;
        s->line = tok.line;
        s->column = tok.column;
        if (peek().type != TokenType::RPAREN) {
            s->args.push_back(parseExpr());
            while (match(TokenType::COMMA)) s->args.push_back(parseExpr());
        }
        expect(TokenType::RPAREN, "Expected ')' after show arguments");
        expect(TokenType::SEMI, "Expected ';' after show");
        return s;
    }

    Stmt* parseHearStmt() {
        const Token& tok = expect(TokenType::HEAR, "Expected 'hear'");
        expect(TokenType::LPAREN, "Expected '(' after 'hear'");
        Expr* target = parseLValue();
        expect(TokenType::RPAREN, "Expected ')' after hear target");
        expect(TokenType::SEMI, "Expected ';' after hear");

        Stmt* s = new Stmt();
        s->kind = STMT_ASK;
        s->line = tok.line;
        s->column = tok.column;
        s->target = target;
        return s;
    }

    Expr* parseLValue() {
        const Token& tok = expect(TokenType::IDENT, "Expected identifier");
        if (match(TokenType::LBRACKET)) {
            Expr* idx = parseExpr();
            expect(TokenType::RBRACKET, "Expected ']'");
            Expr* a = new Expr();
            a->kind = EXPR_ARRAY;
            a->line = tok.line;
            a->column = tok.column;
            a->name = tok.lexeme;
            a->index = idx;
            return a;
        }
        Expr* id = new Expr();
        id->kind = EXPR_IDENT;
        id->line = tok.line;
        id->column = tok.column;
        id->name = tok.lexeme;
        return id;
    }

    Stmt* parseExprOrAssignStmt(bool consumeSemi = true) {
        Expr* expr = parseExpr();
        if (isAssignOp(peek().type)) {
            const Token& opTok = advance();
            if (expr->kind != EXPR_IDENT && expr->kind != EXPR_ARRAY) {
                ParseError err("Invalid assignment target", opTok.line, opTok.column);
                errors.push_back(err.what());
                throw err;
            }
            Expr* rhs = parseExpr();
            if (consumeSemi) expect(TokenType::SEMI, "Expected ';' after assignment");
            Stmt* s = new Stmt();
            s->kind = STMT_ASSIGN;
            s->line = opTok.line;
            s->column = opTok.column;
            s->target = expr;
            s->op = opTok.lexeme;
            s->value = rhs;
            return s;
        }
        if (consumeSemi) expect(TokenType::SEMI, "Expected ';' after expression");
        Stmt* s = new Stmt();
        s->kind = STMT_EXPR;
        s->line = expr->line;
        s->column = expr->column;
        s->expr = expr;
        return s;
    }

    Expr* parseExpr() { return parseOr(); }

    Expr* parseOr() {
        Expr* node = parseAnd();
        while (peek().type == TokenType::OR) {
            const Token& op = advance();
            Expr* b = new Expr();
            b->kind = EXPR_BINARY;
            b->line = op.line;
            b->column = op.column;
            b->op = "or";
            b->left = node;
            b->right = parseAnd();
            node = b;
        }
        return node;
    }

    Expr* parseAnd() {
        Expr* node = parseEquality();
        while (peek().type == TokenType::AND) {
            const Token& op = advance();
            Expr* b = new Expr();
            b->kind = EXPR_BINARY;
            b->line = op.line;
            b->column = op.column;
            b->op = "and";
            b->left = node;
            b->right = parseEquality();
            node = b;
        }
        return node;
    }

    Expr* parseEquality() {
        Expr* node = parseRelational();
        while (peek().type == TokenType::EQ || peek().type == TokenType::NE) {
            const Token& op = advance();
            Expr* b = new Expr();
            b->kind = EXPR_BINARY;
            b->line = op.line;
            b->column = op.column;
            b->op = op.lexeme;
            b->left = node;
            b->right = parseRelational();
            node = b;
        }
        return node;
    }

    Expr* parseRelational() {
        Expr* node = parseAdditive();
        while (peek().type == TokenType::GT || peek().type == TokenType::LT ||
               peek().type == TokenType::GE || peek().type == TokenType::LE) {
            const Token& op = advance();
            Expr* b = new Expr();
            b->kind = EXPR_BINARY;
            b->line = op.line;
            b->column = op.column;
            b->op = op.lexeme;
            b->left = node;
            b->right = parseAdditive();
            node = b;
        }
        return node;
    }

    Expr* parseAdditive() {
        Expr* node = parseMultiplicative();
        while (peek().type == TokenType::PLUS || peek().type == TokenType::MINUS) {
            const Token& op = advance();
            Expr* b = new Expr();
            b->kind = EXPR_BINARY;
            b->line = op.line;
            b->column = op.column;
            b->op = op.lexeme;
            b->left = node;
            b->right = parseMultiplicative();
            node = b;
        }
        return node;
    }

    Expr* parseMultiplicative() {
        Expr* node = parseUnary();
        while (peek().type == TokenType::STAR || peek().type == TokenType::SLASH || peek().type == TokenType::PERCENT) {
            const Token& op = advance();
            Expr* b = new Expr();
            b->kind = EXPR_BINARY;
            b->line = op.line;
            b->column = op.column;
            b->op = op.lexeme;
            b->left = node;
            b->right = parseUnary();
            node = b;
        }
        return node;
    }

    Expr* parseUnary() {
        if (peek().type == TokenType::MINUS || peek().type == TokenType::NOT) {
            const Token& op = advance();
            Expr* u = new Expr();
            u->kind = EXPR_UNARY;
            u->line = op.line;
            u->column = op.column;
            u->op = op.lexeme;
            u->operand = parseUnary();
            return u;
        }
        return parsePrimary();
    }

    Expr* parsePrimary() {
        const Token& tok = peek();
        if (tok.type == TokenType::INT_LIT) {
            advance();
            Expr* l = new Expr();
            l->kind = EXPR_LITERAL; l->line = tok.line; l->column = tok.column;
            l->typeName = "num"; l->intVal = tok.intVal;
            return l;
        }
        if (tok.type == TokenType::REAL_LIT) {
            advance();
            Expr* l = new Expr();
            l->kind = EXPR_LITERAL; l->line = tok.line; l->column = tok.column;
            l->typeName = "dec"; l->realVal = tok.realVal;
            return l;
        }
        if (tok.type == TokenType::CHAR_LIT) {
            advance();
            Expr* l = new Expr();
            l->kind = EXPR_LITERAL; l->line = tok.line; l->column = tok.column;
            l->typeName = "char"; l->strVal = tok.strVal;
            return l;
        }
        if (tok.type == TokenType::TEXT_LIT) {
            advance();
            Expr* l = new Expr();
            l->kind = EXPR_LITERAL; l->line = tok.line; l->column = tok.column;
            l->typeName = "text"; l->strVal = tok.strVal;
            return l;
        }
        if (tok.type == TokenType::TRUE || tok.type == TokenType::FALSE) {
            advance();
            Expr* l = new Expr();
            l->kind = EXPR_LITERAL; l->line = tok.line; l->column = tok.column;
            l->typeName = "truth"; l->boolVal = tok.boolVal;
            return l;
        }
        if (tok.type == TokenType::IDENT) {
            advance();
            if (match(TokenType::LPAREN)) {
                Expr* c = new Expr();
                c->kind = EXPR_CALL; c->line = tok.line; c->column = tok.column;
                c->name = tok.lexeme;
                if (peek().type != TokenType::RPAREN) {
                    c->args.push_back(parseExpr());
                    while (match(TokenType::COMMA)) c->args.push_back(parseExpr());
                }
                expect(TokenType::RPAREN, "Expected ')' after call arguments");
                return c;
            }
            if (match(TokenType::LBRACKET)) {
                Expr* a = new Expr();
                a->kind = EXPR_ARRAY; a->line = tok.line; a->column = tok.column;
                a->name = tok.lexeme; a->index = parseExpr();
                expect(TokenType::RBRACKET, "Expected ']' after array index");
                return a;
            }
            Expr* id = new Expr();
            id->kind = EXPR_IDENT; id->line = tok.line; id->column = tok.column;
            id->name = tok.lexeme;
            return id;
        }
        if (match(TokenType::LPAREN)) {
            Expr* e = parseExpr();
            expect(TokenType::RPAREN, "Expected ')'");
            return e;
        }
        ParseError err("Unexpected token '" + tok.lexeme + "' in expression", tok.line, tok.column);
        errors.push_back(err.what());
        throw err;
    }

public:
    StringList errors;
    explicit Parser(const TokenList& tokens) : tokens_(tokens) {}

    Program parse() {
        Program prog;
        try {
            const Token& tok = expect(TokenType::QUEST, "Program must start with 'quest <Name> {'");
            const Token& nameTok = expect(TokenType::IDENT, "Expected quest name identifier");
            expect(TokenType::LBRACE, "Expected '{' after quest name");
            prog.line = tok.line;
            prog.column = tok.column;
            prog.name = nameTok.lexeme;
            while (peek().type != TokenType::RBRACE && peek().type != TokenType::EOF_TOK) {
                try {
                    if (peek().type == TokenType::MIND) prog.tasks.push_back(parseMindDecl());
                    else prog.statements.push_back(parseStmt());
                } catch (const ParseError&) {
                    synchronize();
                }
            }
            expect(TokenType::RBRACE, "Expected '}' at end of quest");
        } catch (const ParseError&) {}
        return prog;
    }
};

} // namespace vision
