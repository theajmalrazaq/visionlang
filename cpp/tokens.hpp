#pragma once

#include <cstddef>
#include <sstream>
#include <string>

using namespace std;

namespace vision {

// Linked-list macro on the heap (new Node / delete, zero <vector> or <> templates)
#define MAKE_LINKED_LIST(ListName, T) \
struct ListName##Node { T data; ListName##Node* next; }; \
class ListName { \
    typedef T ElemType; \
    ListName##Node* head_ = nullptr; \
    ListName##Node* tail_ = nullptr; \
    size_t size_ = 0; \
    void copyFrom(const ListName& other) { \
        ListName##Node* cur = other.head_; \
        while (cur) { push_back(cur->data); cur = cur->next; } \
    } \
public: \
    ListName() = default; \
    explicit ListName(size_t n) { \
        for (size_t i = 0; i < n; i++) push_back(ElemType()); \
    } \
    ListName(size_t n, const ElemType& val) { \
        for (size_t i = 0; i < n; i++) push_back(val); \
    } \
    ListName(const ListName& other) { copyFrom(other); } \
    ListName& operator=(const ListName& other) { \
        if (this == &other) return *this; \
        clear(); copyFrom(other); return *this; \
    } \
    ~ListName() { clear(); } \
    void push_back(const ElemType& val) { \
        ListName##Node* n = new ListName##Node{val, nullptr}; \
        if (!head_) { head_ = tail_ = n; } \
        else { tail_->next = n; tail_ = n; } \
        size_++; \
    } \
    void pop_back() { \
        if (!head_) return; \
        if (head_ == tail_) { delete head_; head_ = tail_ = nullptr; size_ = 0; return; } \
        ListName##Node* cur = head_; \
        while (cur->next != tail_) cur = cur->next; \
        delete tail_; tail_ = cur; tail_->next = nullptr; size_--; \
    } \
    void clear() { \
        ListName##Node* cur = head_; \
        while (cur) { ListName##Node* nxt = cur->next; delete cur; cur = nxt; } \
        head_ = tail_ = nullptr; size_ = 0; \
    } \
    void erase_at(size_t idx) { \
        if (idx >= size_) return; \
        if (idx == 0) { \
            ListName##Node* tmp = head_; head_ = head_->next; \
            if (!head_) tail_ = nullptr; \
            delete tmp; size_--; return; \
        } \
        ListName##Node* prev = head_; \
        for (size_t i = 0; i + 1 < idx; i++) prev = prev->next; \
        ListName##Node* target = prev->next; \
        prev->next = target->next; \
        if (target == tail_) tail_ = prev; \
        delete target; size_--; \
    } \
    size_t size() const { return size_; } \
    bool empty() const { return size_ == 0; } \
    ElemType& operator[](size_t idx) { \
        ListName##Node* cur = head_; \
        for (size_t i = 0; i < idx; i++) cur = cur->next; \
        return cur->data; \
    } \
    const ElemType& operator[](size_t idx) const { \
        ListName##Node* cur = head_; \
        for (size_t i = 0; i < idx; i++) cur = cur->next; \
        return cur->data; \
    } \
    ElemType& front() { return head_->data; } \
    const ElemType& front() const { return head_->data; } \
    ElemType& back() { return tail_->data; } \
    const ElemType& back() const { return tail_->data; } \
};

// Linked-list key-value map on the heap
#define MAKE_LINKED_MAP(MapName, KeyT, ValT) \
struct MapName##Entry { KeyT key; ValT value; }; \
struct MapName##Node { MapName##Entry data; MapName##Node* next; }; \
class MapName { \
    typedef KeyT KType; \
    typedef ValT VType; \
    MapName##Node* head_ = nullptr; \
    MapName##Node* tail_ = nullptr; \
    size_t size_ = 0; \
    void copyFrom(const MapName& other) { \
        MapName##Node* cur = other.head_; \
        while (cur) { set(cur->data.key, cur->data.value); cur = cur->next; } \
    } \
public: \
    MapName() = default; \
    MapName(const MapName& other) { copyFrom(other); } \
    MapName& operator=(const MapName& other) { \
        if (this == &other) return *this; \
        clear(); copyFrom(other); return *this; \
    } \
    ~MapName() { clear(); } \
    bool has(const KType& k) const { return findPtr(k) != nullptr; } \
    VType* findPtr(const KType& k) { \
        MapName##Node* cur = head_; \
        while (cur) { if (cur->data.key == k) return &cur->data.value; cur = cur->next; } \
        return nullptr; \
    } \
    const VType* findPtr(const KType& k) const { \
        MapName##Node* cur = head_; \
        while (cur) { if (cur->data.key == k) return &cur->data.value; cur = cur->next; } \
        return nullptr; \
    } \
    VType& operator[](const KType& k) { \
        VType* p = findPtr(k); \
        if (p) return *p; \
        MapName##Node* n = new MapName##Node{{k, VType()}, nullptr}; \
        if (!head_) { head_ = tail_ = n; } \
        else { tail_->next = n; tail_ = n; } \
        size_++; \
        return n->data.value; \
    } \
    void set(const KType& k, const VType& v) { (*this)[k] = v; } \
    void eraseAt(size_t idx) { \
        if (idx >= size_) return; \
        if (idx == 0) { \
            MapName##Node* tmp = head_; head_ = head_->next; \
            if (!head_) tail_ = nullptr; \
            delete tmp; size_--; return; \
        } \
        MapName##Node* prev = head_; \
        for (size_t i = 0; i + 1 < idx; i++) prev = prev->next; \
        MapName##Node* target = prev->next; \
        prev->next = target->next; \
        if (target == tail_) tail_ = prev; \
        delete target; size_--; \
    } \
    void eraseKey(const KType& k) { \
        MapName##Node* prev = nullptr; \
        MapName##Node* cur = head_; \
        while (cur) { \
            if (cur->data.key == k) { \
                if (prev) prev->next = cur->next; else head_ = cur->next; \
                if (cur == tail_) tail_ = prev; \
                delete cur; size_--; return; \
            } \
            prev = cur; cur = cur->next; \
        } \
    } \
    void clear() { \
        MapName##Node* cur = head_; \
        while (cur) { MapName##Node* nxt = cur->next; delete cur; cur = nxt; } \
        head_ = tail_ = nullptr; size_ = 0; \
    } \
    size_t size() const { return size_; } \
    bool empty() const { return size_ == 0; } \
    MapName##Entry& entry(size_t idx) { \
        MapName##Node* cur = head_; \
        for (size_t i = 0; i < idx; i++) cur = cur->next; \
        return cur->data; \
    } \
    const MapName##Entry& entry(size_t idx) const { \
        MapName##Node* cur = head_; \
        for (size_t i = 0; i < idx; i++) cur = cur->next; \
        return cur->data; \
    } \
};

MAKE_LINKED_LIST(StringList, string)
MAKE_LINKED_LIST(IntList, int)

inline bool stringListEquals(const StringList& a, const StringList& b) {
    if (a.size() != b.size()) return false;
    for (size_t i = 0; i < a.size(); i++) {
        if (a[i] != b[i]) return false;
    }
    return true;
}

class StringSet {
    StringList items_;
public:
    bool contains(const string& s) const {
        for (size_t i = 0; i < items_.size(); i++) if (items_[i] == s) return true;
        return false;
    }
    bool insert(const string& s) {
        if (contains(s)) return false;
        items_.push_back(s);
        return true;
    }
    size_t size() const { return items_.size(); }
    const string& operator[](size_t i) const { return items_[i]; }
};

MAKE_LINKED_MAP(StringIntMap, string, int)
MAKE_LINKED_MAP(StringSizeMap, string, size_t)
MAKE_LINKED_MAP(StringMap, string, string)

enum class TokenType {
    QUEST, MIND, GIVE,
    NUM, REAL, CHAR, ECHO, TRUTH, VOID,
    TRUE, FALSE,
    SENSE, ELSE, RECALL, TRACE, BASE,
    CYCLE, HOLD, ACT, HALT, NEXT,
    SPEAK, HEAR,
    AND, OR, NOT,
    IDENT, INT_LIT, REAL_LIT, CHAR_LIT, TEXT_LIT,
    PLUS, MINUS, STAR, SLASH, PERCENT,
    GT, LT, GE, LE, EQ, NE,
    ASSIGN, PLUS_ASSIGN, MINUS_ASSIGN, STAR_ASSIGN, SLASH_ASSIGN,
    LBRACE, RBRACE, LPAREN, RPAREN, LBRACKET, RBRACKET, SEMI, COMMA, COLON,
    EOF_TOK
};

inline string tokenTypeName(TokenType t) {
    switch (t) {
        case TokenType::QUEST: return "QUEST";
        case TokenType::MIND: return "MIND";
        case TokenType::GIVE: return "GIVE";
        case TokenType::NUM: return "NUM";
        case TokenType::REAL: return "REAL";
        case TokenType::CHAR: return "CHAR";
        case TokenType::ECHO: return "ECHO";
        case TokenType::TRUTH: return "TRUTH";
        case TokenType::VOID: return "VOID";
        case TokenType::TRUE: return "TRUE";
        case TokenType::FALSE: return "FALSE";
        case TokenType::SENSE: return "SENSE";
        case TokenType::ELSE: return "ELSE";
        case TokenType::RECALL: return "RECALL";
        case TokenType::TRACE: return "TRACE";
        case TokenType::BASE: return "BASE";
        case TokenType::CYCLE: return "CYCLE";
        case TokenType::HOLD: return "HOLD";
        case TokenType::ACT: return "ACT";
        case TokenType::HALT: return "HALT";
        case TokenType::NEXT: return "NEXT";
        case TokenType::SPEAK: return "SPEAK";
        case TokenType::HEAR: return "HEAR";
        case TokenType::AND: return "AND";
        case TokenType::OR: return "OR";
        case TokenType::NOT: return "NOT";
        case TokenType::IDENT: return "IDENT";
        case TokenType::INT_LIT: return "INT_LIT";
        case TokenType::REAL_LIT: return "REAL_LIT";
        case TokenType::CHAR_LIT: return "CHAR_LIT";
        case TokenType::TEXT_LIT: return "TEXT_LIT";
        case TokenType::PLUS: return "PLUS";
        case TokenType::MINUS: return "MINUS";
        case TokenType::STAR: return "STAR";
        case TokenType::SLASH: return "SLASH";
        case TokenType::PERCENT: return "PERCENT";
        case TokenType::GT: return "GT";
        case TokenType::LT: return "LT";
        case TokenType::GE: return "GE";
        case TokenType::LE: return "LE";
        case TokenType::EQ: return "EQ";
        case TokenType::NE: return "NE";
        case TokenType::ASSIGN: return "ASSIGN";
        case TokenType::PLUS_ASSIGN: return "PLUS_ASSIGN";
        case TokenType::MINUS_ASSIGN: return "MINUS_ASSIGN";
        case TokenType::STAR_ASSIGN: return "STAR_ASSIGN";
        case TokenType::SLASH_ASSIGN: return "SLASH_ASSIGN";
        case TokenType::LBRACE: return "LBRACE";
        case TokenType::RBRACE: return "RBRACE";
        case TokenType::LPAREN: return "LPAREN";
        case TokenType::RPAREN: return "RPAREN";
        case TokenType::LBRACKET: return "LBRACKET";
        case TokenType::RBRACKET: return "RBRACKET";
        case TokenType::SEMI: return "SEMI";
        case TokenType::COMMA: return "COMMA";
        case TokenType::COLON: return "COLON";
        case TokenType::EOF_TOK: return "EOF";
    }
    return "UNKNOWN";
}

MAKE_LINKED_MAP(KeywordMap, string, TokenType)

inline const KeywordMap& getKeywords() {
    static KeywordMap kw;
    if (kw.empty()) {
        kw.set("quest", TokenType::QUEST); kw.set("func", TokenType::MIND); kw.set("giveup", TokenType::GIVE);
        kw.set("num", TokenType::NUM); kw.set("dec", TokenType::REAL); kw.set("char", TokenType::CHAR);
        kw.set("text", TokenType::ECHO); kw.set("truth", TokenType::TRUTH); kw.set("void", TokenType::VOID);
        kw.set("true", TokenType::TRUE); kw.set("false", TokenType::FALSE);
        kw.set("if", TokenType::SENSE); kw.set("else", TokenType::ELSE);
        kw.set("recall", TokenType::RECALL); kw.set("trace", TokenType::TRACE); kw.set("base", TokenType::BASE);
        kw.set("cycle", TokenType::CYCLE); kw.set("hold", TokenType::HOLD); kw.set("act", TokenType::ACT);
        kw.set("halt", TokenType::HALT); kw.set("next", TokenType::NEXT);
        kw.set("show", TokenType::SPEAK); kw.set("hear", TokenType::HEAR);
        kw.set("and", TokenType::AND); kw.set("or", TokenType::OR); kw.set("not", TokenType::NOT);
    }
    return kw;
}

struct Token {
    TokenType type;
    string lexeme;
    int line;
    int column;
    string strVal;
    long long intVal = 0;
    double realVal = 0.0;
    bool boolVal = false;

    string toString() const {
        ostringstream os;
        os << "Token(" << tokenTypeName(type) << ", \"" << lexeme << "\", " << line << ":" << column << ")";
        return os.str();
    }
};

MAKE_LINKED_LIST(TokenList, Token)

} // namespace vision
