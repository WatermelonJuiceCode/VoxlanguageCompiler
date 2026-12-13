#ifndef LEXER_H
#define LEXER_H

#include <iostream>
#include <vector>
#include <string>
#include <cctype>
#include <unordered_map>
#include <utility>
#include <unordered_set>

#include "token.h"
#include "exception.h"
#include "variables.h"

class Lexer{
public:
    Lexer(std::string text, std::string fileName){
        _text = std::move(text);
        _fileName = std::move(fileName);
        _pos = 0;
        _line = 1;

        // 跳过 UTF-8 BOM（PowerShell Set-Content / 部分编辑器会写入）
        if (_text.size() >= 3 &&
            (unsigned char)_text[0] == 0xEF &&
            (unsigned char)_text[1] == 0xBB &&
            (unsigned char)_text[2] == 0xBF) {
            _text.erase(0, 3);
        }

        // ★ CRLF / CR → LF：源码统一按 Unix 换行处理
        //   1) 三引号、raw 字符串里不会混进 \r
        //   2) getLine() 取出的行尾没有 \r，诊断的 ^~~ 不会被回车顶掉
        if (_text.find('\r') != std::string::npos){
            std::string norm;
            norm.reserve(_text.size());
            for (std::size_t i = 0; i < _text.size(); ++i){
                if (_text[i] == '\r'){
                    if (i + 1 < _text.size() && _text[i + 1] == '\n') continue;  // CRLF → 留 LF
                    norm += '\n';                                                // 孤立 CR → LF
                } else {
                    norm += _text[i];
                }
            }
            _text.swap(norm);
        }
    }

    std::vector<Token> tokenize(){
        std::vector<Token> tokens;
        while (true){
            Token token = nextToken();
            tokens.push_back(token);
            if (token.type == TokenType::END) break;
        }
        return tokens;
    }

    // ★ fmt 专用：把注释也作为 Token 返回（默认跳过，Parser 不受影响）
    void emitComments(bool on){ _emitComments = on; }

    // ★ 返回【原始】行内容，不再把 \t 展开成 4 个空格。
    //
    //   原因：token 的 col 是按字符数算的（一个 \t 记 1 列），
    //   而这里把它展开成 4 列，于是只要这一行有 tab，
    //   后面所有的 ^~~~ 就整体右移 3 列/个 tab，箭头指向别的 token。
    //
    //   为什么原样返回反而能对齐：
    //   formatDiagnostic() 打印 caret 那一行时是
    //       src[i] == '\t' ? '\t' : ' '
    //   也就是说 caret 行和源码行在同一个位置都会输出 \t；
    //   两行前缀（4 个空格）相同、之前的字符也相同，光标 x 相同，
    //   所以 \t 会跳到同一个 tab stop —— 不管终端 tab 宽度是 4 还是 8。
    //
    //   顺带修好 inferCol()：它用 src.find(needle) 取列号，
    //   以前在有 tab 的行上返回的是"展开后"的下标（偏大），现在是真实字符下标。
    std::string getLine(int line) const {
        if (line <= 0) return "";
        std::size_t start = 0;
        int currentLine = 1;
        while (currentLine < line){
            std::size_t pos = _text.find('\n', start);
            if (pos == std::string::npos) return "";
            start = pos + 1;
            ++currentLine;
        }
        std::size_t end = _text.find('\n', start);
        if (end == std::string::npos) end = _text.size();
        return _text.substr(start, end - start);
    }

private:
    std::string _text, _fileName;
    int _pos;
    int _line = 1;
    int _lastNewlinePos = -1;

    std::vector<Token> _pendingTokens;
    std::size_t _pendingIdx = 0;
    bool _emitComments = false;
    int _tokStart = 0;

