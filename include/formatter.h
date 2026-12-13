#ifndef VOX_FORMATTER_H
#define VOX_FORMATTER_H

// ============================================================
// vox fmt  token 
//
// **/// token**
//   - 
//   - 
//   -  /  / 
//
// 
//   - 4  { }  ; 
//   - //
//   - `ref const`  `const ref`
//   - `//comment`  `// comment`
//   - 
// ============================================================

#include <string>
#include <vector>
#include <cctype>
#include <algorithm>

#include "lexer.h"
#include "token.h"

class VoxFormatter {
public:
    static std::string format(const std::string& source, bool addBraces = false){
        Lexer lex(source, "<fmt>");
        lex.emitComments(true);
        std::vector<Token> toks = lex.tokenize();
        if (addBraces) toks = insertBraces(std::move(toks));
        VoxFormatter f(std::move(toks));
        return f.run();
    }

    // ------------------------------------------------------------
    // --braces if / else / while / for / foreach / do
    //            { }token  token
    // ------------------------------------------------------------
    static std::vector<Token> insertBraces(std::vector<Token> in){
        struct Pass {
            const std::vector<Token>& in;
            std::vector<Token> out;
            std::size_t i = 0;

            explicit Pass(const std::vector<Token>& src) : in(src) {}

            static bool isBlockOpen(const Token& prev){
                switch (prev.type){
                case TokenType::Identifier:
                case TokenType::RParen:
                case TokenType::KwElse:
                case TokenType::KwTry:
                case TokenType::KwFinally:
                case TokenType::KwDo:
                case TokenType::Arrow:
                    return true;
                default: return false;
                }
            }

            void copy(){ out.push_back(in[i]); i++; }
            void brace(TokenType type, const char* text, int line){
                Token t(type, text, line, 0);
                t.raw = text;
                out.push_back(t);
            }

            void copyParens(){
                int depth = 0;
                while (i < in.size() && in[i].type != TokenType::END){
                    if (in[i].type == TokenType::LParen) depth++;
                    else if (in[i].type == TokenType::RParen){
                        copy();
                        depth--;
                        if (depth == 0) return;
                        continue;
                    }
                    copy();
                }
            }

            void copyBlock(){
                copy();   // {
                while (i < in.size() && in[i].type != TokenType::RBrace &&
                       in[i].type != TokenType::END){
                    stmt();
                }
                if (i < in.size() && in[i].type == TokenType::RBrace) copy();
            }

            void body(){
                // determine 
                std::size_t n = i;
                while (n < in.size() && in[n].type == TokenType::Comment) n++;
                if (n < in.size() && in[n].type == TokenType::LBrace){
                    copyBlock();
                    return;
                }
                int line = (n < in.size()) ? in[n].line : 1;
                brace(TokenType::LBrace, "{", line);
                while (i < n) copy();     // 
                stmt();
                brace(TokenType::RBrace, "}", line);
            }

            void stmt(){
                if (i >= in.size() || in[i].type == TokenType::END) return;
                TokenType t = in[i].type;

                if (t == TokenType::Comment){ copy(); return; }

                if (t == TokenType::KwIf){
                    copy();
                    copyParens();
                    body();
                    if (i < in.size() && in[i].type == TokenType::KwElse){
                        copy();
                        std::size_t n = i;
                        while (n < in.size() && in[n].type == TokenType::Comment) n++;
                        if (n < in.size() && in[n].type == TokenType::KwIf) stmt();
                        else body();
                    }
                    return;
                }
                if (t == TokenType::KwWhile || t == TokenType::KwFor ||
                    t == TokenType::KwForeach || t == TokenType::KwSwitch ||
                    t == TokenType::KwWith){
                    copy();
                    copyParens();
                    body();
                    return;
                }
                if (t == TokenType::KwDo){
                    copy();
                    body();
                    if (i < in.size() && in[i].type == TokenType::KwWhile){
                        copy();
                        copyParens();
                    }
                    if (i < in.size() && in[i].type == TokenType::Semicolon) copy();
                    return;
                }
                if (t == TokenType::KwTry){
                    copy();
                    body();
                    while (i < in.size() && in[i].type == TokenType::KwCatch){
                        copy();
                        if (i < in.size() && in[i].type == TokenType::LParen) copyParens();
                        body();
                    }
                    if (i < in.size() && in[i].type == TokenType::KwFinally){
                        copy();
                        body();
                    }
                    return;
                }

                //  /  / 
                int depth = 0;
                while (i < in.size() && in[i].type != TokenType::END){
                    TokenType tt = in[i].type;
                    if (tt == TokenType::Comment){ copy(); continue; }
                    if (tt == TokenType::LParen || tt == TokenType::LBracket) depth++;
                    else if (tt == TokenType::RParen || tt == TokenType::RBracket){
                        depth = std::max(0, depth - 1);
                    }
                    else if (tt == TokenType::LBrace && depth == 0){
                        bool block = (out.size() > 0) && isBlockOpen(out.back());
                        if (block){
                            copyBlock();
                            return;
                        }
                        // dict 
                        int bd = 0;
                        do {
                            if (in[i].type == TokenType::LBrace) bd++;
                            else if (in[i].type == TokenType::RBrace) bd--;
                            copy();
                        } while (i < in.size() && bd > 0);
                        continue;
                    }
                    if (tt == TokenType::Semicolon && depth == 0){
                        copy();
                        return;
                    }
                    copy();
                }
            }

            std::vector<Token> run(){
                while (i < in.size() && in[i].type != TokenType::END) stmt();
                if (i < in.size()) out.push_back(in[i]);   // END
                return out;
            }
        };

        Pass pass(in);
        return pass.run();
    }

private:
    explicit VoxFormatter(std::vector<Token> t) : _t(std::move(t)) {}

