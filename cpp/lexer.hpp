#pragma once

#include "tokens.hpp"
#include <cctype>
#include <string>

using namespace std;

namespace vision {

struct LexicalError {
    string message;
    int line;
    int column;

    string str() const {
        return "LexicalError at " + to_string(line) + ":" + to_string(column) + ": " + message;
    }
};

MAKE_LINKED_LIST(LexErrorList, LexicalError)

/** Two-buffer sentinel input scheme for Phase 2 Lexical Analysis. */
class InputBuffer {
    static constexpr char SENTINEL = '\0';
    string source_;
    size_t bufSize_;
    size_t cursor_ = 0;
    string bufA_, bufB_;
    int active_ = 0;
    size_t pos_ = 0;

    void loadBuffer(int which) {
        size_t take = min(bufSize_, source_.size() - cursor_);
        string chunk = source_.substr(cursor_, take);
        cursor_ += take;
        chunk.push_back(SENTINEL);
        if (which == 0) bufA_ = move(chunk);
        else bufB_ = move(chunk);
        active_ = which;
        pos_ = 0;
    }

public:
    int line = 1;
    int column = 1;

    explicit InputBuffer(string source, size_t bufferSize = 4096)
        : source_(move(source)), bufSize_(bufferSize) {
        loadBuffer(0);
    }

    char peek() {
        const string& buf = (active_ == 0) ? bufA_ : bufB_;
        char ch = buf[pos_];
        if (ch == SENTINEL) {
            if (cursor_ < source_.size()) {
                loadBuffer(1 - active_);
                const string& nextBuf = (active_ == 0) ? bufA_ : bufB_;
                return nextBuf[pos_];
            }
            return '\0';
        }
        return ch;
    }

    char advance() {
        char ch = peek();
        if (ch == '\0') return '\0';
        pos_++;
        if (ch == '\n') {
            line++;
            column = 1;
        } else {
            column++;
        }
        return ch;
    }
};

class Lexer {
    InputBuffer buf_;

    char decodeEscape(char esc) {
        switch (esc) {
            case 'n': return '\n';
            case 't': return '\t';
            case '\\': return '\\';
            case '"': return '"';
            case '\'': return '\'';
            default: return esc;
        }
    }

    void scanBlockComment(int sLine, int sCol) {
        buf_.advance();
        while (true) {
            char ch = buf_.advance();
            if (ch == '\0') {
                errors.push_back({"Unterminated block comment", sLine, sCol});
                return;
            }
            if (ch == '*' && buf_.peek() == '/') {
                buf_.advance();
                return;
            }
        }
    }

    Token scanIdentOrKeyword(int sLine, int sCol) {
        string lex;
        while (buf_.peek() && (isalnum((unsigned char)buf_.peek()) || buf_.peek() == '_')) {
            lex.push_back(buf_.advance());
        }
        const KeywordMap& kw = getKeywords();
        const TokenType* found = kw.findPtr(lex);
        TokenType t = found ? *found : TokenType::IDENT;
        Token tok{t, lex, sLine, sCol};
        if (t == TokenType::TRUE) tok.boolVal = true;
        if (t == TokenType::FALSE) tok.boolVal = false;
        return tok;
    }

    Token scanNumber(int sLine, int sCol) {
        string lex;
        while (isdigit(static_cast<unsigned char>(buf_.peek()))) {
            lex.push_back(buf_.advance());
        }
        bool isReal = false;
        if (buf_.peek() == '.') {
            isReal = true;
            lex.push_back(buf_.advance());
            if (!isdigit(static_cast<unsigned char>(buf_.peek()))) {
                errors.push_back({"Malformed real literal: expected digit after '.'", sLine, sCol});
            }
            while (isdigit(static_cast<unsigned char>(buf_.peek()))) {
                lex.push_back(buf_.advance());
            }
        }
        Token tok{isReal ? TokenType::REAL_LIT : TokenType::INT_LIT, lex, sLine, sCol};
        if (isReal) tok.realVal = stod(lex);
        else tok.intVal = stoll(lex);
        return tok;
    }

public:
    TokenList tokens;
    LexErrorList errors;

    explicit Lexer(string source) : buf_(source) {}