    static TokenType keywordType(const std::string& word){
        static const std::unordered_map<std::string, TokenType> keywords = {
            {"int",       TokenType::KwInt},
            {"string",    TokenType::KwString},
            {"bool",      TokenType::KwBool},
            {"char",      TokenType::KwChar},
            {"void",      TokenType::KwVoid},
            {"int8",      TokenType::KwInt8},
            {"int16",     TokenType::KwInt16},
            {"int32",     TokenType::KwInt32},
            {"int64",     TokenType::KwInt64},
            {"uint8",     TokenType::KwUInt8},
            {"uint16",    TokenType::KwUInt16},
            {"uint32",    TokenType::KwUInt32},
            {"uint64",    TokenType::KwUInt64},
            {"byte",      TokenType::KwByte},
            {"float",     TokenType::KwFloat}, 
            {"double",    TokenType::KwDouble}, 
            {"return",    TokenType::KwReturn},
            {"const",     TokenType::KwConst},
            {"ref",       TokenType::KwRef},
            {"any",       TokenType::KwAny},
            {"raise",     TokenType::KwRaise},
            {"modify",    TokenType::KwModify},
            {"true",      TokenType::True},
            {"false",     TokenType::False},
            {"null",      TokenType::Null},
            {"using",     TokenType::Using},
            {"from",      TokenType::KwFrom},
            {"class",     TokenType::KwClass},
            {"new",       TokenType::KwNew},
            {"self",      TokenType::KwSelf},
            {"super",     TokenType::KwSuper},
            {"static",    TokenType::KwStatic},
            {"override",  TokenType::KwOverride},
            {"interface", TokenType::KwInterface},
            {"abstract",  TokenType::KwAbstract},
            {"public",    TokenType::KwPublic},
            {"private",   TokenType::KwPrivate},
            {"protected", TokenType::KwProtected},
            {"for",       TokenType::KwFor},
            {"if",        TokenType::KwIf},
            {"else",      TokenType::KwElse},
            {"while",     TokenType::KwWhile},
            {"do",        TokenType::KwDo},
            {"foreach",   TokenType::KwForeach},
            {"in",        TokenType::KwIn},
            {"is",        TokenType::KwIs},
            {"enum",      TokenType::KwEnum},
            {"struct",    TokenType::KwStruct},
            {"template",  TokenType::KwTemplate},
            {"typename",  TokenType::KwTypename},
            {"typeof",    TokenType::KwTypeof},
            {"namespace", TokenType::KwNamespace},
            {"extern",    TokenType::KwExtern},
            {"List",      TokenType::KwList},
            {"Dict",      TokenType::KwDict},
            {"FinalList", TokenType::KwFinalList},
            {"FinalDict", TokenType::KwFinalDict},
            {"tuple",     TokenType::KwTuple},
            {"try",       TokenType::KwTry},
            {"catch",     TokenType::KwCatch},
            {"finally",   TokenType::KwFinally},
            {"break",     TokenType::KwBreak},
            {"continue",  TokenType::KwContinue},
            {"switch",    TokenType::KwSwitch},
            {"case",      TokenType::KwCase},
            {"default",   TokenType::KwDefault},
            {"with",      TokenType::KwWith},
            {"signal",    TokenType::KwSignal},
            {"weak",      TokenType::KwWeak},
            {"CanAppend", TokenType::KwCanAppend},
            {"Append",    TokenType::KwAppend},
            {"friend",    TokenType::KwFriend},
            {"async",     TokenType::KwAsync},
            {"await",     TokenType::KwAwait},
        };
        auto it = keywords.find(word);
        if (it == keywords.end()) return TokenType::Identifier;
        return it->second;
    }

    static bool isCxxReserved(const std::string& word){
        static const std::unordered_set<std::string> reserved = {
            "alignas", "alignof", "and", "and_eq", "asm",
            "auto", "bitand", "bitor", "compl",
            "concept", "consteval", "constexpr", "constinit", "const_cast",
            "co_await", "co_return", "co_yield",
            "decltype", "delete", "dynamic_cast",
            "explicit", "export", "friend", "goto",
            "inline", "long", "mutable", "noexcept",
            "not", "not_eq", "nullptr", "operator", "or", "or_eq",
            "register", "reinterpret_cast", "requires",
            "short", "signed", "sizeof",
            "static_assert", "static_cast", "thread_local", "throw",
            "typeid", "typedef", "union", "unsigned", "volatile",
            "wchar_t", "xor", "xor_eq",
            "char8_t", "char16_t", "char32_t",
            "NULL", "EOF"
        };
        return reserved.count(word) > 0;
    }

    static bool decodeEscape(const std::string& text, int& pos, char& out){
        char c = text[pos + 1];
        switch (c){
        case 'n':  out = '\n'; pos += 2; return true;
        case 't':  out = '\t'; pos += 2; return true;
        case 'r':  out = '\r'; pos += 2; return true;
        case 'a':  out = '\a'; pos += 2; return true;
        case 'b':  out = '\b'; pos += 2; return true;
        case 'f':  out = '\f'; pos += 2; return true;
        case 'v':  out = '\v'; pos += 2; return true;
        case '0':  out = '\0'; pos += 2; return true;
        case '\\': out = '\\'; pos += 2; return true;
        case '"':  out = '"';  pos += 2; return true;
        case '\'': out = '\''; pos += 2; return true;
        case 'x': {
            int p = pos + 2;
            unsigned int val = 0;
            int digits = 0;
            while (p < static_cast<int>(text.size()) &&
                std::isxdigit(static_cast<unsigned char>(text[p]))){
                char h = text[p];
                int d;
                if (h >= '0' && h <= '9')      d = h - '0';
                else if (h >= 'a' && h <= 'f') d = h - 'a' + 10;
                else                           d = h - 'A' + 10;
                val = val * 16u + static_cast<unsigned>(d);
                ++p; ++digits;
            }
            if (digits == 0){
                out = 'x';
                pos += 2;
                return true;
            }
            out = static_cast<char>(val & 0xFF);
            pos = p;
            return true;
        }
        default:
            out = c;
            pos += 2;
            return true;
        }
    }

