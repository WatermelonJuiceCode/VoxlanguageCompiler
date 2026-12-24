#ifndef EXCEPTION_H
#define EXCEPTION_H

#include <iostream>
#include <string>
#include <utility>
#include <cctype>

// 异常类型编号（与 variables.cpp 中 exceptions 的顺序对应）
enum ExceptionKind {
    EX_NAME          = 0,
    EX_INDEX         = 1,
    EX_INDEX_OUT     = 2,
    EX_TYPE          = 3,
    EX_SYNTAX        = 4,
    EX_ZERO_DIVISION = 5,
    EX_VALUE         = 6,
    EX_ARGUMENT      = 7,
    EX_FILE_NOT_FOUND= 8,
    EX_PERMISSION    = 9,
    EX_IO            = 10,
    EX_MEMORY        = 11
};

class Exception {
public:
    Exception(std::string exceptionType, std::string argText,
              std::string argPath, std::string argExceptionCode, int argLine)
        : _type(std::move(exceptionType)), _text(std::move(argText)),
          _path(std::move(argPath)), _exceptionCode(std::move(argExceptionCode)),
          _line(argLine) {}

    // 给运行时 raise 生成代码用
    Exception(std::string exceptionType, std::string argText)
        : _type(std::move(exceptionType)), _text(std::move(argText)),
          _path(""), _exceptionCode(""), _line(0) {}

    std::string exception() const {
        // 两参构造时 _path/_code/_line 为空，退化为 type: text
        if (_line == 0 && _path.empty() && _exceptionCode.empty()){
            return _type + ": " + _text;
        }
        return "Traceback: \n  File <" + _path + "> line "
               + std::to_string(_line) + "\n    " + _exceptionCode
               + "\n" + _type + ": " + _text;
    }

private:
    std::string _type, _text, _path, _exceptionCode;
    int _line;
};

// Compile diagnostics should name Vox entities the same way users write them.
// Internal lowering prefixes (vox_mod_, vox_g_) must never leak into an error.
inline std::string vox_clean_diagnostic_names(std::string s) {
    auto isIdent = [](char c) {
        unsigned char u = static_cast<unsigned char>(c);
        return std::isalnum(u) != 0 || c == '_';
    };
    for (std::size_t i = 0; i < s.size();) {
        bool boundary = (i == 0) || !isIdent(s[i - 1]);
        if (boundary && s.compare(i, 8, "vox_mod_") == 0) {
            std::size_t j = i + 8;
            while (j < s.size() && isIdent(s[j])) ++j;
            std::string ns = s.substr(i + 8, j - (i + 8));
            if (ns.compare(0, 5, "Code_") == 0) ns = ns.substr(5);
            for (char& c : ns) if (c == '_') c = '.';
            if (ns == "Code") ns.clear();
            // Keep nested qualified components (vox_mod_Code_window::Window)
            // in Vox's dot form as well.
            std::size_t k = j;
            while (k + 2 < s.size() && s[k] == ':' && s[k + 1] == ':') {
                std::size_t m = k + 2;
                while (m < s.size() && isIdent(s[m])) ++m;
                if (m == k + 2) break;
                std::string part = s.substr(k + 2, m - (k + 2));
                if (!ns.empty()) ns += '.';
                ns += part;
                k = m;
            }
            if (ns.empty()) {
                // `vox_mod_Code` itself: drop only the prefix separator if it
                // is followed by member punctuation; otherwise keep "Code".
                ns = "Code";
            }
            s.replace(i, k - i, ns);
            i += ns.size();
        } else if (boundary && s.compare(i, 6, "vox_g_") == 0) {
            std::size_t j = i + 6;
            while (j < s.size() && isIdent(s[j])) ++j;
            std::string plain = s.substr(i + 6, j - (i + 6));
            s.replace(i, j - i, plain);
            i += plain.size();
        } else {
            ++i;
        }
    }
    return s;
}

// 编译期异常：Parser 抛这个，main 负责打印并退出
class CompileError : public std::exception {
public:
    CompileError(int kind, std::string message, std::string path,
                 std::string code, int line,
                 int caretCol = -1, int caretLen = 1, std::string caretHint = "")
        : _kind(kind), _message(vox_clean_diagnostic_names(std::move(message))), _path(std::move(path)),
          _code(std::move(code)), _line(line), _caretCol(caretCol), 
          _caretLen(caretLen), _caretHint(std::move(caretHint)) {}

    int kind() const { return _kind; }
    const std::string& message() const { return _message; }
    const std::string& path()    const { return _path; }
    const std::string& code()    const { return _code; }
    int line() const { return _line; }
    int caretCol() const { return _caretCol; }
    int caretLen() const { return _caretLen; }
    const std::string& caretHint() const { return _caretHint; }

    const char* what() const noexcept override { return _message.c_str(); }

private:
    int _kind;
    std::string _message, _path, _code;
    int _line;
    int _caretCol;
    int _caretLen;
    std::string _caretHint;
};

#endif