    std::vector<Token> _t;
    std::size_t _i = 0;
    std::string _out;
    int _indent = 0;
    int _paren = 0;
    int _bracket = 0;
    int _inlineBrace = 0;          //  { } dict 
    bool _lineStart = true;
    bool _prevUnary = false;
    int _lastLine = 0;
    bool _afterOpenBrace = false;
    std::vector<bool> _braceStack; // true = 

    // ----------  ----------
    static std::string textOf(const Token& t){ return t.raw.empty() ? t.value : t.raw; }

    const Token& tk(std::size_t k = 0) const {
        std::size_t idx = _i + k;
        if (idx >= _t.size()) idx = _t.size() ? _t.size() - 1 : 0;
        return _t[idx];
    }
    bool atEnd() const { return _i >= _t.size() || _t[_i].type == TokenType::END; }

    void put(const std::string& s){ _out += s; _lineStart = false; }
    void nl(){
        if (!_out.empty() && _out.back() != '\n') _out += '\n';
        _lineStart = true;
        _afterOpenBrace = false;
    }
    void putIndent(){
        if (_lineStart){
            _out.append((std::size_t)_indent * 4, ' ');
            _lineStart = false;
        }
    }

    static std::string typeNameOf(TokenType t){ return tokenTypeName(t); }

    static bool isWordType(TokenType t){
        if (t == TokenType::Comment || t == TokenType::END) return false;
        switch (t){
        case TokenType::Identifier:
        case TokenType::Number:
        case TokenType::FloatLiteral:
        case TokenType::StringLiteral:
        case TokenType::CharLiteral:
        case TokenType::True:
        case TokenType::False:
            return true;
        default: break;
        }
        std::string n = tokenTypeName(t);
        if (n.empty()) return false;
        return std::isalpha((unsigned char)n[0]) || n[0] == '_';
    }

    static bool isControlKeyword(TokenType t){
        switch (t){
        case TokenType::KwIf: case TokenType::KwWhile: case TokenType::KwFor:
        case TokenType::KwForeach: case TokenType::KwSwitch: case TokenType::KwCatch:
        case TokenType::KwTypeof: case TokenType::KwWith:
            return true;
        default: return false;
        }
    }

    static bool isBinaryOpType(TokenType t){
        switch (t){
        case TokenType::Equal: case TokenType::Plus: case TokenType::Sub:
        case TokenType::Mul: case TokenType::Div: case TokenType::Mod:
        case TokenType::EqualEqual: case TokenType::NotEqual:
        case TokenType::Less: case TokenType::Greater:
        case TokenType::LessEqual: case TokenType::GreaterEqual:
        case TokenType::Amp: case TokenType::AmpAmp:
        case TokenType::Pipe: case TokenType::PipePipe: case TokenType::Caret:
        case TokenType::Shl: case TokenType::Shr:
        case TokenType::PlusEqual: case TokenType::SubEqual:
        case TokenType::MulEqual: case TokenType::DivEqual: case TokenType::ModEqual:
        case TokenType::NullCoalescing: case TokenType::Arrow: case TokenType::ArrowRight:
        case TokenType::KwIs: case TokenType::KwIn:
            return true;
        default: return false;
        }
    }