    [[noreturn]] void raiseUnterminated(const std::string& kind,
                                        int line, int col,
                                        const std::string& delim = "\"") const {
        throw CompileError(EX_SYNTAX,
            "unterminated " + kind + " string (missing closing " + delim + ")",
            _fileName, getLine(line), line, col,
            1,
            "add closing " + delim + " here");
    }

    // ★ fmt 模式：插值字符串不展开，直接返回整段原文（保留 $/@/# 前缀）
    Token scanInterpAsRaw(int line, int col){
        int start = _pos;
        while (_pos < (int)_text.size() &&
               (_text[_pos] == '#' || _text[_pos] == '@' || _text[_pos] == '$')) _pos++;
        if (_pos + 2 < (int)_text.size() &&
            _text[_pos] == '"' && _text[_pos + 1] == '"' && _text[_pos + 2] == '"'){
            _pos += 3;
            while (_pos < (int)_text.size()){
                if (_text[_pos] == '"' && _pos + 2 < (int)_text.size() &&
                    _text[_pos + 1] == '"' && _text[_pos + 2] == '"'){
                    int run = 3;
                    while (_pos + run < (int)_text.size() && _text[_pos + run] == '"') run++;
                    _pos += run;
                    break;
                }
                if (_text[_pos] == '\n'){ _line++; _lastNewlinePos = _pos; }
                _pos++;
            }
        } else if (_pos < (int)_text.size() && _text[_pos] == '"'){
            _pos++;
            while (_pos < (int)_text.size()){
                char ch = _text[_pos];
                if (ch == '\\' && _pos + 1 < (int)_text.size()){ _pos += 2; continue; }
                if (ch == '"'){ _pos++; break; }
                if (ch == '\n'){ _line++; _lastNewlinePos = _pos; }
                _pos++;
            }
        }
        std::string rawText = _text.substr(start, (std::size_t)(_pos - start));
        Token t(TokenType::StringLiteral, rawText, line, col);
        t.raw = rawText;
        return t;
    }

    // ★ 尝试把 [@ $ # 的任意排列] + """ 认成三引号定界符
    //   要求：(1) 前缀里必须有 #   (2) 每个符号最多一次   (3) 紧跟三个 "
    //   outInterp : 前缀里出现过 $ → 需要插值
    //   outQuote  : 三个 " 中第一个的下标
    bool matchTriplePrefix(int pos, bool& outInterp, int& outQuote) const {
        bool usedAt = false, usedDollar = false, usedHash = false;
        int p = pos;
        while (p < (int)_text.size() && p - pos < 3){
            char c = _text[p];
            if      (c == '#' && !usedHash)   usedHash   = true;
            else if (c == '@' && !usedAt)     usedAt     = true;
            else if (c == '$' && !usedDollar) usedDollar = true;
            else break;
            ++p;
        }
        if (!usedHash) return false;                       // 没有 # → 不是三引号族
        if (p + 2 >= (int)_text.size()) return false;
        if (_text[p] != '"' || _text[p+1] != '"' || _text[p+2] != '"') return false;

        outInterp = usedDollar;
        outQuote  = p;
        return true;
    }