    TokenList tokenize() {
        while (true) {
            char ch = buf_.peek();
            if (ch == '\0') {
                tokens.push_back(Token{TokenType::EOF_TOK, "", buf_.line, buf_.column});
                break;
            }
            if (isspace(static_cast<unsigned char>(ch))) {
                buf_.advance();
                continue;
            }
            int sLine = buf_.line, sCol = buf_.column;

            if (ch == '/') {
                buf_.advance();
                char nxt = buf_.peek();
                if (nxt == '/') {
                    while (buf_.peek() && buf_.peek() != '\n') buf_.advance();
                    continue;
                }
                if (nxt == '*') {
                    scanBlockComment(sLine, sCol);
                    continue;
                }
                if (nxt == '=') {
                    buf_.advance();
                    tokens.push_back(Token{TokenType::SLASH_ASSIGN, "/=", sLine, sCol});
                    continue;
                }
                tokens.push_back(Token{TokenType::SLASH, "/", sLine, sCol});
                continue;
            }

            if (isalpha(static_cast<unsigned char>(ch)) || ch == '_') {
                tokens.push_back(scanIdentOrKeyword(sLine, sCol));
                continue;
            }

            if (isdigit(static_cast<unsigned char>(ch))) {
                tokens.push_back(scanNumber(sLine, sCol));
                continue;
            }

            if (ch == '"') {
                buf_.advance();
                string val;
                bool ok = true;
                while (true) {
                    char c = buf_.peek();
                    if (c == '\0' || c == '\n') {
                        errors.push_back({"Unterminated string literal", sLine, sCol});
                        ok = false;
                        break;
                    }
                    if (c == '"') {
                        buf_.advance();
                        break;
                    }
                    if (c == '\\') {
                        buf_.advance();
                        val.push_back(decodeEscape(buf_.advance()));
                    } else {
                        val.push_back(buf_.advance());
                    }
                }
                if (ok) {
                    Token tok{TokenType::TEXT_LIT, "\"" + val + "\"", sLine, sCol};
                    tok.strVal = val;
                    tokens.push_back(tok);
                }
                continue;
            }

            if (ch == '\'') {
                buf_.advance();
                char c = buf_.advance();
                if (c == '\0' || c == '\n') {
                    errors.push_back({"Unterminated character literal", sLine, sCol});
                    continue;
                }
                char val = (c == '\\') ? decodeEscape(buf_.advance()) : c;
                if (buf_.peek() != '\'') {
                    errors.push_back({"Invalid character literal", sLine, sCol});
                    while (buf_.peek() && buf_.peek() != '\'' && buf_.peek() != '\n') buf_.advance();
                    if (buf_.peek() == '\'') buf_.advance();
                    continue;
                }
                buf_.advance();
                Token tok{TokenType::CHAR_LIT, string("'") + val + "'", sLine, sCol};
                tok.strVal = string(1, val);
                tokens.push_back(tok);
                continue;
            }

            if (string("+-*><=!").find(ch) != string::npos) {
                buf_.advance();
                char nxt = buf_.peek();
                string two = string(1, ch) + nxt;
                if (two == "+=") { buf_.advance(); tokens.push_back({TokenType::PLUS_ASSIGN, two, sLine, sCol}); continue; }
                if (two == "-=") { buf_.advance(); tokens.push_back({TokenType::MINUS_ASSIGN, two, sLine, sCol}); continue; }
                if (two == "*=") { buf_.advance(); tokens.push_back({TokenType::STAR_ASSIGN, two, sLine, sCol}); continue; }
                if (two == ">=") { buf_.advance(); tokens.push_back({TokenType::GE, two, sLine, sCol}); continue; }
                if (two == "<=") { buf_.advance(); tokens.push_back({TokenType::LE, two, sLine, sCol}); continue; }
                if (two == "==") { buf_.advance(); tokens.push_back({TokenType::EQ, two, sLine, sCol}); continue; }
                if (two == "!=") { buf_.advance(); tokens.push_back({TokenType::NE, two, sLine, sCol}); continue; }
                if (ch == '+') { tokens.push_back({TokenType::PLUS, "+", sLine, sCol}); continue; }
                if (ch == '-') { tokens.push_back({TokenType::MINUS, "-", sLine, sCol}); continue; }
                if (ch == '*') { tokens.push_back({TokenType::STAR, "*", sLine, sCol}); continue; }
                if (ch == '>') { tokens.push_back({TokenType::GT, ">", sLine, sCol}); continue; }
                if (ch == '<') { tokens.push_back({TokenType::LT, "<", sLine, sCol}); continue; }
                if (ch == '=') { tokens.push_back({TokenType::ASSIGN, "=", sLine, sCol}); continue; }
                errors.push_back({"Unexpected operator '!' (use 'not')", sLine, sCol});
                continue;
            }

            TokenType single = TokenType::EOF_TOK;
            switch (ch) {
                case '{': single = TokenType::LBRACE; break;
                case '}': single = TokenType::RBRACE; break;
                case '(': single = TokenType::LPAREN; break;
                case ')': single = TokenType::RPAREN; break;
                case '[': single = TokenType::LBRACKET; break;
                case ']': single = TokenType::RBRACKET; break;
                case ';': single = TokenType::SEMI; break;
                case ',': single = TokenType::COMMA; break;
                case ':': single = TokenType::COLON; break;
                case '%': single = TokenType::PERCENT; break;
                default: break;
            }
            if (single != TokenType::EOF_TOK) {
                buf_.advance();
                tokens.push_back({single, string(1, ch), sLine, sCol});
                continue;
            }

            char bad = buf_.advance();
            errors.push_back({string("Unexpected character '") + bad + "'", sLine, sCol});
        }
        return tokens;
    }
};

} // namespace vision