    static bool isUnaryCapable(TokenType t){
        return t == TokenType::Sub || t == TokenType::Plus ||
               t == TokenType::Bang || t == TokenType::Tilde ||
               t == TokenType::Amp || t == TokenType::Mul;
    }

    //  token 
    bool curIsUnary() const {
        if (!isUnaryCapable(tk().type)) return false;
        if (_i == 0) return true;
        const Token& p = tk(-1);
        if (p.type == TokenType::Comment) return true;
        if (isBinaryOpType(p.type)) return true;
        switch (p.type){
        case TokenType::LParen: case TokenType::LBracket: case TokenType::LBrace:
        case TokenType::Comma: case TokenType::Semicolon: case TokenType::Colon:
        case TokenType::Equal: case TokenType::Arrow: case TokenType::ArrowRight:
        case TokenType::At:
            return true;
        default: break;
        }
        // return -1 / raise ... -1 
        if (p.type == TokenType::KwReturn || p.type == TokenType::KwRaise) return true;
        return false;
    }

    //  `{`dict 
    bool isExprBrace() const {
        if (_i == 0) return false;
        const Token& p = tk(-1);
        switch (p.type){
        case TokenType::Equal: case TokenType::PlusEqual: case TokenType::SubEqual:
        case TokenType::MulEqual: case TokenType::DivEqual: case TokenType::ModEqual:
        case TokenType::LParen: case TokenType::LBracket: case TokenType::Comma:
        case TokenType::Colon: case TokenType::KwReturn: case TokenType::Arrow:
            return true;
        default:
            return false;
        }
    }

    //  _i  {  } 
    bool matchingBraceSameLine() const {
        int depth = 0;
        int startLine = tk().line;
        for (std::size_t k = _i; k < _t.size(); ++k){
            const Token& t = _t[k];
            if (t.type == TokenType::END) break;
            if (t.type == TokenType::Comment) continue;
            if (t.type == TokenType::LBrace) depth++;
            else if (t.type == TokenType::RBrace){
                depth--;
                if (depth == 0) return t.line == startLine;
            }
        }
        return false;
    }

    // < ... >  ( ) , ; = . [ { 
    bool isGenericOpen() const {
        int depth = 0;
        for (std::size_t k = _i; k < _t.size(); ++k){
            const Token& t = _t[k];
            if (t.type == TokenType::END) return false;
            if (t.type == TokenType::Comment) continue;
            if (t.type == TokenType::Less){ depth++; continue; }
            if (t.type == TokenType::Greater){
                depth--;
                if (depth == 0){
                    std::size_t n = k + 1;
                    while (n < _t.size() && _t[n].type == TokenType::Comment) n++;
                    if (n >= _t.size()) return true;
                    TokenType nt = _t[n].type;
                    switch (nt){
                    case TokenType::LParen: case TokenType::RParen:
                    case TokenType::Comma: case TokenType::Semicolon:
                    case TokenType::Equal: case TokenType::Dot:
                    case TokenType::LBracket: case TokenType::LBrace:
                    case TokenType::Greater: case TokenType::Arrow:
                    case TokenType::ArrowRight: case TokenType::Colon:
                    case TokenType::Question:
                        return true;
                    default:
                        return false;
                    }
                }
                continue;
            }
            // 
            switch (t.type){
            case TokenType::Identifier: case TokenType::Number:
            case TokenType::Comma: case TokenType::Dot: case TokenType::Colon:
            case TokenType::Question: case TokenType::LBracket: case TokenType::RBracket:
            case TokenType::Amp: case TokenType::Mul: case TokenType::KwAny:
            case TokenType::KwWeak: case TokenType::KwList: case TokenType::KwDict:
            case TokenType::KwFinalList: case TokenType::KwFinalDict:
            case TokenType::KwInt: case TokenType::KwString: case TokenType::KwBool:
            case TokenType::KwFloat: case TokenType::KwDouble: case TokenType::KwChar:
            case TokenType::KwVoid: case TokenType::KwInt8: case TokenType::KwInt16:
            case TokenType::KwInt32: case TokenType::KwInt64: case TokenType::KwUInt8:
            case TokenType::KwUInt16: case TokenType::KwUInt32: case TokenType::KwUInt64:
            case TokenType::KwByte: case TokenType::KwTuple:
                break;
            default:
                return false;
            }
        }
        return false;
    }