    void parseInterpolatedString(int strLine, int strCol, bool isRaw = false, bool triple = false){
        if (triple) {
            _pos += 3;   // ★ 调用方已把 _pos 停在第一个 "
        } else if (isRaw) {
            _pos += 3;
        } else {
            _pos += 2;
        }
        
        // ★ 每段都记住它在父文件里的起始位置
        struct Part {
            std::string text;
            bool isExpr;
            int  line;
            int  col;
        };
        std::vector<Part> parts;
        std::string litBuf;
        bool closed = false;

        while (_pos < _text.size()){
            char c = _text[_pos];

            if (c == '\\' && !isRaw && _pos + 1 < _text.size()){
                char out_c;
                decodeEscape(_text, _pos, out_c);
                litBuf += out_c;
            } else if (c == '"'){
                if (triple){
                    // ★ 三引号：连续 ≥3 个引号才闭合，多出的归内容
                    if (_pos + 2 < _text.size() &&
                        _text[_pos + 1] == '"' && _text[_pos + 2] == '"'){
                        int run = 3;
                        while (_pos + run < _text.size() &&
                               _text[_pos + run] == '"') run++;
                        litBuf.append(run - 3, '"');
                        _pos += run;
                        closed = true;
                        break;
                    }
                    litBuf += '"';      // 1~2 个引号都是内容
                    _pos++;
                    continue;
                }
                if (isRaw && _pos + 1 < _text.size() && _text[_pos + 1] == '"') {
                    litBuf += '"';
                    _pos += 2;
                    continue;
                }
                _pos++;
                closed = true;
                break;
            } else if (c == '{'){
                if (_pos + 1 < _text.size() && _text[_pos + 1] == '{'){
                    litBuf += '{';
                    _pos += 2;
                } else {
                    int braceLine = _line;
                    int braceCol  = _pos - _lastNewlinePos - 1;
                    if (braceCol < 0) braceCol = 0;

                    parts.push_back({litBuf, false, strLine, strCol});
                    litBuf.clear();

                    int depth = 1;
                    std::size_t start = _pos + 1;
                    _pos++;
                    while (_pos < _text.size() && depth > 0){
                        char ch = _text[_pos];
                        if (ch == '{') depth++;
                        else if (ch == '}') { depth--; if (depth == 0) break; }
                        else if (ch == '\n'){ _line++; _lastNewlinePos = _pos; }
                        _pos++;
                    }
                    if (depth != 0){
                        throw CompileError(EX_SYNTAX,
                            "unterminated '{' in interpolated string",
                            _fileName, getLine(braceLine), braceLine, braceCol,
                            1,
                            "add closing '}' here");
                    }
                    std::string exprSrc = _text.substr(start, _pos - start);

                    // ★ 空 {} 不是"空表达式"，是写错了 → 在 '{' 处精确报错
                    if (exprSrc.find_first_not_of(" \t\r\n") == std::string::npos){
                        throw CompileError(EX_SYNTAX,
                            "empty '{}' in interpolated string — an expression is required\n"
                            "  (hint: for a literal brace write '{{' or '}}')",
                            _fileName, getLine(braceLine), braceLine, braceCol,
                            1, "empty interpolation");
                    }

                    parts.push_back({exprSrc, true, braceLine, braceCol + 1});
                    if (_pos < _text.size()) _pos++;
                }
            } else if (c == '}'){
                if (_pos + 1 < _text.size() && _text[_pos + 1] == '}'){
                    litBuf += '}';
                    _pos += 2;
                } else {
                    litBuf += '}';
                    _pos++;
                }
            } else {
                if (c == '\n'){ _line++; _lastNewlinePos = _pos; }
                litBuf += c;
                _pos++;
            }
        }

        if (!closed){
            // ★ 三引号要提示 """，单引号族提示 "
            raiseUnterminated("interpolated", strLine, strCol,
                              triple ? "\"\"\"" : "\"");
        }

        // ★ 只有当末尾有实际文本时，才加入 parts，避免生成多余的空字符串拼接
        if (!litBuf.empty()) parts.push_back({litBuf, false, strLine, strCol});

        _pendingTokens.clear();
        _pendingIdx = 0;

        bool first = true;
        for (const auto& p : parts){
            if (!first){
                _pendingTokens.push_back(Token(TokenType::Plus, "+", p.line, p.col));
            }
            first = false;

            if (p.isExpr){
                // ★ 根因消除：不要再"先让子词法器从 1:0 算、再事后平移 token"。
                //   改成在片段前面补上 (p.line-1) 个换行 + p.col 个空格：
                //
                //     padded = "\n" × (p.line-1)  +  " " × p.col  +  p.text
                //
                //   这样子词法器算出来的 line/col 天生就等于父文件里的 line/col。
                //   收益两个：
                //     1) token 位置直接正确 —— 不需要 mapTok
                //     2) ★ 子词法器自己抛的诊断（未闭合字符串 / 非法字符 / 孤立 '#'
                //        …）也直接指向真实行。这些异常在 tokenize() 里就抛了，
                //        mapTok 永远执行不到，所以它们以前永远报 1:0。
                std::string padded;
                padded.reserve((std::size_t)(p.line > 0 ? p.line - 1 : 0)
                             + (std::size_t)(p.col  > 0 ? p.col      : 0)
                             + p.text.size());
                padded.append((std::size_t)(p.line > 0 ? p.line - 1 : 0), '\n');
                padded.append((std::size_t)(p.col  > 0 ? p.col      : 0), ' ');
                padded += p.text;

                Lexer subLex(padded, _fileName);
                auto subToks = subLex.tokenize();

                // 外层 (string)( … ) 也用表达式的真实位置
                _pendingTokens.push_back(Token(TokenType::LParen, "(", p.line, p.col));
                _pendingTokens.push_back(Token(TokenType::KwString, "string", p.line, p.col));
                _pendingTokens.push_back(Token(TokenType::RParen, ")", p.line, p.col));
                _pendingTokens.push_back(Token(TokenType::LParen, "(", p.line, p.col));

                for (auto& t : subToks){
                    if (t.type == TokenType::END) continue;
                    _pendingTokens.push_back(t);         // ★ 已经是绝对坐标，不用再映射
                }

                _pendingTokens.push_back(Token(TokenType::RParen, ")", p.line, p.col));
            } else {
                _pendingTokens.push_back(
                    Token(TokenType::StringLiteral, p.text, p.line, p.col));
            }
        }

        if (_pendingTokens.empty()){
            _pendingTokens.push_back(Token(TokenType::StringLiteral, "", strLine, strCol));
        }

        // ★ 只有多段（真的拼接过）才包括号：
        //   不然 `$"a" "b"` 这种相邻字面量自动拼接会被括号截断
        if (parts.size() > 1){
            _pendingTokens.insert(_pendingTokens.begin(),
                Token(TokenType::LParen, "(", strLine, strCol));
            _pendingTokens.push_back(
                Token(TokenType::RParen, ")", strLine, strCol));
        }
    }