    static bool isOptionalQuestion(size_t nextTypeKnown, TokenType nt){
        (void)nextTypeKnown;
        switch (nt){
        case TokenType::RParen: case TokenType::Comma: case TokenType::Greater:
        case TokenType::Equal: case TokenType::Semicolon: case TokenType::Dot:
        case TokenType::RBracket: case TokenType::Colon: case TokenType::LBrace:
        case TokenType::Question:
            return true;
        default: return false;
        }
    }

    static bool isWordAfterBrace(TokenType t){
        return t == TokenType::KwElse || t == TokenType::KwCatch ||
               t == TokenType::KwFinally || t == TokenType::KwWhile;
    }

    bool spaceBetween(const Token& p, const Token& c) const {
        //  emitComment 
        if (c.type == TokenType::Comment || p.type == TokenType::Comment) return true;

        // 
        if (c.type == TokenType::RParen || c.type == TokenType::RBracket ||
            c.type == TokenType::Comma || c.type == TokenType::Semicolon ||
            c.type == TokenType::Dot) return false;

        // 
        if (p.type == TokenType::LParen || p.type == TokenType::LBracket ||
            p.type == TokenType::Dot || p.type == TokenType::At) return false;

        // 
        if (p.type == TokenType::Comma) return true;

        //  vs 
        if (c.type == TokenType::Question){
            return !isOptionalQuestion(1, tk(1).type);
        }
        if (p.type == TokenType::Question) return false;

        // 
        if (c.type == TokenType::Colon) return false;
        if (p.type == TokenType::Colon) return _bracket == 0;

        //  /  (
        if (c.type == TokenType::LParen){
            if (isControlKeyword(p.type)) return true;
            if (p.type == TokenType::KwNew) return false;
            if (isBinaryOpType(p.type)) return true;
            return false;
        }
        //  vs  [
        if (c.type == TokenType::LBracket){
            if (p.type == TokenType::Identifier || p.type == TokenType::RParen ||
                p.type == TokenType::RBracket) return false;
            return true;
        }
        // / {
        if (c.type == TokenType::LBrace){
            if (p.type == TokenType::LParen || p.type == TokenType::LBracket ||
                p.type == TokenType::Comma) return false;
            return true;
        }
        // } else / } catch ...
        if (p.type == TokenType::RBrace && isWordAfterBrace(c.type)) return true;

        if (isBinaryOpType(c.type)){
            if (curIsUnary()) return isWordType(p.type) || p.type == TokenType::RParen ||
                                    p.type == TokenType::RBracket || p.type == TokenType::RBrace;
            return true;
        }
        if (isBinaryOpType(p.type)){
            if (_prevUnary) return false;
            return true;
        }

        if (isWordType(c.type) && (isWordType(p.type) || p.type == TokenType::RParen ||
                                   p.type == TokenType::RBracket || p.type == TokenType::RBrace)){
            return true;
        }
        if (isWordType(c.type) && p.type == TokenType::Bang) return false;
        return false;
    }

    // ----------  ----------
    static std::string normalizeLineComment(const std::string& raw){
        std::string body = raw.size() > 2 ? raw.substr(2) : "";
        while (!body.empty() && (body.back() == ' ' || body.back() == '\t')) body.pop_back();
        if (!body.empty() && body[0] != ' ' && body[0] != '/' && body[0] != '!'){
            body = " " + body;
        }
        return "//" + body;
    }

    void emitComment(){
        const Token& c = tk();
        std::string rawText = textOf(c);
        bool lineComment = rawText.rfind("//", 0) == 0;
        std::string text = lineComment ? normalizeLineComment(rawText) : rawText;
        if (!_lineStart){
            put(" ");
        } else {
            putIndent();
        }
        put(text);
        _lastLine = c.line;
        _i++;
        if (lineComment){
            nl();
        } else {
            // 
            if (atEnd() || tk().line > c.line) nl();
        }
    }

    // ----------  ----------

    // ------------------------------------------------------------
    // 超长块表达式：按分号拆分，而不是逗号。
    // ------------------------------------------------------------
    static std::string wrapLongBlocks(const std::string& src) {
        const std::size_t kMax = 100;
        std::vector<std::string> lines;
        std::size_t p = 0;
        while (p <= src.size()) {
            std::size_t e = src.find('\n', p);
            if (e == std::string::npos) e = src.size();
            lines.push_back(src.substr(p, e - p));
            if (e == src.size()) break;
            p = e + 1;
        }
        std::vector<std::string> out;
        for (const auto& raw : lines) {
            if (raw.size() <= kMax) { out.push_back(raw); continue; }

            int open = -1, close = -1;
            bool inStr = false; char quote = 0; bool esc = false;
            for (int i = 0; i < (int)raw.size(); ++i) {
                char ch = raw[i];
                if (inStr) {
                    if (esc) { esc = false; continue; }
                    if (ch == '\\') { esc = true; continue; }
                    if (ch == quote) inStr = false;
                    continue;
                }
                if (ch == '"' || ch == '\'') { inStr = true; quote = ch; continue; }
                if (ch != '(') continue;
                // 跳过 for/while/if 的控制括号
                int w = i - 1;
                while (w >= 0 && (raw[w] == ' ' || raw[w] == '\t')) --w;
                int we = w;
                while (w >= 0 && (std::isalnum((unsigned char)raw[w]) || raw[w] == '_')) --w;
                std::string word = raw.substr(w + 1, we - w);
                if (word == "for" || word == "while" || word == "if" || word == "switch") continue;

                int depth = 1;
                bool str2 = false; char q2 = 0; bool esc2 = false;
                int semi = 0;
                for (int j = i + 1; j < (int)raw.size(); ++j) {
                    char c2 = raw[j];
                    if (str2) {
                        if (esc2) { esc2 = false; continue; }
                        if (c2 == '\\') { esc2 = true; continue; }
                        if (c2 == q2) str2 = false;
                        continue;
                    }
                    if (c2 == '"' || c2 == '\'') { str2 = true; q2 = c2; continue; }
                    if (c2 == '(') ++depth;
                    else if (c2 == ')') {
                        --depth;
                        if (depth == 0) { close = j; break; }
                    } else if (c2 == ';' && depth == 1) {
                        ++semi;
                    }
                }
                if (close >= 0 && semi >= 1) { open = i; break; }
            }
            if (open < 0 || close < 0) { out.push_back(raw); continue; }

            std::vector<int> semis;
            int depth = 1;
            bool str2 = false; char q2 = 0; bool esc2 = false;
            for (int j = open + 1; j < close; ++j) {
                char c2 = raw[j];
                if (str2) {
                    if (esc2) { esc2 = false; continue; }
                    if (c2 == '\\') { esc2 = true; continue; }
                    if (c2 == q2) str2 = false;
                    continue;
                }
                if (c2 == '"' || c2 == '\'') { str2 = true; q2 = c2; continue; }
                if (c2 == '(' || c2 == '[' || c2 == '{') ++depth;
                else if (c2 == ')' || c2 == ']' || c2 == '}') --depth;
                else if (c2 == ';' && depth == 1) semis.push_back(j);
            }
            if (semis.empty()) { out.push_back(raw); continue; }

            std::string lead;
            for (char ch : raw) { if (ch == ' ' || ch == '\t') lead += ch; else break; }
            std::string inner = lead + "    ";
            out.push_back(raw.substr(0, open + 1));
            int start = open + 1;
            for (int sc : semis) {
                std::string stmt = raw.substr(start, sc - start);
                while (!stmt.empty() && (stmt.front() == ' ' || stmt.front() == '\t')) stmt.erase(stmt.begin());
                while (!stmt.empty() && (stmt.back() == ' ' || stmt.back() == '\t')) stmt.pop_back();
                if (!stmt.empty()) out.push_back(inner + stmt + ";");
                start = sc + 1;
            }
            std::string last = raw.substr(start, close - start);
            while (!last.empty() && (last.front() == ' ' || last.front() == '\t')) last.erase(last.begin());
            while (!last.empty() && (last.back() == ' ' || last.back() == '\t')) last.pop_back();
            if (!last.empty()) out.push_back(inner + last);
            out.push_back(lead + raw.substr(close));
        }
        std::string r;
        for (std::size_t i = 0; i < out.size(); ++i) {
            if (i) r += "\n";
            r += out[i];
        }
        return r;
    }