    Token nextToken(){
        Token _tok = nextTokenRaw();
        std::size_t _rawStart = (std::size_t)_tokStart;
        if (_emitComments && _tok.type != TokenType::END &&
            _rawStart <= _text.size() && (std::size_t)_pos >= _rawStart){
            _tok.raw = _text.substr(_rawStart, (std::size_t)_pos - _rawStart);
        }
        return _tok;
    }

    Token nextTokenRaw(){
        if (_pendingIdx < _pendingTokens.size()){
            _tokStart = _pos;
            return _pendingTokens[_pendingIdx++];
        }
        _pendingTokens.clear();
        _pendingIdx = 0;
        skipSpace();
        _tokStart = _pos;
        int tokCol = _pos - _lastNewlinePos - 1;
        if (tokCol < 0) tokCol = 0;
        if (_pos >= _text.size())
            return Token(TokenType::END, "", _line, tokCol);

        char current = _text.at(_pos);

        // ★ fmt 模式：把注释作为 Token 返回（Parser 默认不会到这里）
        if (_emitComments && current == '/' && _pos + 1 < (int)_text.size() &&
            (_text.at(_pos + 1) == '/' || _text.at(_pos + 1) == '*' || _text.at(_pos + 1) == '-')){
            int startLine = _line;
            std::string text;
            if (_text.at(_pos + 1) == '/'){
                while (_pos < (int)_text.size() && _text.at(_pos) != '\n'){
                    text += _text.at(_pos++);
                }
            } else if (_text.at(_pos + 1) == '*'){
                text += _text.at(_pos++);
                text += _text.at(_pos++);
                while (_pos + 1 < (int)_text.size() &&
                       !(_text.at(_pos) == '*' && _text.at(_pos + 1) == '/')){
                    if (_text.at(_pos) == '\n'){ _line++; _lastNewlinePos = _pos; }
                    text += _text.at(_pos++);
                }
                if (_pos + 1 < (int)_text.size()){
                    text += _text.at(_pos++);
                    text += _text.at(_pos++);
                }
            } else {
                text += _text.at(_pos++);
                text += _text.at(_pos++);
                while (_pos + 1 < (int)_text.size() &&
                       !(_text.at(_pos) == '-' && _text.at(_pos + 1) == '/')){
                    if (_text.at(_pos) == '\n'){ _line++; _lastNewlinePos = _pos; }
                    text += _text.at(_pos++);
                }
                if (_pos + 1 < (int)_text.size()){
                    text += _text.at(_pos++);
                    text += _text.at(_pos++);
                }
            }
            return Token(TokenType::Comment, text, startLine, tokCol);
        }

        if (isdigit(static_cast<unsigned char>(current))){
            std::string number;
            bool isFloat = false;

            if (current == '0' &&
                _pos + 1 < (int)_text.size() &&
                (_text.at(_pos + 1) == 'x' || _text.at(_pos + 1) == 'X')){
                number += _text.at(_pos); _pos++;
                number += _text.at(_pos); _pos++;
                while (_pos < (int)_text.size() &&
                    std::isxdigit(static_cast<unsigned char>(_text.at(_pos)))){
                    number += _text.at(_pos); _pos++;
                }
                return Token(TokenType::Number, number, _line, tokCol);
            }

            if (current == '0' &&
                _pos + 1 < (int)_text.size() &&
                (_text.at(_pos + 1) == 'b' || _text.at(_pos + 1) == 'B')){
                number += _text.at(_pos); _pos++;
                number += _text.at(_pos); _pos++;
                while (_pos < (int)_text.size() &&
                    (_text.at(_pos) == '0' || _text.at(_pos) == '1')){
                    number += _text.at(_pos); _pos++;
                }
                return Token(TokenType::Number, number, _line, tokCol);
            }

            if (current == '0' &&
                _pos + 1 < (int)_text.size() &&
                (_text.at(_pos + 1) == 'o' || _text.at(_pos + 1) == 'O')){
                number += _text.at(_pos); _pos++;
                number += _text.at(_pos); _pos++;
                while (_pos < (int)_text.size() &&
                    _text.at(_pos) >= '0' && _text.at(_pos) <= '7'){
                    number += _text.at(_pos); _pos++;
                }
                return Token(TokenType::Number, number, _line, tokCol);
            }

            while (_pos < _text.size() && isdigit(static_cast<unsigned char>(_text.at(_pos)))){
                number += _text.at(_pos); _pos++;
            }

            if (_pos + 1 < _text.size() &&
                _text.at(_pos) == '.' &&
                isdigit(static_cast<unsigned char>(_text.at(_pos + 1)))){
                isFloat = true;
                number += _text.at(_pos); _pos++;
                while (_pos < _text.size() && isdigit(static_cast<unsigned char>(_text.at(_pos)))){
                    number += _text.at(_pos); _pos++;
                }
            }

            if (_pos < _text.size() &&
                (_text.at(_pos) == 'e' || _text.at(_pos) == 'E')){
                std::size_t save = _pos;
                std::string exp;
                exp += _text.at(_pos); _pos++;
                if (_pos < _text.size() &&
                    (_text.at(_pos) == '+' || _text.at(_pos) == '-')){
                    exp += _text.at(_pos); _pos++;
                }
                if (_pos < _text.size() && isdigit(static_cast<unsigned char>(_text.at(_pos)))){
                    while (_pos < _text.size() &&
                        isdigit(static_cast<unsigned char>(_text.at(_pos)))){
                        exp += _text.at(_pos); _pos++;
                    }
                    isFloat = true;
                    number += exp;
                } else {
                    _pos = save;
                }
            }

            char suffix = 0;
            if (_pos < _text.size() &&
                (_text.at(_pos) == 'f' || _text.at(_pos) == 'F')){
                suffix = _text.at(_pos);
                _pos++;
            }

            if (isFloat || suffix){
                if (suffix) number += "f";
                return Token(TokenType::FloatLiteral, number, _line, tokCol);
            }
            return Token(TokenType::Number, number, _line, tokCol);
        }
        if (isalpha(static_cast<unsigned char>(current)) || current == '_'){
            std::string identifier;
            while (_pos < _text.size() &&
                (isalnum(static_cast<unsigned char>(_text.at(_pos))) || _text.at(_pos) == '_')){
                identifier += _text.at(_pos); _pos++;
            }
            TokenType type = keywordType(identifier);

            if (type == TokenType::Identifier && isCxxReserved(identifier)){
                return Token(TokenType::Identifier, identifier + "_vox", _line, tokCol);
            }
            return Token(type, identifier, _line, tokCol);
        }

        // ★★★ 三引号族：#"""…"""  #$"""…"""  @#$"""…"""  $#@"""…""" …
        //      # @ $ 三符号位置随意（各最多一次），# 必须在，紧跟 """
        if (current == '#' || current == '@' || current == '$'){
            bool interp = false;
            int  qpos   = -1;

            if (matchTriplePrefix(_pos, interp, qpos)){
                int tLine = _line;
                int tCol  = tokCol;

                // ---- 插值版 ----
                if (interp){
                    if (_emitComments) return scanInterpAsRaw(tLine, tCol);
                    _pos = qpos;                    // 停在第一个 "
                    parseInterpolatedString(tLine, tCol, /*isRaw=*/true, /*triple=*/true);
                    if (_pendingIdx < _pendingTokens.size()){
                        return _pendingTokens[_pendingIdx++];
                    }
                    return Token(TokenType::StringLiteral, "", tLine, tCol);
                }

                // ---- 纯 raw 三引号 ----
                _pos = qpos + 3;
                std::string value;
                bool closed = false;
                while (_pos < _text.size()){
                    if (_text[_pos] == '"' &&
                        _pos + 2 < (int)_text.size() &&
                        _text[_pos + 1] == '"' && _text[_pos + 2] == '"'){
                        int run = 3;
                        while (_pos + run < (int)_text.size() &&
                               _text[_pos + run] == '"') run++;
                        value.append(run - 3, '"');
                        _pos += run;
                        closed = true;
                        break;
                    }
                    char ch = _text[_pos];
                    if (ch == '\n'){ _line++; _lastNewlinePos = _pos; }
                    value += ch;
                    _pos++;
                }
                if (!closed){
                    throw CompileError(EX_SYNTAX,
                        "unterminated triple-quoted string (missing closing \"\"\")",
                        _fileName, getLine(tLine), tLine, tCol, 1,
                        "add closing \"\"\" here");
                }
                return Token(TokenType::StringLiteral, value, tLine, tCol);
            }

            // 不是三引号族：
            //   '#' 没有第二个含义 → 直接报错（带全部合法写法）
            //   '@' / '$' 交给下面的老逻辑（@"…" / $"…" / @$"…" / $@"…"）
            if (current == '#'){
                throw CompileError(EX_SYNTAX,
                    "'#' starts a triple-quoted string and must be followed by \"\"\"\n"
                    "  order of # @ $ is free, but '#' is required:\n"
                    "    #\"\"\"…\"\"\"     #$\"\"\"…\"\"\"     @#$\"\"\"…\"\"\"     $#@\"\"\"…\"\"\"\n"
                    "  note: '@' does nothing here — '#$' is enough for interpolation",
                    _fileName, getLine(_line), _line, tokCol, 1,
                    "expected \"\"\"");
            }
        }

        if ((current == '$' || current == '@') && _pos + 1 < (int)_text.size()){
            char nextChar = _text.at(_pos + 1);
            
            if ((current == '$' && nextChar == '@') || (current == '@' && nextChar == '$')) {
                if (_pos + 2 < (int)_text.size() && _text.at(_pos + 2) == '"') {
                    int strLine = _line;
                    if (_emitComments) return scanInterpAsRaw(strLine, tokCol);
                    parseInterpolatedString(strLine, tokCol, true);
                    if (_pendingIdx < _pendingTokens.size()){
                        return _pendingTokens[_pendingIdx++];
                    }
                    return Token(TokenType::StringLiteral, "", strLine, tokCol);
                }
            }
            
            if (current == '@' && nextChar == '"') {
                int strLine = _line;                 // ★ 起始行
                _pos += 2;
                std::string value;
                bool closed = false;
                while (_pos < _text.size()){
                    char ch = _text[_pos];
                    if (ch == '"'){
                        if (_pos + 1 < _text.size() && _text[_pos + 1] == '"'){
                            value += '"';
                            _pos += 2;
                        } else {
                            _pos++;
                            closed = true;
                            break;
                        }
                    } else {
                        if (ch == '\n'){ _line++; _lastNewlinePos = _pos; }
                        value += ch;
                        _pos++;
                    }
                }
                if (!closed){
                    raiseUnterminated("raw", strLine, tokCol);
                }
                return Token(TokenType::StringLiteral, value, strLine, tokCol);
            }

            if (current == '$' && nextChar == '"') {
                int strLine = _line;
                if (_emitComments) return scanInterpAsRaw(strLine, tokCol);
                parseInterpolatedString(strLine, tokCol, false);
                if (_pendingIdx < _pendingTokens.size()){
                    return _pendingTokens[_pendingIdx++];
                }
                return Token(TokenType::StringLiteral, "", strLine, tokCol);
            }
        }

        if (current == '"'){
            int strLine = _line;
            int strCol = tokCol;
            _pos++;
            std::string value;
            while (_pos < _text.size() && _text.at(_pos) != '"'){
                char c = _text.at(_pos);
                if (c == '\\' && _pos + 1 < static_cast<int>(_text.size())){
                    char out;
                    decodeEscape(_text, _pos, out);
                    value += out;
                    continue;
                }
                if (c == '\n'){ _line++; _lastNewlinePos = _pos; }
                value += c;
                _pos++;
            }
            if (_pos >= _text.size()){
                raiseUnterminated("string", strLine, strCol);
            }
            _pos++;
            return Token(TokenType::StringLiteral, value, strLine, tokCol);
        }

        if (current == '\''){
            int chrLine = _line;
            _pos++;
            std::string value;
            bool closed = false;

            while (_pos < _text.size()){
                char c = _text.at(_pos);

                if (c == '\''){
                    _pos++;
                    closed = true;
                    break;
                }
                if (c == '\\' && _pos + 1 < static_cast<int>(_text.size())){
                    char out;
                    decodeEscape(_text, _pos, out);
                    value += out;
                    continue;
                }
                if (c == '\n'){
                    // ★ 字符字面量里出现裸换行 = 几乎一定是漏了收尾的 '
                    //   立刻停下，交给下面的 closed 检查，别吞到文件尾
                    break;
                }

                value += c;
                _pos++;
            }

            if (!closed){
                throw CompileError(EX_SYNTAX,
                    "unterminated char literal (missing closing quote)",
                    _fileName, getLine(chrLine), chrLine, tokCol, 1,
                    "add a closing ' here");
            }

            return Token(TokenType::CharLiteral, value, chrLine, tokCol);
        }

        if (_pos + 1 < _text.size()){
            char nxt = _text.at(_pos + 1);
            if (current == '+' && nxt == '+'){ _pos += 2; return Token(TokenType::PlusPlus, "++", _line, tokCol); }
            if (current == '+' && nxt == '='){ _pos += 2; return Token(TokenType::PlusEqual, "+=", _line, tokCol); }
            if (current == '-' && nxt == '-'){ _pos += 2; return Token(TokenType::SubSub, "--", _line, tokCol); }
            if (current == '-' && nxt == '='){ _pos += 2; return Token(TokenType::SubEqual, "-=", _line, tokCol); }
            if (current == '*' && nxt == '='){ _pos += 2; return Token(TokenType::MulEqual, "*=", _line, tokCol); }
            if (current == '/' && nxt == '='){ _pos += 2; return Token(TokenType::DivEqual, "/=", _line, tokCol); }
            if (current == '%' && nxt == '='){ _pos += 2; return Token(TokenType::ModEqual, "%=", _line, tokCol); }
            if (current == '<' && nxt == '='){ _pos += 2; return Token(TokenType::LessEqual, "<=", _line, tokCol); }
            if (current == '>' && nxt == '='){ _pos += 2; return Token(TokenType::GreaterEqual, ">=", _line, tokCol); }
            if (current == '=' && nxt == '='){ _pos += 2; return Token(TokenType::EqualEqual, "==", _line, tokCol); }
            if (current == '=' && nxt == '>'){ _pos += 2; return Token(TokenType::Arrow, "=>", _line, tokCol); }
            if (current == '-' && nxt == '>'){ _pos += 2; return Token(TokenType::ArrowRight, "->", _line, tokCol); }
            if (current == '!' && nxt == '='){ _pos += 2; return Token(TokenType::NotEqual, "!=", _line, tokCol); }
            if (current == '<' && nxt == '<'){ _pos += 2; return Token(TokenType::Shl, "<<", _line, tokCol); }
            if (current == '>' && nxt == '>'){ _pos += 2; return Token(TokenType::Shr, ">>", _line, tokCol); }
            if (current == '?' && nxt == '?'){ _pos += 2; return Token(TokenType::NullCoalescing, "??", _line, tokCol); }
            if (current == '&' && nxt == '&'){ _pos += 2; return Token(TokenType::AmpAmp, "&&", _line, tokCol); }
            if (current == '|' && nxt == '|'){ _pos += 2; return Token(TokenType::PipePipe, "||", _line, tokCol); }
        }

        _pos++;
        switch (current){
        case '+': return Token(TokenType::Plus, "+", _line, tokCol);
        case '-': return Token(TokenType::Sub, "-", _line, tokCol);
        case '*': return Token(TokenType::Mul, "*", _line, tokCol);
        case '/': return Token(TokenType::Div, "/", _line, tokCol);
        case '%': return Token(TokenType::Mod, "%", _line, tokCol);
        case '<': return Token(TokenType::Less, "<", _line, tokCol);
        case '>': return Token(TokenType::Greater, ">", _line, tokCol);
        case '&': return Token(TokenType::Amp, "&", _line, tokCol);
        case '!': return Token(TokenType::Bang, "!", _line, tokCol);
        case '|': return Token(TokenType::Pipe, "|", _line, tokCol);
        case '^': return Token(TokenType::Caret, "^", _line, tokCol);
        case '~': return Token(TokenType::Tilde, "~", _line, tokCol);
        case '?': return Token(TokenType::Question, "?", _line, tokCol);
        case '@': return Token(TokenType::At, "@", _line, tokCol);
        case '(': return Token(TokenType::LParen, "(", _line, tokCol);
        case ')': return Token(TokenType::RParen, ")", _line, tokCol);
        case '{': return Token(TokenType::LBrace, "{", _line, tokCol);
        case '}': return Token(TokenType::RBrace, "}", _line, tokCol);
        case '[': return Token(TokenType::LBracket, "[", _line, tokCol);
        case ']': return Token(TokenType::RBracket, "]", _line, tokCol);
        case '=': return Token(TokenType::Equal, "=", _line, tokCol);
        case ';': return Token(TokenType::Semicolon, ";", _line, tokCol);
        case ',': return Token(TokenType::Comma, ",", _line, tokCol);
        case '.': return Token(TokenType::Dot, ".", _line, tokCol);
        case ':': return Token(TokenType::Colon, ":", _line, tokCol);

        default:
            throw CompileError(EX_NAME, 
                "name '" + std::string(1, current) + "' is not defined",
                _fileName, getLine(_line), _line, tokCol, 1);
        }
    }