    // ------------------------------------------------------------
    // 超长列表/字典字面量换行：每行超过 100 列时，在顶层逗号处拆分。
    // ------------------------------------------------------------
    static std::string wrapLongLiterals(const std::string& src) {
        const std::size_t kMax = 100;
        std::vector<std::string> lines;
        std::size_t p = 0;
        while (p <= src.size()) {
            std::size_t e = src.find('\n', p);
            if (e == std::string::npos) e = src.size();
            lines.push_back(src.substr(p, e - p));
            if (e == src.size()) break;
            p = e + 1;
        }

        std::vector<std::string> out;
        for (const auto& raw : lines) {
            if (raw.size() <= kMax) { out.push_back(raw); continue; }

            int open = -1, close = -1;
            char openCh = 0, closeCh = 0;
            bool inStr = false; char quote = 0; bool esc = false;
            int depth = 0;
            for (int i = 0; i < (int)raw.size(); ++i) {
                char ch = raw[i];
                if (inStr) {
                    if (esc) { esc = false; continue; }
                    if (ch == '\\') { esc = true; continue; }
                    if (ch == quote) inStr = false;
                    continue;
                }
                if (ch == '"' || ch == '\'') { inStr = true; quote = ch; continue; }
                if (ch == '[') { if (i + 1 < (int)raw.size() && raw[i+1] == ']') continue; open = i; openCh = '['; closeCh = ']'; depth = 1; break; }
                if (ch == '{') {
                    int q = i - 1;
                    while (q >= 0 && (raw[q] == ' ' || raw[q] == '\t')) --q;
                    bool expr = q >= 0 && (raw[q] == '=' || raw[q] == '(' ||
                                           raw[q] == ',' || raw[q] == '[' ||
                                           raw[q] == ':' || raw[q] == '>');
                    if (expr) { open = i; openCh = '{'; closeCh = '}'; depth = 1; break; }
                }
            }
            if (open < 0) { out.push_back(raw); continue; }
            inStr = false; quote = 0; esc = false;
            for (int i = open + 1; i < (int)raw.size(); ++i) {
                char ch = raw[i];
                if (inStr) {
                    if (esc) { esc = false; continue; }
                    if (ch == '\\') { esc = true; continue; }
                    if (ch == quote) inStr = false;
                    continue;
                }
                if (ch == '"' || ch == '\'') { inStr = true; quote = ch; continue; }
                if (ch == openCh) ++depth;
                else if (ch == closeCh) {
                    --depth;
                    if (depth == 0) { close = i; break; }
                }
            }
            if (close < 0) { out.push_back(raw); continue; }

            std::vector<int> commas;
            depth = 0; inStr = false; quote = 0; esc = false;
            for (int i = open + 1; i < close; ++i) {
                char ch = raw[i];
                if (inStr) {
                    if (esc) { esc = false; continue; }
                    if (ch == '\\') { esc = true; continue; }
                    if (ch == quote) inStr = false;
                    continue;
                }
                if (ch == '"' || ch == '\'') { inStr = true; quote = ch; continue; }
                if (ch == '[' || ch == '{' || ch == '(') ++depth;
                else if (ch == ']' || ch == '}' || ch == ')') --depth;
                else if (ch == ',' && depth == 0) commas.push_back(i);
            }
            if (commas.empty()) { out.push_back(raw); continue; }

            std::string lead;
            for (char ch : raw) { if (ch == ' ' || ch == '\t') lead += ch; else break; }
            std::string innerIndent = lead + "    ";
            out.push_back(raw.substr(0, open + 1));
            int start = open + 1;
            for (int c : commas) {
                std::string item = raw.substr(start, c - start);
                while (!item.empty() && (item.front() == ' ' || item.front() == '\t')) item.erase(item.begin());
                while (!item.empty() && (item.back() == ' ' || item.back() == '\t')) item.pop_back();
                if (!item.empty()) out.push_back(innerIndent + item + ",");
                start = c + 1;
            }
            std::string last = raw.substr(start, close - start);
            while (!last.empty() && (last.front() == ' ' || last.front() == '\t')) last.erase(last.begin());
            while (!last.empty() && (last.back() == ' ' || last.back() == '\t')) last.pop_back();
            if (!last.empty()) out.push_back(innerIndent + last);
            out.push_back(lead + raw.substr(close));
        }

        std::string r;
        for (std::size_t i = 0; i < out.size(); ++i) {
            if (i) r += "\n";
            r += out[i];
        }
        return r;
    }

    std::string run(){
        while (!atEnd()){
            const Token& c = tk();

            if (c.type == TokenType::Comment){ emitComment(); continue; }

            // 
            if (_lineStart && !_afterOpenBrace && _lastLine > 0 &&
                c.line - _lastLine >= 2 && !_out.empty()){
                _out += "\n";
            }

            // ref const  const ref
            if (c.type == TokenType::KwRef && tk(1).type == TokenType::KwConst){
                bool space = !_lineStart && spaceBetween(tk(-1), c);
                putIndent();
                if (space) put(" ");
                put("const");
                put(" ");
                put("ref");
                _lastLine = c.line;
                _i += 2;
                _prevUnary = false;
                continue;
            }

            if (c.type == TokenType::LBrace){ emitOpenBrace(); continue; }
            if (c.type == TokenType::RBrace){ emitCloseBrace(); continue; }
            if (c.type == TokenType::Semicolon){ emitSemicolon(); continue; }
            if (c.type == TokenType::LParen) _paren++;
            if (c.type == TokenType::RParen) _paren = std::max(0, _paren - 1);
            if (c.type == TokenType::LBracket) _bracket++;
            if (c.type == TokenType::RBracket) _bracket = std::max(0, _bracket - 1);

            emitToken();
        }

        // 
        if (!_out.empty() && _out.back() != '\n') _out += "\n";
        // 
        std::string cleaned;
        cleaned.reserve(_out.size());
        for (std::size_t k = 0; k < _out.size(); ++k){
            if (_out[k] == '\n'){
                while (!cleaned.empty() && (cleaned.back() == ' ' || cleaned.back() == '\t')) cleaned.pop_back();
            }
            cleaned += _out[k];
        }
        return wrapLongBlocks(wrapLongLiterals(cleaned));
    }

    void emitToken(){
        const Token& c = tk();
        bool space = !_lineStart && spaceBetween(tk(-1), c);
        putIndent();
        if (space) put(" ");
        bool unary = isUnaryCapable(c.type) && curIsUnary();
        put(textOf(c));
        _prevUnary = unary;
        _lastLine = c.line;
        _afterOpenBrace = false;
        _i++;
    }

    void emitOpenBrace(){
        const Token& c = tk();
        bool expr = isExprBrace();
        bool inlineBrace = expr && matchingBraceSameLine();

        if (inlineBrace){
            if (!_lineStart && spaceBetween(tk(-1), c)) put(" ");
            putIndent();
            put("{");
            _braceStack.push_back(true);
            _inlineBrace++;
            _lastLine = c.line;
            _i++;
            return;
        }

        if (!_lineStart){
            if (spaceBetween(tk(-1), c)) put(" ");
            else put(" ");
        } else {
            putIndent();
        }
        put("{");
        nl();
        _indent++;
        _lineStart = true;
        _afterOpenBrace = true;
        _braceStack.push_back(false);
        _lastLine = c.line;
        _i++;
    }

    void emitCloseBrace(){
        bool inlineBrace = !_braceStack.empty() && _braceStack.back();
        if (!_braceStack.empty()) _braceStack.pop_back();
        const Token& c = tk();

        if (inlineBrace){
            _inlineBrace = std::max(0, _inlineBrace - 1);
            put("}");
            _lastLine = c.line;
            _i++;
            return;
        }

        if (!_lineStart) nl();
        _indent = std::max(0, _indent - 1);
        putIndent();
        put("}");
        _lastLine = c.line;
        _i++;

        // } else / } catch / } finally / } while
        std::size_t n = _i;
        while (n < _t.size() && _t[n].type == TokenType::Comment) n++;
        bool sameLine = n < _t.size() && isWordAfterBrace(_t[n].type);
        if (!sameLine) nl();
    }

    void emitSemicolon(){
        const Token& c = tk();
        putIndent();
        put(";");
        _lastLine = c.line;
        _i++;

        // for(...) /  dict  lambda? 
        if (_paren > 0 || _inlineBrace > 0){
            if (!atEnd() && tk().type != TokenType::RParen){
                if (tk().type != TokenType::Comment) put(" ");
            }
            _prevUnary = false;
            return;
        }

        // 
        if (!atEnd() && tk().type == TokenType::Comment && tk().line == c.line){
            put(" ");
            put(normalizeLineComment(textOf(tk())));
            _lastLine = tk().line;
            _i++;
        }
        nl();
        _prevUnary = false;
    }
};

#endif // VOX_FORMATTER_H