    void skipSpace(){
        while (_pos < _text.size()){
            char c = _text.at(_pos);

            if (c == '\n'){ _line++; _lastNewlinePos = _pos; _pos++; }

            else if (c == ' ' || c == '\t' || c == '\r'){ _pos++; }

            else if (c == '/' && _pos + 1 < _text.size() && _text.at(_pos + 1) == '/'){
                if (_emitComments) break;
                while (_pos < _text.size() && _text.at(_pos) != '\n') _pos++;
            }

            else if (c == '/' && _pos + 1 < _text.size() && _text.at(_pos + 1) == '*'){
                if (_emitComments) break;
                _pos += 2;
                while (_pos + 1 < _text.size() &&
                       !(_text.at(_pos) == '*' && _text.at(_pos + 1) == '/')){
                    if (_text.at(_pos) == '\n'){ _line++; _lastNewlinePos = _pos; }
                    _pos++;
                }
                if (_pos + 1 < _text.size()) _pos += 2;
                else _pos = _text.size();
            }

            else if (c == '/' && _pos + 1 < _text.size() && _text.at(_pos + 1) == '-'){
                if (_emitComments) break;
                _pos += 2;
                while (_pos + 1 < _text.size() &&
                       !(_text.at(_pos) == '-' && _text.at(_pos + 1) == '/')){
                    if (_text.at(_pos) == '\n'){ _line++; _lastNewlinePos = _pos; }
                    _pos++;
                }
                if (_pos + 1 < _text.size()) _pos += 2;
                else _pos = _text.size();
            }

            else break;
        }
    }
};

#endif