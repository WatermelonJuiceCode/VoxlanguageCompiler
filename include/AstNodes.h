#ifndef AST_NODES_H
#define AST_NODES_H

#include <cctype>
#include <iostream>
#include <memory>
#include <string>
#include <utility>
#include <vector>
#include <set>
#include <optional>

#include "token.h"
#include "variables.h"

using AstNodePtr = std::shared_ptr<class AstNode>;

// Variable read/write accessor metadata.
// Specs are attached to variable declarations, class fields and access sites.
struct VarAccessSpec {
    bool read = true;
    bool write = true;
    AstNodePtr readBody;
    AstNodePtr writeBody;
    int readLine = 0, readCol = 0;
    int writeLine = 0, writeCol = 0;
};

class AstNode {
public:
    virtual ~AstNode() = default;

    //   `line` 
    //    srcLine/srcCol nodeLine() 
    int srcLine = -1;
    int srcCol  = -1;
    int srcLen = -1;

    virtual std::string toString() const = 0;
    virtual std::string toC() const = 0;
    virtual std::string toC(bool /*skipIncludes*/) const { return toC(); }
    virtual std::string toCDecl() const { return toC(); }
    virtual std::string toCExtern() const { return toC(); }
    virtual std::string toCImpl() const { return toC(); }
    virtual bool needsStringInclude() const { return false; }
    virtual bool isHeaderInclude() const { return false; }
    virtual std::string headerIncludeLine() const { return ""; }
    virtual bool isTopLevelDefinition() const { return false; }

    //   class NamespaceNode 
    virtual bool isClassLike(std::string& outName) const { return false; }

    //   template 
    virtual std::string forwardDecl() const { return ""; }

    //   public  wildcard import  using 
    virtual std::vector<std::string> publicExportedNames() const { return {}; }

    //   privatenamespace codegen  C++ 
    virtual bool isPrivateTopLevel() const { return false; }
};

inline std::string escapeCString(const std::string& s){
    std::string r;
    for (unsigned char c : s){
        switch (c){
        case '"':  r += "\\\""; break;
        case '\\': r += "\\\\"; break;
        case '\n': r += "\\n";  break;
        case '\r': r += "\\r";  break;
        case '\t': r += "\\t";  break;
        case '\a': r += "\\a";  break;
        case '\b': r += "\\b";  break;
        case '\f': r += "\\f";  break;
        case '\v': r += "\\v";  break;
        case '\0': r += "\\0";  break;
        default:
            r += static_cast<char>(c);
            break;
        }
    }
    return r;
}

inline std::string& vox_codegen_current_function() {
    static thread_local std::string name = "<top-level>";
    return name;
}

inline std::vector<std::string>& vox_codegen_current_template_params() {
    static thread_local std::vector<std::string> params;
    return params;
}

//   /  / lambda  namespace 
//    `[&](){...}()` lambda  capture-default
inline bool& vox_codegen_external_methods() {
    static thread_local bool v = false;
    return v;
}

struct VoxExternalMethodsScope {
    bool prev;
    explicit VoxExternalMethodsScope(bool v) : prev(vox_codegen_external_methods()) {
        vox_codegen_external_methods() = v;
    }
    ~VoxExternalMethodsScope() { vox_codegen_external_methods() = prev; }
};

inline bool& vox_codegen_in_function_body() {
    static thread_local bool v = false;
    return v;
}

struct VoxCodegenTemplateScope {
    std::vector<std::string> previous;

    explicit VoxCodegenTemplateScope(const std::vector<std::string>& params)
        : previous(vox_codegen_current_template_params()) {
        vox_codegen_current_template_params() = params;
    }

    ~VoxCodegenTemplateScope() {
        vox_codegen_current_template_params() = previous;
    }
};

struct VoxCodegenFunctionScope {
    std::string previous;
    bool previousInBody;

    explicit VoxCodegenFunctionScope(const std::string& name)
        : previous(vox_codegen_current_function()),
          previousInBody(vox_codegen_in_function_body()) {
        vox_codegen_current_function() = name.empty() ? "<top-level>" : name;
        vox_codegen_in_function_body() = true;
    }

    ~VoxCodegenFunctionScope() {
        vox_codegen_current_function() = previous;
        vox_codegen_in_function_body() = previousInBody;
    }
};

inline std::string& vox_codegen_source_file() {
    static thread_local std::string file;
    return file;
}

inline std::string& vox_codegen_source_text() {
    static thread_local std::string text;
    return text;
}

//  ProgramNode::toC()  / 
//    namespace  PCH 
//   ///main
inline std::size_t& vox_codegen_program_split() {
    static thread_local std::size_t split = 0;
    return split;
}

// ------------------------------------------------------------------
// Hot-reload statement units (vox run --hot)
//
// Each generated Vox statement can be emitted as a small, separately
// compiled helper function. Unchanged helpers keep their cached object
// files; a source edit only recompiles the changed statement (and the
// enclosing control-flow skeleton when its call list changes).
// ------------------------------------------------------------------
struct VoxHotStmtUnit {
    std::string name;
    std::string code;
};
struct VoxHotStmtMetaEntry {
    std::string unit;
    int index = 0;
    std::string file;
    std::string line;
    std::string source;
    std::string c1, l1, c2, l2;
    std::string func;
};
inline std::vector<VoxHotStmtUnit>& vox_codegen_hot_stmt_units() {
    static thread_local std::vector<VoxHotStmtUnit> v;
    return v;
}
inline std::vector<VoxHotStmtMetaEntry>& vox_codegen_hot_stmt_meta_entries() {
    static thread_local std::vector<VoxHotStmtMetaEntry> v;
    return v;
}
inline bool& vox_codegen_hot_stmt_wanted() { static thread_local bool v = false; return v; }
inline bool& vox_codegen_hot_stmt_active() { static thread_local bool v = false; return v; }
inline int& vox_codegen_hot_stmt_disable_depth() { static thread_local int v = 0; return v; }
inline std::string& vox_codegen_hot_stmt_scope() { static thread_local std::string v; return v; }
inline std::string& vox_codegen_hot_stmt_block_path() { static thread_local std::string v; return v; }
inline int& vox_codegen_hot_stmt_block_seq() { static thread_local int v = 0; return v; }

inline unsigned long long vox_hot_stmt_fnv1a(const std::string& text) {
    unsigned long long h = 1469598103934665603ull;
    for (unsigned char c : text) { h ^= (unsigned long long)c; h *= 1099511628211ull; }
    return h;
}
inline std::string vox_hot_stmt_hex(unsigned long long h) {
    static const char* digits = "0123456789abcdef";
    std::string out;
    for (int i = 15; i >= 0; --i) out.push_back(digits[(h >> (i * 4)) & 15]);
    return out;
}

struct VoxHotStmtDisableScope {
    VoxHotStmtDisableScope() { ++vox_codegen_hot_stmt_disable_depth(); }
    ~VoxHotStmtDisableScope() { if (vox_codegen_hot_stmt_disable_depth() > 0) --vox_codegen_hot_stmt_disable_depth(); }
    VoxHotStmtDisableScope(const VoxHotStmtDisableScope&) = delete;
    VoxHotStmtDisableScope& operator=(const VoxHotStmtDisableScope&) = delete;
};

struct VoxHotCodegenFunctionScope {
    bool enabled = false;
    bool previousActive = false;
    int previousDisable = 0;
    std::string previousScope;
    std::string previousPath;
    int previousSeq = 0;

    VoxHotCodegenFunctionScope(bool enable, const std::string& scope,
                               const std::string& rootPath = "root")
        : enabled(enable && vox_codegen_hot_stmt_wanted()) {
        if (!enabled) return;
        previousActive = vox_codegen_hot_stmt_active();
        previousDisable = vox_codegen_hot_stmt_disable_depth();
        previousScope = vox_codegen_hot_stmt_scope();
        previousPath = vox_codegen_hot_stmt_block_path();
        previousSeq = vox_codegen_hot_stmt_block_seq();
        vox_codegen_hot_stmt_active() = true;
        vox_codegen_hot_stmt_disable_depth() = 0;
        vox_codegen_hot_stmt_scope() = scope;
        vox_codegen_hot_stmt_block_path() = rootPath;
        vox_codegen_hot_stmt_block_seq() = 0;
    }
    ~VoxHotCodegenFunctionScope() {
        if (!enabled) return;
        vox_codegen_hot_stmt_active() = previousActive;
        vox_codegen_hot_stmt_disable_depth() = previousDisable;
        vox_codegen_hot_stmt_scope() = previousScope;
        vox_codegen_hot_stmt_block_path() = previousPath;
        vox_codegen_hot_stmt_block_seq() = previousSeq;
    }
    VoxHotCodegenFunctionScope(const VoxHotCodegenFunctionScope&) = delete;
    VoxHotCodegenFunctionScope& operator=(const VoxHotCodegenFunctionScope&) = delete;
};

inline std::string vox_hot_stmt_trim(const std::string& s) {
    std::size_t a = 0, b = s.size();
    while (a < b && std::isspace((unsigned char)s[a])) ++a;
    while (b > a && std::isspace((unsigned char)s[b - 1])) --b;
    return s.substr(a, b - a);
}

// Parse the argument list of `vox::FrameGuard _vfg(...)`.
inline bool vox_hot_parse_frame_guard_args(const std::string& code, std::size_t openParen,
                                           std::vector<std::string>& args,
                                           std::size_t& closeParen) {
    args.clear();
    std::size_t start = openParen + 1;
    int depth = 0;
    bool inStr = false, inChr = false, esc = false;
    for (std::size_t i = openParen + 1; i < code.size(); ++i) {
        char c = code[i];
        if (inStr || inChr) {
            if (esc) { esc = false; continue; }
            if (c == '\\') { esc = true; continue; }
            if ((inStr && c == '"') || (inChr && c == '\'')) { inStr = false; inChr = false; }
            continue;
        }
        if (c == '"') { inStr = true; continue; }
        if (c == '\'') { inChr = true; continue; }
        if (c == '(') { ++depth; continue; }
        if (c == ')') {
            if (depth == 0) {
                args.push_back(vox_hot_stmt_trim(code.substr(start, i - start)));
                closeParen = i;
                return true;
            }
            --depth;
            continue;
        }
        if (c == ',' && depth == 0) {
            args.push_back(vox_hot_stmt_trim(code.substr(start, i - start)));
            start = i + 1;
        }
    }
    return false;
}

// Replace literal FrameGuard metadata in a helper body with a runtime lookup.
// This keeps helper object code textually stable when an unrelated edit shifts
// Vox source line numbers; the small generated metadata TU carries new lines.
inline void vox_hot_transform_frame_guards(std::string& code, const std::string& owner) {
    const std::string needle = "vox::FrameGuard _vfg(";
    std::string out;
    out.reserve(code.size() + 128);
    std::size_t pos = 0;
    int guardIndex = 0;
    while (true) {
        std::size_t f = code.find(needle, pos);
        if (f == std::string::npos) break;
        out.append(code, pos, f - pos);
        std::vector<std::string> args;
        std::size_t close = 0;
        if (!vox_hot_parse_frame_guard_args(code, f + needle.size() - 1, args, close) ||
            args.size() != 8) {
            out.append(code, f, needle.size());
            pos = f + needle.size();
            continue;
        }
        VoxHotStmtMetaEntry m;
        m.unit = owner;
        m.index = guardIndex;
        m.file = args[0]; m.line = args[1]; m.source = args[2];
        m.c1 = args[3]; m.l1 = args[4]; m.c2 = args[5]; m.l2 = args[6]; m.func = args[7];
        vox_codegen_hot_stmt_meta_entries().push_back(std::move(m));
        out += "vox_hot::StmtFrameGuard _vfg(\"" + owner + "\", " +
               std::to_string(guardIndex) + ");";
        pos = close + 1;
        if (pos < code.size() && code[pos] == ';') ++pos;
        ++guardIndex;
    }
    out.append(code, pos, std::string::npos);
    code.swap(out);
}

inline std::string vox_hot_strip_generated_lambdas(const std::string& code) {
    std::string out;
    out.reserve(code.size());
    for (std::size_t i = 0; i < code.size();) {
        std::size_t sig = 0;
        if (code.compare(i, 6, "([&]()") == 0) sig = 6;
        else if (code.compare(i, 6, "([=]()") == 0) sig = 6;
        if (!sig) { out.push_back(code[i]); ++i; continue; }
        int depth = 0;
        bool inStr = false, inChr = false, esc = false;
        std::size_t j = i;
        for (; j < code.size(); ++j) {
            char c = code[j];
            if (inStr || inChr) {
                if (esc) { esc = false; continue; }
                if (c == '\\') { esc = true; continue; }
                if ((inStr && c == '"') || (inChr && c == '\'')) { inStr = false; inChr = false; }
                continue;
            }
            if (c == '"') { inStr = true; continue; }
            if (c == '\'') { inChr = true; continue; }
            if (c == '(') ++depth;
            else if (c == ')') {
                if (--depth == 0) { ++j; break; }
            }
        }
        i = j;
    }
    return out;
}
inline bool vox_codegen_hot_statement_safe(const std::string& code) {
    std::string s = vox_hot_strip_generated_lambdas(code);
    return s.find("return") == std::string::npos &&
           s.find("break;") == std::string::npos &&
           s.find("continue;") == std::string::npos &&
           s.find("co_await") == std::string::npos &&
           s.find("co_return") == std::string::npos &&
           s.find("goto ") == std::string::npos;
}

inline std::string vox_hot_register_stmt_unit(std::string code, const std::string& path) {
    if (!vox_codegen_hot_stmt_active() || vox_codegen_hot_stmt_disable_depth() > 0 || code.empty()) return "";
    std::string name = "vox_hot_stmt_" +
        vox_hot_stmt_hex(vox_hot_stmt_fnv1a(vox_codegen_hot_stmt_scope() + "|" + path));
    for (const auto& u : vox_codegen_hot_stmt_units()) {
        if (u.name == name) return name + "();";
    }
    vox_hot_transform_frame_guards(code, name);
    vox_codegen_hot_stmt_units().push_back({name, std::move(code)});
    return name + "();";
}

struct VoxCodegenSourceScope {
    std::string previousFile;
    std::string previousText;

    VoxCodegenSourceScope(const std::string& file,
                          const std::string& text)
        : previousFile(vox_codegen_source_file()),
          previousText(vox_codegen_source_text()) {
        vox_codegen_source_file() = file;
        vox_codegen_source_text() = text;
    }

    ~VoxCodegenSourceScope() {
        vox_codegen_source_file() = previousFile;
        vox_codegen_source_text() = previousText;
    }
};

inline std::string vox_codegen_source_line(int line) {
    const std::string& text = vox_codegen_source_text();
    if (line <= 0 || text.empty()) return "";

    std::size_t start = 0;
    int currentLine = 1;

    while (currentLine < line) {
        std::size_t pos = text.find('\n', start);
        if (pos == std::string::npos) return "";
        start = pos + 1;
        ++currentLine;
    }

    std::size_t end = text.find('\n', start);
    if (end == std::string::npos) end = text.size();

    while (end > start && text[end - 1] == '\r') {
        --end;
    }

    return text.substr(start, end - start);
}

inline std::string vox_codegen_function_literal() {
    return "\"" + escapeCString(vox_codegen_current_function()) + "\"";
}

inline std::string vox_codegen_wrap_statement(const std::string& code, int line) {
    if (line <= 0 || vox_codegen_source_file().empty()) {
        return code;
    }

    std::string sourceLine = vox_codegen_source_line(line);
    if (sourceLine.empty()) {
        return code;
    }

    int colStart = 0;
    while (colStart < static_cast<int>(sourceLine.size()) &&
           (sourceLine[colStart] == ' ' || sourceLine[colStart] == '\t')) {
        ++colStart;
    }

    int colLen = static_cast<int>(sourceLine.size()) - colStart;
    if (colLen <= 0) {
        colLen = 1;
    }

    return "{ vox::FrameGuard _vfg(\""
        + escapeCString(vox_codegen_source_file()) + "\", "
        + std::to_string(line) + ", \""
        + escapeCString(sourceLine) + "\", "
        + std::to_string(colStart) + ", "
        + std::to_string(colLen) + ", -1, 0, "
        + vox_codegen_function_literal() + "); "
        + code + " }";
}

//  "" FrameGuard  lambda
//   `T x = expr;`  `{ }`
//   `T x = ([&]{ FrameGuard ...; return (expr); }());`
//   //
inline std::string vox_codegen_wrap_expr(const std::string& expr, int line) {
    if (expr.empty() || expr == "{}") {
        return expr;   //  return  {}
    }
    if (line <= 0 || vox_codegen_source_file().empty()) {
        return expr;
    }

    std::string sourceLine = vox_codegen_source_line(line);
    if (sourceLine.empty()) {
        return expr;
    }

    int colStart = 0;
    while (colStart < static_cast<int>(sourceLine.size()) &&
           (sourceLine[colStart] == ' ' || sourceLine[colStart] == '\t')) {
        ++colStart;
    }

    int colLen = static_cast<int>(sourceLine.size()) - colStart;
    if (colLen <= 0) {
        colLen = 1;
    }

    return "([&]() { vox::FrameGuard _vfg(\""
        + escapeCString(vox_codegen_source_file()) + "\", "
        + std::to_string(line) + ", \""
        + escapeCString(sourceLine) + "\", "
        + std::to_string(colStart) + ", "
        + std::to_string(colLen) + ", -1, 0, "
        + vox_codegen_function_literal() + "); return ("
        + expr + "); }())";
}

//   vox:: 
//   catch  vox:: 
inline bool vox_is_builtin_exception_name(const std::string& name) {
    static const std::set<std::string> names = {
        "Exception", "NameException", "IndexException", "IndexOutException",
        "TypeException", "SyntaxException", "ZeroDivisionException",
        "ValueException", "ArgumentException", "FileNotFoundException",
        "PermissionException", "IOException", "MemoryException",
        "NullReferenceException"
    };
    std::string shortName = name;
    auto pos = shortName.rfind("::");
    if (pos != std::string::npos) shortName = shortName.substr(pos + 2);
    pos = shortName.rfind('.');
    if (pos != std::string::npos) shortName = shortName.substr(pos + 1);
    return names.count(shortName) > 0;
}

//  
inline std::set<std::string>& vox_abstract_classes() {
    static std::set<std::string> s;
    return s;
}

//   shared_ptr 
inline std::set<std::string>& vox_has_subclasses() {
    static std::set<std::string> s;
    return s;
}

//   shared_ptr  weak  Parser 
inline std::set<std::string>& vox_shared_types() {
    static std::set<std::string> s;
    return s;
}

// Shared-owned classes whose Vox _init_ must run after make_shared has
// created the owning shared_ptr (so bullets.add(self) receives real ownership).
inline std::set<std::string>& vox_shared_deferred_init_types() {
    static std::set<std::string> s;
    return s;
}

//   NoInit  {}  {vox::NoInit()}
inline std::set<std::string>& vox_enum_type_names() {
    static std::set<std::string> s;
    return s;
}

//   Vox  C++  std::shared_ptr<T>
inline bool vox_is_shared_owned(const std::string& t) {
    if (t.empty()) return false;
    if (vox_abstract_classes().count(t)) return true;
    if (vox_has_subclasses().count(t))   return true;
    if (vox_shared_types().count(t))     return true;
    // "vox_mod_x::Node"  "Node"
    auto pos = t.rfind("::");
    if (pos != std::string::npos) {
        std::string s = t.substr(pos + 2);
        return vox_abstract_classes().count(s)
            || vox_has_subclasses().count(s)
            || vox_shared_types().count(s);
    }
    return false;
}

// delete obj: run the guarded Vox destructor once, then release this reference.
template <typename T>
inline void vox_delete_shared(std::shared_ptr<T>& p) {
    if (!p) return;
    p->_vox_destroy_();
    p.reset();
}

//  weak T 
inline bool vox_is_weak_type(const std::string& t) {
    return t.rfind("weak ", 0) == 0;
}
inline std::string vox_strip_weak(const std::string& t) {
    return vox_is_weak_type(t) ? t.substr(5) : t;
}
//  weak 
inline std::set<std::string>& vox_weak_fields() {
    static std::set<std::string> s;
    return s;
}
inline void vox_register_weak_field(const std::string& cls, const std::string& field) {
    if (cls.empty() || field.empty()) return;
    vox_weak_fields().insert(cls + "::" + field);
    auto p = cls.rfind("::");
    if (p != std::string::npos) {
        vox_weak_fields().insert(cls.substr(p + 2) + "::" + field);   // 
    }
}
inline bool vox_is_weak_field(const std::string& cls, const std::string& field) {
    if (cls.empty() || field.empty()) return false;
    if (vox_weak_fields().count(cls + "::" + field)) return true;
    auto p = cls.rfind("::");
    if (p != std::string::npos) {
        return vox_weak_fields().count(cls.substr(p + 2) + "::" + field) > 0;
    }
    return false;
}

// ===================== mapTypeToC =====================
inline std::string mapTypeToC(const std::string& typeName){
    if (typeName.empty()) return "vox::Any";

    //  weak T  std::weak_ptr<T>
    if (vox_is_weak_type(typeName)){
        std::string inner = vox_strip_weak(typeName);
        while (!inner.empty() && (inner.front() == ' ' || inner.front() == '\t'))
            inner.erase(inner.begin());
        while (!inner.empty() && (inner.back() == ' ' || inner.back() == '\t'))
            inner.pop_back();

        if (inner.empty()) return "std::weak_ptr<vox::Any>";

        std::string ci = mapTypeToC(inner);

        //  weak_ptr 
        //    inner  shared_ptr<T> weak_ptr<T>
        if (ci.rfind("std::shared_ptr<", 0) == 0 && ci.back() == '>'){
            return "std::weak_ptr<" + ci.substr(16, ci.size() - 17) + ">";
        }
        return "std::weak_ptr<" + ci + ">";
    }

    // Vox Point<T> maps to the inline C++ vox::VoxPoint<T> wrapper (non-owning pointer).
    {
        auto mapPointInner = [&](const std::string& prefix) -> std::string {
            if (typeName.rfind(prefix, 0) == 0 && typeName.back() == '>') {
                std::string inner = typeName.substr(prefix.size(), typeName.size() - prefix.size() - 1);
                while (!inner.empty() && inner.front() == ' ') inner.erase(inner.begin());
                while (!inner.empty() && inner.back()  == ' ') inner.pop_back();
                return "vox::VoxPoint<" + mapTypeToC(inner) + ">";
            }
            return "";
        };
        // Only the class imported from Code/point is mapped.  A plain `Point<T>`
        // in a project that did not import point.Point is a normal user class.
        std::string mapped = mapPointInner("vox_mod_Code_point::Point<");
        if (!mapped.empty()) return mapped;
    }
    //  asyncio.Task  
    //    vox_abstract_classes / vox_has_subclasses 
    if (typeName.rfind("vox_mod_Code_asyncio::Task<", 0) == 0 && typeName.back() == '>') {
        std::string inner = typeName.substr(27, typeName.size() - 28);
        while (!inner.empty() && inner.front() == ' ') inner.erase(inner.begin());
        while (!inner.empty() && inner.back()  == ' ') inner.pop_back();
        return "vox::Task<" + mapTypeToC(inner) + ">";
    }
    if (typeName == "vox_mod_Code_asyncio::Task") {
        return "vox::Task<vox::Any>";
    }
    if (typeName.rfind("Task<", 0) == 0 && typeName.back() == '>') {
        std::string inner = typeName.substr(5, typeName.size() - 6);
        while (!inner.empty() && inner.front() == ' ') inner.erase(inner.begin());
        while (!inner.empty() && inner.back()  == ' ') inner.pop_back();
        return "vox::Task<" + mapTypeToC(inner) + ">";
    }
    if (typeName == "Task") {
        return "vox::Task<vox::Any>";
    }

    //  T? 
    if (typeName.back() == '?'){
        std::string inner = typeName.substr(0, typeName.size() - 1);
        return "std::optional<" + mapTypeToC(inner) + ">";
    }

    //   /  /  weak   shared_ptr
    if (vox_is_shared_owned(typeName)) {
        return "std::shared_ptr<" + typeName + ">";
    }

    // ----  C++  ----
    if (typeName == "bool")   return "bool";
    if (typeName == "char")   return "char";
    if (typeName == "int")    return "int";
    if (typeName == "void")   return "void";
    if (typeName == "any")    return "vox::Any";
    // VoxObject is the built-in marker type. As a variable type it is
    // represented by the same type-erased storage as any; `is VoxObject`
    // still checks the dynamic built-in trait at runtime.
    if (typeName == "VoxObject") return "vox::Any";
    if (typeName == "float")  return "float";
    if (typeName == "double") return "double";

    // ---- Vox  ----
    if (typeName == "string") return "vox::String";

    // ----  ----
    if (typeName == "int8")   return "int8_t";
    if (typeName == "int16")  return "int16_t";
    if (typeName == "int32")  return "int32_t";
    if (typeName == "int64")  return "int64_t";
    if (typeName == "uint8")  return "uint8_t";
    if (typeName == "uint16") return "uint16_t";
    if (typeName == "uint32") return "uint32_t";
    if (typeName == "uint64") return "uint64_t";
    if (typeName == "byte")   return "uint8_t";

    // ---- ReturnType(ParamType1, ParamType2, ...) ----
    {
        auto open = typeName.find('(');
        if (open != std::string::npos && typeName.back() == ')'){
            std::string retType = typeName.substr(0, open);
            std::string paramsStr = typeName.substr(open + 1, typeName.size() - open - 2);

            std::string cRet = mapTypeToC(retType);

            // 
            std::vector<std::string> params;
            {
                int depth = 0;
                std::size_t start = 0;
                for (std::size_t i = 0; i < paramsStr.size(); ++i){
                    char c = paramsStr[i];
                    if (c == '<' || c == '(') depth++;
                    else if (c == '>' || c == ')') depth--;
                    else if (c == ',' && depth == 0){
                        params.push_back(paramsStr.substr(start, i - start));
                        start = i + 1;
                    }
                }
                if (start < paramsStr.size()){
                    params.push_back(paramsStr.substr(start));
                }
            }

            std::string cParams;
            for (std::size_t i = 0; i < params.size(); ++i){
                if (i > 0) cParams += ", ";
                std::string p = params[i];
                while (!p.empty() && (p.front() == ' ' || p.front() == '\t')) p.erase(p.begin());
                while (!p.empty() && (p.back()  == ' ' || p.back()  == '\t')) p.pop_back();
                cParams += mapTypeToC(p);
            }

            return "std::function<" + cRet + "(" + cParams + ")>";
        }
    }

    auto startsWith = [](const std::string& s, const std::string& p){
        return s.size() >= p.size() && s.compare(0, p.size(), p) == 0;
    };
    auto trim = [](std::string s){
        while (!s.empty() && s.front() == ' ') s.erase(s.begin());
        while (!s.empty() && s.back()  == ' ') s.pop_back();
        return s;
    };
    auto splitTop = [](const std::string& s, char delim){
        std::vector<std::string> parts;
        int depth = 0;
        std::size_t start = 0;
        for (std::size_t i = 0; i < s.size(); ++i){
            if (s[i] == '<') depth++;
            else if (s[i] == '>') depth--;
            else if (s[i] == delim && depth == 0){
                parts.push_back(s.substr(start, i - start));
                start = i + 1;
            }
        }
        parts.push_back(s.substr(start));
        return parts;
    };

    // ---- Vox  ----
    if (startsWith(typeName, "tuple<") && typeName.back() == '>'){
        std::string inner = typeName.substr(6, typeName.size() - 7);
        auto parts = splitTop(inner, ',');
        std::string cInner;
        for (std::size_t i = 0; i < parts.size(); ++i){
            if (i > 0) cInner += ", ";
            cInner += mapTypeToC(trim(parts[i]));
        }
        return "std::tuple<" + cInner + ">";
    }
    if (startsWith(typeName, "FinalList<") && typeName.back() == '>'){
        std::string inner = typeName.substr(10, typeName.size() - 11);
        return "vox::FinalList<" + mapTypeToC(trim(inner)) + ">";
    }
    if (startsWith(typeName, "List<") && typeName.back() == '>'){
        std::string inner = typeName.substr(5, typeName.size() - 6);
        return "vox::List<" + mapTypeToC(trim(inner)) + ">";
    }
    if (startsWith(typeName, "FinalDict<") && typeName.back() == '>'){
        std::string inner = typeName.substr(10, typeName.size() - 11);
        auto parts = splitTop(inner, ',');
        if (parts.size() == 2){
            return "vox::FinalDict<" + mapTypeToC(trim(parts[0])) + ", "
                                     + mapTypeToC(trim(parts[1])) + ">";
        }
    }
    if (startsWith(typeName, "Dict<") && typeName.back() == '>'){
        std::string inner = typeName.substr(5, typeName.size() - 6);
        auto parts = splitTop(inner, ',');
        if (parts.size() == 2){
            return "vox::Dict<" + mapTypeToC(trim(parts[0])) + ", "
                               + mapTypeToC(trim(parts[1])) + ">";
        }
    }
    //   Reactive 
    if (startsWith(typeName, "Reactive<") && typeName.back() == '>'){
        std::string inner = typeName.substr(9, typeName.size() - 10);
        return "vox::Reactive<" + mapTypeToC(trim(inner)) + ">";
    }
    //  Foo<A, B, ...>  Foo<mapTypeToC(A), mapTypeToC(B), ...>
    if (typeName.back() == '>'){
        auto open = typeName.find('<');
        if (open != std::string::npos && open > 0){
            std::string base = typeName.substr(0, open);
            std::string inner = typeName.substr(open + 1, typeName.size() - open - 2);
            auto parts = splitTop(inner, ',');
            std::string cInner;
            for (std::size_t i = 0; i < parts.size(); ++i){
                if (i > 0) cInner += ", ";
                cInner += mapTypeToC(trim(parts[i]));
            }
            if (base == "tuple") return "std::tuple<" + cInner + ">";
            return base + "<" + cInner + ">";
        }
    }
    return typeName;
}

//  Vox    tag  vox_type_tag 
inline std::string voxTagOfTypeName(const std::string& raw){
    auto trim = [](std::string s){
        while (!s.empty() && (s.front() == ' ' || s.front() == '\t')) s.erase(s.begin());
        while (!s.empty() && (s.back()  == ' ' || s.back()  == '\t')) s.pop_back();
        return s;
    };

    std::string t = trim(raw);

    while (!t.empty() && t.back() == '?') t.pop_back();

    bool isArr = false;
    while (t.size() >= 2 && t.compare(t.size() - 2, 2, "[]") == 0){
        t.erase(t.size() - 2);
        isArr = true;
    }
    if (isArr) return "List<" + voxTagOfTypeName(t) + ">";

    auto lt = t.find('<');
    if (lt == std::string::npos){
        std::string b = t;
        auto p = b.rfind("::");
        if (p != std::string::npos) b = b.substr(p + 2);
        if (b == "int32") b = "int";      //   C++  tag 
        if (b == "byte")  b = "uint8";    //  byte  uint8_t
        if (b == "Tuple") b = "tuple";    //  typeof()  "tuple"
        return b;
    }

    std::string base = trim(t.substr(0, lt));
    auto p = base.rfind("::");
    if (p != std::string::npos) base = base.substr(p + 2);
    if (base == "Tuple") base = "tuple";

    std::string inner = t.substr(lt + 1);
    if (!inner.empty() && inner.back() == '>') inner.pop_back();

    std::vector<std::string> parts;
    {
        int depth = 0;
        std::size_t start = 0;
        for (std::size_t i = 0; i < inner.size(); ++i){
            char c = inner[i];
            if (c == '<')      depth++;
            else if (c == '>') depth--;
            else if (c == ',' && depth == 0){
                parts.push_back(inner.substr(start, i - start));
                start = i + 1;
            }
        }
        parts.push_back(inner.substr(start));
    }

    std::string out = base + "<";
    for (std::size_t i = 0; i < parts.size(); ++i){
        if (i > 0) out += ", ";
        out += voxTagOfTypeName(trim(parts[i]));
    }
    out += ">";
    return out;
}

inline bool vox_isCheapType(const std::string& t) {
    return t == "int" || t == "float" || t == "double" || t == "bool" || t == "char" || t == "void" ||
           t == "int8_t" || t == "int16_t" || t == "int32_t" || t == "int64_t" ||
           t == "uint8_t" || t == "uint16_t" || t == "uint32_t" || t == "uint64_t";
}

// =====================  =====================

class NumberNode : public AstNode{
public:
    int64_t value;
    std::string rawText;                      //  

    explicit NumberNode(int64_t argValue, std::string raw = "")
        : value(argValue), rawText(std::move(raw)) {}

    std::string toString() const override { return std::to_string(value); }

    std::string toC() const override {
        //  /  / 
        if (!rawText.empty()) return rawText;
        return std::to_string(value);
    }
};

class BoolNode : public AstNode{
public:
    bool value;
    explicit BoolNode(bool argValue) : value(argValue) {}
    std::string toString() const override { return value ? "true" : "false"; }
    std::string toC() const override { return value ? "true" : "false"; }
};

// ""  NullNode 
inline std::string nullAsType(const std::string& typeName){
    //  T?  nullopt
    if (!typeName.empty() && typeName.back() == '?') {
        return "std::nullopt";
    }

    if (typeName == "string") return "\"\"";
    if (typeName == "bool")   return "false";
    if (typeName == "float")  return "0.0f";
    if (typeName == "double") return "0.0";
    if (typeName == "char")   return "'\\0'";
    if (typeName == "int" || typeName == "int8" || typeName == "int16" ||
        typeName == "int32" || typeName == "int64" ||
        typeName == "uint8" || typeName == "uint16" ||
        typeName == "uint32" || typeName == "uint64")
        return "0";
    if (typeName == "byte")   return "0";
    //  / 
    return mapTypeToC(typeName) + "()";
}

class NullNode : public AstNode {
public:
    //   Parser  typeCheck 
    std::string explicitType;

    std::string toString() const override { return "null"; }
    std::string toC() const override {
        if (!explicitType.empty()){
            return nullAsType(explicitType);   // "" / 0 / false / T()
        }
        return "{}";   // C++ 
    }
};

class StringNode : public AstNode{
public:
    std::string value;
    explicit StringNode(std::string argValue) : value(std::move(argValue)) {}
    std::string toString() const override { return value; }
    std::string toC() const override { return "\"" + escapeCString(value) + "\""; }
};

class CharNode : public AstNode{
public:
    char value;
    explicit CharNode(char argValue) : value(argValue) {}
    std::string toString() const override { return std::string(1, value); }
    std::string toC() const override {
        std::string escaped;
        switch (value){
        case '\'': escaped = "\\'";  break;
        case '\\': escaped = "\\\\"; break;
        case '\n': escaped = "\\n";  break;
        case '\r': escaped = "\\r";  break;
        case '\t': escaped = "\\t";  break;
        case '\a': escaped = "\\a";  break;
        case '\b': escaped = "\\b";  break;
        case '\f': escaped = "\\f";  break;
        case '\v': escaped = "\\v";  break;
        case '\0': escaped = "\\0";  break;
        default:
            escaped = std::string(1, value);
            break;
        }
        return "'" + escaped + "'";
    }
};

class FloatNode : public AstNode{
public:
    double value;
    bool isFloat32;                    // true = float, false = double
    explicit FloatNode(double v, bool f32 = false)
        : value(v), isFloat32(f32) {}

    std::string toString() const override {
        std::string s = std::to_string(value);
        return isFloat32 ? s + "f" : s;
    }
    std::string toC() const override {
        //  e C++ 
        std::string s = std::to_string(value);
        if (s.find('.') == std::string::npos && s.find('e') == std::string::npos){
            s += ".0";
        }
        return isFloat32 ? s + "f" : s;
    }
};

class RefArgNode : public AstNode {
public:
    AstNodePtr target;
    bool targetIsOptional = false;
    bool isCallArgument = false;   // true for ref arguments in calls; false for `Point<T> p = ref x`
    bool listIndexTarget = false;  // true for ref list[i]; bounds are supplied by the List
    AstNodePtr listObject;         // list expression for a bounds-checked ref list[i]
    AstNodePtr listIndex;          // index expression for a bounds-checked ref list[i]

    explicit RefArgNode(AstNodePtr t) : target(std::move(t)) {}

    std::string toString() const override {
        return "Ref(" + (target ? target->toString() : "") + ")";
    }
    std::string toC() const override {
        if (!isCallArgument) {
            if (listIndexTarget && listObject && listIndex) {
                // Preserve the owning List's range so pointer math / indexing can be checked.
                return "vox::make_point_index(" + listObject->toC() + ", " + listIndex->toC() + ")";
            }
            // Address-of expression: non-owning Point<T> pointing at the lvalue.
            return "vox::make_point(" + target->toC() + ")";
        }
        std::string c = target->toC();
        //  optional<T>  T&
        if (targetIsOptional){
            return "vox::vox_opt_get_ref(" + c + ")";
        }
        return c;
    }
    bool needsStringInclude() const override {
        return target ? target->needsStringInclude() : false;
    }
};

inline std::string vox_safe_cpp_name(const std::string& n) {
    static const char* reserved[] = {
        "std","main","alignas","alignof","and","and_eq","asm","auto","bitand","bitor",
        "bool","break","case","catch","char","char8_t","char16_t","char32_t","class",
        "compl","concept","const","consteval","constexpr","constinit","const_cast",
        "continue","co_await","co_return","co_yield","decltype","default","delete","do",
        "double","dynamic_cast","else","enum","explicit","export","extern","false",
        "float","for","friend","goto","if","inline","int","long","mutable","namespace",
        "new","noexcept","not","not_eq","nullptr","operator","or","or_eq","private",
        "protected","public","register","reinterpret_cast","requires","return","short",
        "signed","sizeof","static","static_assert","static_cast","struct","switch",
        "template","this","thread_local","throw","true","try","typedef","typeid",
        "typename","union","unsigned","using","virtual","void","volatile","wchar_t",
        "while","xor","xor_eq"
    };
    for (const char* r : reserved) if (n == r) return "vox_user_" + n;
    return n;
}

class VariableNode : public AstNode{
public:
    std::string name;
    int line = 0;
    int col = 0;
    bool needsDeref = false;
    bool forceNoDeref = false;
    bool isOptionalLoopVar = false;
    bool isGlobal = false;              //  
    bool isGlobalTopLevel = false;      //   app ?::vox_g_ 
    bool isHeapCaptured = false;     //   ref lambda 
    bool isWeak = false;
    bool isAssignmentTarget = false;
    bool isAddressTarget = false;      // target of a non-argument `ref expr` (Point address-of)
    std::shared_ptr<VarAccessSpec> accessor;
    bool accessorRaw = false;
    bool accessorIsField = false;
    bool accessorIsStatic = false;
    bool accessorUseGetter = false;
    std::string accessorOwnerClass;

    explicit VariableNode(std::string argName, int srcLine = 0, int srcCol = 0)
        : name(std::move(argName)), line(srcLine), col(srcCol) {}

    std::string toString() const override { return name; }
    std::string toC() const override {
        std::string n = vox_safe_cpp_name(name);
        if (isGlobal &&
            n.find("::") == std::string::npos &&
            n.compare(0, 6, "vox_g_") != 0){
            n = "vox_g_" + n;
        }

        const bool customAccessorRead = accessor && accessorUseGetter && !accessorRaw && accessor->readBody;
        if (customAccessorRead) {
            if (accessorIsField) {
                n = std::string(accessorIsStatic ? (accessorOwnerClass + "::") : "this->")
                    + "vox_acc_get_" + vox_safe_cpp_name(name) + "()";
            } else {
                n = "vox_acc_get_" + n + "()";
            }
        }
        if (needsDeref && !forceNoDeref){
            return "vox::vox_opt_get(" + n + ")";
        }
        if (isHeapCaptured && !isGlobal && !customAccessorRead) {
            return "(*" + n + ")";   //  
        }
        return n;
    }
};

class NamedArgNode : public AstNode {
public:
    std::string name;
    AstNodePtr value;

    NamedArgNode(std::string n, AstNodePtr v)
        : name(std::move(n)), value(std::move(v)) {}

    std::string toString() const override {
        return name + "=" + (value ? value->toString() : std::string());
    }
    //  CallNode  NamedArgNode
    // 
    std::string toC() const override {
        return value ? value->toC() : std::string();
    }
    bool needsStringInclude() const override {
        return value ? value->needsStringInclude() : false;
    }
};

class SelfNode : public AstNode {
public:
    bool isAppendSelf = false;
    std::string toString() const override { return "Self"; }
    std::string toC() const override { 
        return isAppendSelf ? "other" : "(*this)";
    }
};

class SelfSharedNode : public AstNode {
public:
    bool appendSelf = false;
    explicit SelfSharedNode(bool asAppend = false) : appendSelf(asAppend) {}
    std::string toString() const override { return "SelfShared"; }
    std::string toC() const override {
        return std::string(appendSelf ? "other" : "(*this)") + "._vox_self_shared_()";
    }
};

class OtherNode : public AstNode {
public:
    std::string toString() const override { return "Other"; }
    std::string toC() const override { return "other"; }
};

// `delete self;` / `delete obj;` -- consumes a class instance immediately.
// For shared-owned classes the variable is reset; `self` cannot reset its
// caller's shared_ptr, so it marks the object destroyed via _vox_destroy_().
class DeleteNode : public AstNode {
public:
    AstNodePtr target;
    int line = 0;
    int col = 0;
    int len = 1;
    bool sharedTarget = false;
    DeleteNode(AstNodePtr t, int srcLine, int srcCol, int srcLen)
        : target(std::move(t)), line(srcLine), col(srcCol), len(srcLen) {}
    std::string toString() const override {
        return "Delete(" + (target ? target->toString() : std::string("?")) + ")";
    }
    std::string toC() const override {
        if (!target) return "((void)0)";
        if (sharedTarget) return "vox::vox_delete_shared(" + target->toC() + ")";
        return target->toC() + "._vox_destroy_()";
    }
    bool needsStringInclude() const override { return target && target->needsStringInclude(); }
};

class SuperNode : public AstNode {
public:
    std::string superClass;
    bool isAppendSuper = false;   //   append 
    explicit SuperNode(std::string base = "") : superClass(std::move(base)) {}
    std::string toString() const override { return "Super"; }
    std::string toC() const override { return "(*this)"; }
};

class ListLiteralNode : public AstNode {
public:
    std::vector<AstNodePtr> items;
    explicit ListLiteralNode(std::vector<AstNodePtr> i) : items(std::move(i)) {}
    std::string targetType;   //   Parser 
    std::string toString() const override {
        std::string r = "[";
        for (std::size_t i = 0; i < items.size(); ++i){
            if (i > 0) r += ", ";
            r += items[i]->toString();
        }
        r += "]";
        return r;
    }
    std::string toC() const override {
        //    C++ C++ 
        if (items.empty()) {
            return "{}";
        }

        //  / 
        std::string container = "vox::List";
        std::string innerVox;
        if (!targetType.empty() && targetType.back() == '>') {
            if (targetType.compare(0, 10, "FinalList<") == 0) {
                container = "vox::FinalList";
                innerVox = targetType.substr(10, targetType.size() - 11);
            } else if (targetType.compare(0, 5, "List<") == 0) {
                container = "vox::List";
                innerVox = targetType.substr(5, targetType.size() - 6);
            }
        }
        std::string inner = innerVox.empty() ? "vox::Any" : mapTypeToC(innerVox);

        //   shared_ptr add 
        //    List::add  make_shared  initializer_list 
        if (inner.rfind("std::shared_ptr<", 0) == 0) {
            std::string r = "([]() { " + container + "<" + inner + "> _vox_l;";
            for (const auto& item : items) {
                r += " _vox_l.add(" + (item ? item->toC() : "vox::Any()") + ");";
            }
            r += " return _vox_l; })()";
            return r;
        }

        // initializer_list 
        std::string r = container + "<" + inner + ">{";
        for (std::size_t i = 0; i < items.size(); ++i) {
            if (i > 0) r += ", ";
            r += items[i] ? items[i]->toC() : "vox::Any()";
        }
        r += "}";
        return r;
    }

    bool needsStringInclude() const override {
        for (const auto& x : items) if (x->needsStringInclude()) return true;
        return false;
    }
};

class MemberAccessNode : public AstNode {
public:
    AstNodePtr object;
    std::string member;
    bool namespaceAccess;
    bool isPointerAccess = false; //  
    bool objectNeedsDeref = false;   //  object  optional
    bool isWeakField = false;        //   weak_ptr typeCheck 
    bool isAssignmentTarget = false;  // other.id = value / other.id += value
    bool isAddressTarget = false;     // target of a non-argument `ref expr`
    bool accessorUseGetter = false;
    bool accessorRaw = false;
    bool accessorIsStatic = false;
    std::shared_ptr<VarAccessSpec> accessor;
    int line = 0;
    int col = 0;
    std::string objectType;       //  typeCheck  toC  -> vs .

    //  weak "Container::child"  
    //   Parser::collectMembers() 
    static bool vox_member_on_weak(const AstNodePtr& obj, const std::string& objType) {
        // 1) object  weak  / weak 
        if (vox_is_weak_type(objType)) return true;
        if (auto v = std::dynamic_pointer_cast<VariableNode>(obj)) {
            if (v->isWeak) return true;
        }
        if (auto m = std::dynamic_pointer_cast<MemberAccessNode>(obj)) {
            if (m->isWeakField) return true;
            // 2)  obj  `c.child`
            //      m->objectType = "Container"c m->member = "child"
            if (vox_is_weak_field(m->objectType, m->member)) return true;
        }
        return false;
    }

    MemberAccessNode(AstNodePtr obj, std::string mem, bool ns = false, int srcLine = 0, int srcCol = 0)
        : object(std::move(obj)), member(std::move(mem)), namespaceAccess(ns), line(srcLine), col(srcCol) {}

    std::string toString() const override { return object->toString() + "." + member; }

    //  self.xxx / game / ...
    std::string derefLabel() const {
        std::string s = object ? object->toString() : std::string("?");
        if (s.rfind("Self", 0) == 0) s = "self" + s.substr(4);
        // 
        std::string cleaned;
        for (std::size_t i = 0; i < s.size(); ){
            if (s.compare(i, 6, "vox_g_") == 0) i += 6;
            else cleaned += s[i++];
        }
        s = cleaned;
        if (s.size() > 60) s = s.substr(0, 57) + "...";
        return s;
    }

    std::string toC() const override {
        if (member == "value" && !namespaceAccess && object) {
            std::string ot = objectType;
            while (!ot.empty() && (ot.back() == '?' || ot.back() == '&')) ot.pop_back();
            if (ot == "any" || ot == "VoxObject" || ot == "vox::Any") {
                return "vox::vox_any_value(" + object->toC() + ")";
            }
        }
        if (accessorUseGetter && accessor && accessor->readBody) {
            return toCMember("vox_acc_get_" + vox_safe_cpp_name(member) + "()");
        }
        return toCMember(member);
    }

    std::string toCMember(const std::string& memberExpr) const {
        if (auto sn = std::dynamic_pointer_cast<SuperNode>(object)){
            if (sn->isAppendSuper){
                return "other." + sn->superClass + "::" + memberExpr;
            }
            return sn->superClass + "::" + memberExpr;
        }
        if (namespaceAccess){
            return object->toC() + "::" + memberExpr;
        }

        //   object  optionalitem.iconImage  item.iconImage  Image?
        //    object  VariableNode vox_opt_get
        std::string objC = object->toC();
        if (objectNeedsDeref) {
            objC = "vox::vox_opt_get(" + objC + ")";
        }

        //  weakobject  std::weak_ptr<T>   lock  shared_ptr -> 
        //    shared_ptr  obj.child.method() 
        if (vox_member_on_weak(object, objectType)) {
            return "vox::vox_ptr_check(vox::vox_weak_lock(" + objC + "), \""
                 + escapeCString(derefLabel()) + "\")->" + memberExpr;
        }

        //   -> 
        bool useArrow = isPointerAccess;
        if (!useArrow && !objectType.empty()) {
            std::string shortT = objectType;
            while (!shortT.empty() && shortT.back() == '?') shortT.pop_back();
            if (vox_is_shared_owned(shortT)) useArrow = true;
        }
        if (useArrow) {
            //   shared_ptr null  NullReferenceException
            //    traceback
            //   self / super / other  C++  (*this) / other  shared_ptr
            bool rawSelf = std::dynamic_pointer_cast<SelfNode>(object) ||
                           std::dynamic_pointer_cast<SuperNode>(object) ||
                           std::dynamic_pointer_cast<OtherNode>(object);
            if (!rawSelf && !objectType.empty()){
                return "vox::vox_ptr_check(" + objC + ", \""
                     + escapeCString(derefLabel()) + "\")->" + memberExpr;
            }
            return objC + "->" + memberExpr;
        }

        if (std::dynamic_pointer_cast<StringNode>(object)){
            return "vox::String(" + objC + ")." + memberExpr;
        }
        return objC + "." + memberExpr;        //   objC
    }
    bool needsStringInclude() const override { return object->needsStringInclude(); }
};

// ============================================================
//  optional vox::vox_opt_get(inner)
//    Parser  " / " 
//     T{} / 0 / false
// ============================================================
class OptUnwrapNode : public AstNode {
public:
    AstNodePtr inner;
    int line = 0;

    explicit OptUnwrapNode(AstNodePtr e, int ln = 0)
        : inner(std::move(e)), line(ln) {}

    std::string toC() const override {
        return "vox::vox_opt_get(" + inner->toC() + ")";
    }

    //  AstNode  toString() make_shared 
    std::string toString() const override {
        return "OptUnwrap(" + (inner ? inner->toString() : "null") + ")";
    }

    int getLine() const { return line; }
};

class IndexNode : public AstNode {
public:
    AstNodePtr object;
    AstNodePtr index;

    //  Vox 
    int line = 0;
    int col = 0;

    //  Vox 
    std::string traceFile;
    std::string traceSource;
    int indexCol = 0;
    int indexLen = 0;

    bool isTupleIndex = false;
    bool isAssignmentTarget = false;
    bool magicIndexSetter = false;   // assignment uses `_index_(index, value)`
    std::string magicIndexReturnType; // matched getter/setter method return type
    std::string magicIndexParamType;  // selected first _index_ parameter (Vox type)
    std::string magicIndexValueType;  // selected second _index_ parameter (Vox type)
    int tupleIndex = 0;

    IndexNode(AstNodePtr o,
          AstNodePtr i,
          int srcLine = 0,
          int srcCol = 0,
          std::string srcFile = "",
          std::string srcText = "",
          int idxCol = 0,
          int idxLen = 0)
    : object(std::move(o)),
      index(std::move(i)),
      line(srcLine),
      col(srcCol),
      traceFile(std::move(srcFile)),
      traceSource(std::move(srcText)),
      indexCol(idxCol),
      indexLen(idxLen) {}

    std::string toString() const override {
        return object->toString() + "["
             + index->toString() + "]";
    }

    std::string toC() const override {
        if (isTupleIndex) {
            return "std::get<" + std::to_string(tupleIndex) + ">("
                + object->toC() + ")";
        }

        // Custom class setter: generate an assignment proxy that calls
        // `_index_(index, value)`. Built-in lists/dicts still return a slot ref.
        if (isAssignmentTarget && magicIndexSetter) {
            return "vox::vox_index_magic_assign<"
                + mapTypeToC(magicIndexParamType) + ", "
                + mapTypeToC(magicIndexValueType) + ">("
                + object->toC() + ", " + index->toC() + ")";
        }
        if (!isAssignmentTarget && !magicIndexParamType.empty()) {
            return "vox::vox_index_cast<" + mapTypeToC(magicIndexParamType) + ">("
                + object->toC() + ", " + index->toC() + ")";
        }

        //  vox_index vox_index_assign
        const std::string accessFunction =
            isAssignmentTarget
                ? "vox::vox_index_assign"
                : "vox::vox_index";

        return accessFunction + "("
            + object->toC()
            + ", "
            + index->toC()
            + ")";
    }

    bool needsStringInclude() const override {
        return object->needsStringInclude()
            || index->needsStringInclude();
    }
};

inline std::string vox_accessor_get_expr(const AstNodePtr& target) {
    if (auto v = std::dynamic_pointer_cast<VariableNode>(target)) {
        if (v->accessor && !v->accessorRaw && v->accessor->readBody) {
            if (v->accessorIsField)
                return std::string(v->accessorIsStatic ? (v->accessorOwnerClass + "::") : "this->")
                     + "vox_acc_get_" + vox_safe_cpp_name(v->name) + "()";
            return "vox_acc_get_" + vox_safe_cpp_name(v->name) + "()";
        }
    } else if (auto m = std::dynamic_pointer_cast<MemberAccessNode>(target)) {
        if (m->accessor && !m->accessorRaw && m->accessor->readBody)
            return m->toCMember("vox_acc_get_" + vox_safe_cpp_name(m->member) + "()");
    }
    return target ? target->toC() : std::string();
}

inline std::string vox_accessor_assign_expr(const AstNodePtr& target, const std::string& rhs) {
    if (auto v = std::dynamic_pointer_cast<VariableNode>(target)) {
        if (v->accessor && !v->accessorRaw && v->accessor->writeBody) {
            if (v->accessorIsField)
                return std::string(v->accessorIsStatic ? (v->accessorOwnerClass + "::") : "this->")
                     + "vox_acc_set_" + vox_safe_cpp_name(v->name) + "(" + rhs + ")";
            return "vox_acc_set_" + vox_safe_cpp_name(v->name) + "(" + rhs + ")";
        }
    } else if (auto m = std::dynamic_pointer_cast<MemberAccessNode>(target)) {
        if (m->accessor && !m->accessorRaw && m->accessor->writeBody)
            return m->toCMember("vox_acc_set_" + vox_safe_cpp_name(m->member) + "(" + rhs + ")");
    }
    return (target ? target->toC() : std::string()) + " = " + rhs;
}

inline bool vox_accessor_path_custom(const AstNodePtr& target) {
    if (auto v = std::dynamic_pointer_cast<VariableNode>(target)) {
        if (v->accessor && !v->accessorRaw && (v->accessor->readBody || v->accessor->writeBody)) return true;
    } else if (auto m = std::dynamic_pointer_cast<MemberAccessNode>(target)) {
        if (m->accessor && !m->accessorRaw && (m->accessor->readBody || m->accessor->writeBody)) return true;
    }
    return false;
}

// =====================  =====================
struct AssignPair {
    AstNodePtr target;
    std::string op = "=";         // "=" / "+=" / "-="
    AstNodePtr value;
    int line = 0;
};

class AssignExprNode : public AstNode {
public:
    std::vector<AssignPair> assigns;
    AstNodePtr finalExpr;

    AssignExprNode(std::vector<AssignPair> a, AstNodePtr f)
        : assigns(std::move(a)), finalExpr(std::move(f)) {}

    std::string toString() const override {
        std::string r = "AssignExpr(";
        for (std::size_t i = 0; i < assigns.size(); ++i){
            if (i > 0) r += " ; ";
            r += assigns[i].target->toString() + " = " + assigns[i].value->toString();
        }
        r += " ; " + (finalExpr ? finalExpr->toString() : std::string()) + ")";
        return r;
    }

    std::string toC() const override {
        if (assigns.empty()){
            return finalExpr ? finalExpr->toC() : "0";
        }
        std::string r = "(";
        bool first = true;
        for (const auto& p : assigns){
            if (!first) r += ", ";
            first = false;
            const std::string rawTarget = p.target->toC();
            const bool custom = vox_accessor_path_custom(p.target);
            if (!custom) {
                r += "(" + rawTarget + " " + p.op + " " + p.value->toC() + ")";
            } else if (p.op == "=") {
                std::string set = vox_accessor_assign_expr(p.target, "_vox_acc_v");
                r += "([&]() { auto _vox_acc_v = " + p.value->toC() + "; " + set + "; return _vox_acc_v; }())";
            } else {
                std::string baseOp = (!p.op.empty() && p.op.back() == '=') ? p.op.substr(0, p.op.size() - 1) : p.op;
                std::string get = vox_accessor_get_expr(p.target);
                std::string set = vox_accessor_assign_expr(p.target, "_vox_acc_n");
                r += "([&]() { auto _vox_acc_o = " + get + "; auto _vox_acc_n = _vox_acc_o " + baseOp + " " + p.value->toC() + "; " + set + "; return _vox_acc_n; }())";
            }
        }
        if (finalExpr){
            if (!first) r += ", ";
            r += finalExpr->toC();
        }
        r += ")";
        return r;
    }

    bool needsStringInclude() const override {
        for (const auto& p : assigns){
            if (p.target->needsStringInclude()) return true;
            if (p.value && p.value->needsStringInclude()) return true;
        }
        return finalExpr ? finalExpr->needsStringInclude() : false;
    }
};

class UnaryNode : public AstNode {
public:
    TokenType op;
    AstNodePtr operand;
    int line = 0;
    bool useAnyOps = false;

    UnaryNode(TokenType o, AstNodePtr e, int srcLine = 0)
        : op(o), operand(std::move(e)), line(srcLine) {}

    std::string toString() const override {
        return "Unary(" + tokenTypeName(op) + " " + operand->toString() + ")";
    }

    std::string toC() const override {
        if (op == TokenType::Sub)  return "vox::vox_neg(" + operand->toC() + ")";
        if (op == TokenType::Bang) return "vox::vox_not(" + operand->toC() + ")";

        std::string opStr;
        switch (op){
        case TokenType::Tilde: opStr = "~"; break;
        case TokenType::Plus:  opStr = "+"; break;
        default:               opStr = "?"; break;
        }
        return "(" + opStr + operand->toC() + ")";
    }

    bool needsStringInclude() const override {
        return operand ? operand->needsStringInclude() : false;
    }
};

//   / i++ / i--
class PostIncrementNode : public AstNode {
public:
    AstNodePtr target;      // /
    bool isDecrement;       // false = ++true = --
    int line = 0;
    int col = 0;
    // Non-empty when this is a class ++/-- lowered to
    // `old = target; target = target +/- Class(1); return old`.
    std::string classIncrementType;

    PostIncrementNode(AstNodePtr t, bool dec, int srcLine = 0)
        : target(std::move(t)), isDecrement(dec), line(srcLine) {}

    std::string toString() const override {
        return std::string("Post") + (isDecrement ? "Dec(" : "Inc(")
             + (target ? target->toString() : "") + ")";
    }

    std::string toC() const override {
        if (vox_accessor_path_custom(target)) {
            std::string get = vox_accessor_get_expr(target);
            std::string newVal = "_vox_acc_old " + std::string(isDecrement ? "-" : "+") + " 1";
            std::string set = vox_accessor_assign_expr(target, newVal);
            return "([&]() { auto _vox_acc_old = " + get + "; " + set + "; return _vox_acc_old; }())";
        }
        if (!classIncrementType.empty()) {
            std::string lhs = target ? target->toC() : std::string();
            const std::string ctype = mapTypeToC(classIncrementType);
            const std::string op = isDecrement ? "-" : "+";
            const std::string oldName = "_vox_class_inc_old_" + std::to_string(line);
            return "([&]() { auto " + oldName + " = " + lhs + "; " +
                   lhs + " = " + lhs + " " + op + " " + ctype + "(1); " +
                   "return " + oldName + "; }())";
        }
        // C++  ++ / -- 
        return "(" + (target ? target->toC() : "") + (isDecrement ? "--" : "++") + ")";
    }

    bool needsStringInclude() const override {
        return target ? target->needsStringInclude() : false;
    }
};

class CallNode : public AstNode {
public:
    AstNodePtr callee;
    std::vector<AstNodePtr> args;
    std::vector<std::string> templateArgs;
    std::vector<bool> byRefArgs;
    int line = 0;
    int col = 0;
    bool userInvoke = false;   //  _call_
    bool expandSingleListAsVariadic = false;   //   List  variadic
    bool isSignalCall = false;   //  e(args)  e.emit(args)
    bool isInstanceSignalCall = false;   // character.e()  character.e.emit()
    std::vector<bool> autoBoxArgs;       //   make_shared
    bool resolvedParams = false;   //  
    bool isAppendCall = false;       //    
    std::string appendOwnerClass;    //  
    std::string appendMethodName;    //  
    // Per argument slot: non-empty when an `any` lvalue is passed to a
    // concrete `ref T` parameter. Codegen converts it to a T temporary and
    // writes the temp back into the Any after the call.
    std::vector<std::string> anyRefConvertTypes;
    bool isClosureCall = false;      //  
    bool isTupleSizeCall = false; //   tuple.size()

    CallNode(AstNodePtr c, std::vector<AstNodePtr> a, int srcLine = 0, int srcCol = 0,
             std::vector<std::string> tArgs = {})
        : callee(std::move(c)), args(std::move(a)),
          templateArgs(std::move(tArgs)), line(srcLine), col(srcCol), 
          autoBoxArgs(a.size(), false), resolvedParams(false) {}

    std::string toString() const override {
        std::string r = "Call(" + callee->toString();
        for (std::size_t i = 0; i < args.size(); ++i){
            r += (i == 0 ? "(" : ", ");
            r += args[i]->toString();
        }
        r += ")";
        return r;
    }

    std::string toC() const override {
        //   tuple.size()
        if (isTupleSizeCall) {
            if (auto m = std::dynamic_pointer_cast<MemberAccessNode>(callee)) {
                return "vox::vox_tuple_size(" + m->object->toC() + ")";
            }
        }
        //     Player_heal(other, args...)
        if (isAppendCall){
            std::string hostExpr;
            if (auto m = std::dynamic_pointer_cast<MemberAccessNode>(callee)){
                hostExpr = m->object->toC();    // self  "other"isAppendSelfplayer  "vox_g_player"
            } else {
                hostExpr = "other";             //  heal() other
            }
            std::string call = appendOwnerClass + "_" + appendMethodName + "(" + hostExpr;
            for (const auto& a : args) call += ", " + a->toC();
            call += ")";
            return call;
        }

        std::string pre;
        std::vector<std::string> realArgs;
        std::string anyRefDecls;

        if (expandSingleListAsVariadic && args.size() == 1){
            if (auto ll = std::dynamic_pointer_cast<ListLiteralNode>(args[0])){
                for (const auto& item : ll->items){
                    realArgs.push_back(item->toC());
                }
            } else {
                realArgs.push_back(args[0]->toC());
            }
        } else {
            for (const auto& a : args){
                realArgs.push_back(a->toC());
            }
        }

        // any -> concrete ref conversion: make a temporary of the parameter
        // type, pass it by reference, and write it back into the Any after the
        // call through an RAII guard (works for void and value-returning calls).
        for (std::size_t i = 0; i < anyRefConvertTypes.size() && i < args.size(); ++i) {
            if (anyRefConvertTypes[i].empty()) continue;
            if (i >= realArgs.size()) continue;
            const std::string ctype = mapTypeToC(anyRefConvertTypes[i]);
            const std::string tag = std::to_string(line) + "_" + std::to_string(i);
            const std::string tmp = "__vox_anyref_" + tag;
            const std::string guard = "__vox_anyref_guard_" + tag;
            anyRefDecls += "    " + ctype + " " + tmp + " = vox::vox_from_any<" + ctype + ">(" + realArgs[i] + ");\n";
            anyRefDecls += "    vox::VoxAnyRefGuard<" + ctype + "> " + guard + "{" + tmp + ", " + realArgs[i] + "};\n";
            realArgs[i] = tmp;
        }

        std::string call;

        std::string calleeStr = callee->toC();

        // vox_task_run 
        // C++  Task<T>  T
        // 
        if (calleeStr == "vox_task_run" && templateArgs.empty()){
            const auto& currentParams = vox_codegen_current_template_params();

            for (const auto& param : currentParams){
                if (!param.empty()){
                    calleeStr += "<" + param + ">";
                    break;
                }
            }
        }

        if (!templateArgs.empty()){
            //  = Parser 
            bool allEmpty = true;
            for (const auto& ta : templateArgs) {
                if (!ta.empty()) { allEmpty = false; break; }
            }
            if (!allEmpty) {
                calleeStr += "<";
                bool first = true;
                for (std::size_t i = 0; i < templateArgs.size(); ++i){
                    if (templateArgs[i].empty()) continue;   //  
                    if (!first) calleeStr += ", ";
                    first = false;
                    calleeStr += mapTypeToC(templateArgs[i]);
                }
                calleeStr += ">";
            }
            // allEmpty   <...> C++  lambda  return  T
        }

        if (userInvoke){
            call = "vox::vox_invoke(" + calleeStr;
            for (const auto& a : realArgs) call += ", " + a;
            call += ")";
        } else if (isClosureCall) {
            //  
            call = "(" + calleeStr + " ? (" + calleeStr + "(";
            for (std::size_t i = 0; i < realArgs.size(); ++i){
                if (i > 0) call += ", ";
                call += realArgs[i];
            }
            call += ")) : (void)0)";
        } else {
            call = calleeStr + "(";
            for (std::size_t i = 0; i < realArgs.size(); ++i){
                if (i > 0) call += ", ";
                call += realArgs[i];
            }
            call += ")";
        }

        if (isInstanceSignalCall){
            call = calleeStr + ".emit(";
            for (std::size_t i = 0; i < realArgs.size(); ++i){
                if (i > 0) call += ", ";
                call += realArgs[i];
            }
            call += ")";
        }

        if (!anyRefDecls.empty()) {
            std::string body = anyRefDecls;
            if (!pre.empty()) body += "    " + pre;
            body += "    return (" + call + ");\n";
            return "([&]() -> decltype(auto) {\n" + body + "}())";
        }
        if (pre.empty()) return call;
        return "{ " + pre + call + "; }";
    }

    bool needsStringInclude() const override {
        if (callee->needsStringInclude()) return true;
        for (const auto& a : args){
            if (auto r = std::dynamic_pointer_cast<RefArgNode>(a)){
                if (r->target && r->target->needsStringInclude()) return true;
            } else if (a->needsStringInclude()) return true;
        }
        return false;
    }
};

class TupleNode : public AstNode {
public:
    std::vector<AstNodePtr> items;
    explicit TupleNode(std::vector<AstNodePtr> i) : items(std::move(i)) {}
    std::string toString() const override {
        std::string r = "(";
        for (std::size_t i = 0; i < items.size(); ++i){
            if (i > 0) r += ", ";
            r += items[i]->toString();
        }
        r += ")";
        return r;
    }
    std::string toC() const override {
        std::string r = "std::make_tuple(";
        for (std::size_t i = 0; i < items.size(); ++i){
            if (i > 0) r += ", ";
            r += items[i]->toC();
        }
        r += ")";
        return r;
    }
    bool needsStringInclude() const override {
        for (const auto& it : items) if (it->needsStringInclude()) return true;
        return false;
    }
};


// =====================  =====================

class TypeofNode : public AstNode {
public:
    AstNodePtr expr;

    explicit TypeofNode(AstNodePtr e) : expr(std::move(e)) {}

    std::string toString() const override {
        return "Typeof(" + expr->toString() + ")";
    }

    std::string toC() const override {
        if (std::dynamic_pointer_cast<TupleNode>(expr)) {
            return "\"tuple\"";
        }
        //   expr  :: vox_mod_Code_edit::Range
        //    typeof """"  
        if (auto v = std::dynamic_pointer_cast<VariableNode>(expr)){
            const std::string& nm = v->name;
            if (nm.find("::") != std::string::npos){
                std::string last = nm;
                auto pos = last.rfind("::");
                if (pos != std::string::npos) last = last.substr(pos + 2);
                return "\"" + last + "\"";
            }
        }
        return "vox::vox_typeof(" + expr->toC() + ")";
    }

    bool needsStringInclude() const override { return true; }
};

class HasAttrNode : public AstNode {
public:
    AstNodePtr object;
    AstNodePtr attrExpr;   // runtime string expression (previously a literal-only compile-time check)
    int line = 0;
    int col = 0;

    HasAttrNode(AstNodePtr obj, AstNodePtr attrN, int srcLine = 0, int srcCol = 0)
        : object(std::move(obj)), attrExpr(std::move(attrN)) {
        line = srcLine;
        col = srcCol;
    }

    std::string toString() const override {
        return "HasAttr(" + (object ? object->toString() : "")
             + ", " + (attrExpr ? attrExpr->toString() : "") + ")";
    }
    std::string toC() const override {
        std::string objC = object ? object->toC() : "vox::Any()";
        std::string attrC = attrExpr ? attrExpr->toC() : "\"\"";
        return "vox::vox_has_attr_value(" + objC + ", vox::vox_str(" + attrC + "))";
    }
    bool needsStringInclude() const override {
        return true;
    }
};

class IsNode : public AstNode {
public:
    AstNodePtr expr;
    std::string targetType;
    int line = 0;
    int col = 0;

    IsNode(AstNodePtr e, std::string t, int srcLine = 0, int srcCol = 0)
        : expr(std::move(e)), targetType(std::move(t)),
          line(srcLine), col(srcCol) {}

    std::string toString() const override {
        return "Is(" + expr->toString() + ", " + targetType + ")";
    }
    std::string toC() const override {
        //  ""  C++  const char[1]
        std::string exprC = expr ? expr->toC() : "vox::Any()";
        if (std::dynamic_pointer_cast<StringNode>(expr)){
            exprC = "vox::String(" + exprC + ")";
        }

        //   tag
        //    List<int>           "List<int>"
        //    int[]               "List<int>"
        //    Dict<string, int>   "Dict<string, int>"
        //    vox_mod_x::Rect     "Rect"
        std::string tag = voxTagOfTypeName(targetType);
        return "vox::vox_is_type_ex(" + exprC + ", \"" + tag + "\")";
    }
    bool needsStringInclude() const override { return true; }
};

struct EnumMember {
    std::string name;
    int value;
    bool hasExplicitValue;
};

class EnumNode : public AstNode {
public:
    std::string name;
    std::vector<EnumMember> members;

    EnumNode(std::string n, std::vector<EnumMember> m)
        : name(std::move(n)), members(std::move(m)) {}

    std::vector<std::string> publicExportedNames() const override {
        return {name};
    }

    std::string toString() const override {
        std::string r = "Enum(" + name + "){";
        for (std::size_t i = 0; i < members.size(); ++i){
            if (i > 0) r += ", ";
            r += members[i].name + "=" + std::to_string(members[i].value);
        }
        r += "}";
        return r;
    }

    std::string forwardDecl() const override {
        // C++ 
        return "enum class " + name + " : int;";
    }

    std::string toC() const override {
        std::string r = "enum class " + name + " : int {\n";
        for (std::size_t i = 0; i < members.size(); ++i){
            r += "    " + members[i].name;
            //  = N C++ 
            if (members[i].hasExplicitValue){
                r += " = " + std::to_string(members[i].value);
            }
            r += ",\n";
        }
        r += "};\n";

        //  + 
        r += "inline vox::String vox_type_name_of(const " + name + "&) { return \"" + name + "\"; }\n";
        r += "inline vox::String vox_to_string(const " + name + "& v) {\n";
        r += "    switch (v) {\n";
        for (const auto& m : members){
            r += "    case " + name + "::" + m.name + ": return \"" + m.name + "\";\n";
        }
        r += "    default: return \"?\";\n";
        r += "    }\n";
        r += "}\n";

        return r;
    }

    bool needsStringInclude() const override { return true; }
    bool isTopLevelDefinition() const override { return true; }
};

class NewNode : public AstNode {
public:
    std::string className;
    std::vector<AstNodePtr> args;
    int line = 0;
    int col = 0;
    int len = 0;
    bool isMakeShared = false;

    NewNode(std::string cls, std::vector<AstNodePtr> a, int srcLine = 0, int srcCol = 0, int srcLen = 0)
        : className(std::move(cls)), args(std::move(a)), line(srcLine), col(srcCol), len(srcLen) {}

    std::string toString() const override {
        std::string r = "New(" + className + "(";
        for (std::size_t i = 0; i < args.size(); ++i){
            if (i > 0) r += ", ";
            r += args[i]->toString();
        }
        r += "))";
        return r;
    }
    std::string toC() const override {
        //  abstract / interface /   make_shared
        bool makeShared = isMakeShared;
        if (!makeShared) {
            std::string shortCls = className;
            auto ltPos = shortCls.find('<');
            if (ltPos != std::string::npos) shortCls = shortCls.substr(0, ltPos);
            if (vox_is_shared_owned(shortCls)) {   //   / 
                makeShared = true;
            }
        }
        std::string shortCls = className;
        auto ltPos = shortCls.find('<');
        if (ltPos != std::string::npos) shortCls = shortCls.substr(0, ltPos);
        auto nsPos = shortCls.rfind("::");
        if (nsPos != std::string::npos) shortCls = shortCls.substr(nsPos + 2);
        const bool deferredInit = makeShared &&
            vox_shared_deferred_init_types().count(shortCls) > 0;
        std::string r;
        if (deferredInit) {
            // Create the owning shared_ptr first, then run Vox _init_.  This
            // makes self refer to the real owner in _init_ (bullets.add(self)),
            // instead of a temporary non-owning alias.
            r += "([&]() -> std::shared_ptr<" + className + "> { auto _vox_obj = std::make_shared<" + className + ">(vox::NoInit()); _vox_obj->_init_(";
            for (std::size_t i = 0; i < args.size(); ++i){
                if (i > 0) r += ", ";
                r += args[i]->toC();
            }
            r += "); return _vox_obj; }())";
            return r;
        }
        if (makeShared) r += "std::make_shared<" + className + ">(";
        else            r += mapTypeToC(className) + "(";
        for (std::size_t i = 0; i < args.size(); ++i){
            if (i > 0) r += ", ";
            r += args[i]->toC();
        }
        r += ")";
        return r;
    }
};

class UnwrapNode : public AstNode {
public:
    AstNodePtr expr;
    int line = 0;
    int col = 0;
    int len = 1;

    explicit UnwrapNode(AstNodePtr e, int srcLine = 0, int srcCol = 0, int srcLen = 1)
        : expr(std::move(e)), line(srcLine), col(srcCol), len(srcLen) {}

    std::string toString() const override { return "Unwrap(" + expr->toString() + ")"; }

    std::string toC() const override {
        // null 0
        return "vox::vox_opt_get(" + expr->toC() + ")";
    }

    bool needsStringInclude() const override { return expr && expr->needsStringInclude(); }
};

class CastNode : public AstNode {
public:
    std::string targetType;
    AstNodePtr expr;
    AstNodePtr extraArg;
    int line = 0;
    int col = 0;
    int len = 0;
    bool isTupleToList = false;

    CastNode(std::string t, AstNodePtr e, AstNodePtr extra = nullptr, int srcLine = 0, int srcCol = 0, int srcLen = 0)
        : targetType(std::move(t)), expr(std::move(e)),
          extraArg(std::move(extra)), line(srcLine), col(srcCol), len(srcLen) {}

    std::string toString() const override {
        return "Cast(" + targetType + ", " + expr->toString()
             + (extraArg ? ", " + extraArg->toString() : "") + ")";
    }

    std::string toC() const override {
        //  tuple  List
        if (isTupleToList) {
            return "vox::vox_cast_tuple_to_list<" + mapTypeToC(targetType) + ">(" + expr->toC() + ")";
        }

        //  List<int>() / Dict<K,V>() / ()
        if (!expr) {
            return mapTypeToC(targetType) + "()";
        }

        // string(count, char) 
        if (targetType == "string" && extraArg){
            return "vox::String(" + expr->toC() + ", " + extraArg->toC() + ")";
        }

        //  tuple  std::tuple<int>(10)
        if (targetType.rfind("tuple<", 0) == 0) {
            return mapTypeToC(targetType) + "(" + expr->toC() + ")";
        }

        //   std::optional static_cast  {} 
        if (!targetType.empty() && targetType.back() == '?') {
            if (std::dynamic_pointer_cast<NullNode>(expr)) {
                return mapTypeToC(targetType) + "{}";  //  std::optional<int>{}
            }
            return mapTypeToC(targetType) + "(" + expr->toC() + ")";
        }

        //  _list_ / _finalList_ / _dict_ / _finalDict_
        if (targetType.rfind("List<", 0) == 0) {
            return "vox::vox_cast_list<" + mapTypeToC(targetType) + ">(" + expr->toC() + ")";
        }
        if (targetType.rfind("FinalList<", 0) == 0) {
            return "vox::vox_cast_final_list<" + mapTypeToC(targetType) + ">(" + expr->toC() + ")";
        }
        if (targetType.rfind("Dict<", 0) == 0) {
            return "vox::vox_cast_dict<" + mapTypeToC(targetType) + ">(" + expr->toC() + ")";
        }
        if (targetType.rfind("FinalDict<", 0) == 0) {
            return "vox::vox_cast_final_dict<" + mapTypeToC(targetType) + ">(" + expr->toC() + ")";
        }

        if (targetType == "string") return "vox::vox_str(" + expr->toC() + ")";
        if (targetType == "int")    return "vox::vox_cast_int(" + expr->toC() + ")";
        if (targetType == "int64")  return "vox::vox_cast_int64(" + expr->toC() + ")";
        if (targetType == "int8")   return "static_cast<int8_t>(vox::vox_cast_int(" + expr->toC() + "))";
        if (targetType == "int16")  return "static_cast<int16_t>(vox::vox_cast_int(" + expr->toC() + "))";
        if (targetType == "int32")  return "static_cast<int32_t>(vox::vox_cast_int(" + expr->toC() + "))";
        if (targetType == "uint8")  return "static_cast<uint8_t>(vox::vox_cast_int(" + expr->toC() + "))";
        if (targetType == "uint16") return "static_cast<uint16_t>(vox::vox_cast_int(" + expr->toC() + "))";
        if (targetType == "uint32") return "static_cast<uint32_t>(vox::vox_cast_int(" + expr->toC() + "))";
        if (targetType == "uint64") return "static_cast<uint64_t>(vox::vox_cast_int64(" + expr->toC() + "))";
        if (targetType == "bool")   return "vox::vox_cast_bool(" + expr->toC() + ")";
        //    
        //   (char)"ab"     'a'
        //   (char)""       '\0'
        if (targetType == "char"){
            if (auto sn = std::dynamic_pointer_cast<StringNode>(expr)){
                if (sn->value.empty()) return "'\\0'";
                return CharNode(sn->value[0]).toC();   //  CharNode 
            }
            return "vox::vox_cast_char(" + expr->toC() + ")";
        }
        if (targetType == "float")  return "vox::vox_cast_float(" + expr->toC() + ")";
        if (targetType == "double") return "vox::vox_cast_double(" + expr->toC() + ")";

        return "static_cast<" + mapTypeToC(targetType) + ">(" + expr->toC() + ")";
    }

    bool needsStringInclude() const override {
        if (expr && expr->needsStringInclude()) return true;
        if (extraArg && extraArg->needsStringInclude()) return true;
        return false;
    }
};

class ExpressionStatementNode : public AstNode {
public:
    AstNodePtr expr;
    bool hasTrace = false;
    std::string traceFile;
    std::string traceSrcLine;
    int traceLine = 0;
    int traceColStart = 0;
    int traceColLen = 0;

    explicit ExpressionStatementNode(AstNodePtr e) : expr(std::move(e)) {}

    std::string toString() const override {
        return "Expr(" + (expr ? expr->toString() : "") + ")";
    }

    std::string toC() const override {
        if (!expr) return ";";
        std::string code = expr->toC();
        if (!code.empty() && code.back() == ';'){
            // 
            if (!hasTrace) return code;
        }
        if (hasTrace){
            std::string call = code;
            if (!call.empty() && call.back() == ';') call.pop_back();
            return "{ vox::FrameGuard _vfg(\""
                + escapeCString(traceFile) + "\", "
                + std::to_string(traceLine) + ", \""
                + escapeCString(traceSrcLine) + "\", "
                + std::to_string(traceColStart) + ", "
                + std::to_string(traceColLen) + ", -1, 0, "
                + vox_codegen_function_literal() + "); "
                + call + "; }";
            }
        return code + ";";
    }
        
    bool needsStringInclude() const override {
        return expr ? expr->needsStringInclude() : false;
    }
};
    
struct Attribute {
    std::string name;                        // "test"
    std::vector<AstNodePtr> args;            // {NumberNode(10)}
    int line = 0;
};

class BinaryNode : public AstNode {
    public:
    AstNodePtr left;
    TokenType op;
    AstNodePtr right;
    int line = 0;
    int col = 0;  //  
    bool useAnyOps = false;   //   any   vox_any_* 
    bool isStringConcat = false;   //  Parser 
    
    BinaryNode(AstNodePtr argLeft, TokenType argOp, AstNodePtr argRight,
               int srcLine = 0, int srcCol = 0)
        : left(std::move(argLeft)), op(argOp), right(std::move(argRight)),
        line(srcLine), col(srcCol) {}
        
    std::string toString() const override {
        return "(" + left->toString() + " " + tokenTypeName(op) + " " + right->toString() + ")";
    }
    std::string toC() const override {
        if (op == TokenType::KwIn) {
            return "vox::vox_in(" + left->toC() + ", " + right->toC() + ")";
        }
        //  == null 
        if (op == TokenType::EqualEqual && std::dynamic_pointer_cast<NullNode>(right)) {
            return "vox::vox_is_null(" + left->toC() + ")";
        }
        if (op == TokenType::NotEqual && std::dynamic_pointer_cast<NullNode>(right)) {
            return "(!vox::vox_is_null(" + left->toC() + "))";
        }
        if (op == TokenType::EqualEqual && std::dynamic_pointer_cast<NullNode>(left)) {
            return "vox::vox_is_null(" + right->toC() + ")";
        }
        if (op == TokenType::NotEqual && std::dynamic_pointer_cast<NullNode>(left)) {
            return "(!vox::vox_is_null(" + right->toC() + "))";
        }
        // ----  ----
        if (op == TokenType::Div){
            return "vox::vox_div(" + left->toC() + ", " + right->toC() + ")";
        }
        if (op == TokenType::Mod){
            return "vox::vox_mod(" + left->toC() + ", " + right->toC() + ")";
        }

        //  Any 
        if (useAnyOps){
            std::string fn;
            switch (op){
            case TokenType::Plus:  fn = "vox::vox_any_add"; break;
            case TokenType::Sub:   fn = "vox::vox_any_sub"; break;
            case TokenType::Mul:   fn = "vox::vox_any_mul"; break;
            case TokenType::Div:   fn = "vox::vox_any_div"; break;
            case TokenType::Mod:   fn = "vox::vox_any_mod"; break;
            default: break;
            }
            if (!fn.empty()){
                return fn + "(" + left->toC() + ", " + right->toC() + ")";
            }
        }
        // ----  vox::String ----
        if (op == TokenType::Plus){
            bool lStr = std::dynamic_pointer_cast<StringNode>(left)  != nullptr;
            bool rStr = std::dynamic_pointer_cast<StringNode>(right) != nullptr;
            std::string l = left->toC();
            std::string r = right->toC();
            if (lStr && rStr){
                return "vox::String(" + l + ") + " + r;
            }
            if (lStr){
                //   vox_str() C++  Rect  operator bool
                return "vox::String(" + l + ") + vox::vox_str(" + r + ")";
            }
            if (rStr){
                return "vox::vox_str(" + l + ") + vox::String(" + r + ")";
            }
            // ----  vox::String ----
            if (op == TokenType::Plus){
                bool lStr = std::dynamic_pointer_cast<StringNode>(left)  != nullptr;
                bool rStr = std::dynamic_pointer_cast<StringNode>(right) != nullptr;
                std::string l = left->toC();
                std::string r = right->toC();
                if (lStr && rStr){
                    return "vox::String(" + l + ") + " + r;
                }
                if (lStr){
                    //   vox_str() C++  Rect  operator bool
                    return "vox::String(" + l + ") + vox::vox_str(" + r + ")";
                }
                if (rStr){
                    return "vox::vox_str(" + l + ") + vox::String(" + r + ")";
                }
                //   Parser ""
                //    vox_str String + int 
                if (isStringConcat){
                    return "vox::vox_str(" + l + ") + vox::vox_str(" + r + ")";
                }
            }
        }
        //  && / ||  vox_truthy  optional / Any /  _bool_
        if (op == TokenType::AmpAmp){
            return "(vox::vox_truthy(" + left->toC() + ") && "
                 + "vox::vox_truthy(" + right->toC() + "))";
        }
        if (op == TokenType::PipePipe){
            return "(vox::vox_truthy(" + left->toC() + ") || "
                 + "vox::vox_truthy(" + right->toC() + "))";
        }

        std::string opStr;
        switch (op){
        case TokenType::Plus:         opStr = "+";  break;
        case TokenType::Sub:          opStr = "-";  break;
        case TokenType::Mul:          opStr = "*";  break;
        case TokenType::Div:          opStr = "/";  break;
        case TokenType::Mod:          opStr = "%";  break; 
        case TokenType::Less:         opStr = "<";  break;
        case TokenType::Greater:      opStr = ">";  break;
        case TokenType::LessEqual:    opStr = "<="; break;
        case TokenType::GreaterEqual: opStr = ">="; break;
        case TokenType::EqualEqual:   opStr = "=="; break;
        case TokenType::NotEqual:     opStr = "!="; break;
        case TokenType::Shl:          opStr = "<<"; break;
        case TokenType::Shr:          opStr = ">>"; break;
        case TokenType::Amp:          opStr = "&";  break;
        case TokenType::Pipe:         opStr = "|";  break;
        case TokenType::Caret:        opStr = "^";  break;
        case TokenType::AmpAmp:       opStr = "&&"; break;
        case TokenType::PipePipe:     opStr = "||"; break;
        default:                      opStr = "?";  break;
        }
        return "(" + left->toC() + " " + opStr + " " + right->toC() + ")";
    }
};

class DictLiteralNode : public AstNode {
public:
    std::vector<AstNodePtr> keys;
    std::vector<AstNodePtr> values;
    std::string targetType;   //  

    std::vector<int> keyLines;
    std::vector<int> keyCols;
    std::vector<int> keyLens;
    std::vector<int> valueLines;
    std::vector<int> valueCols;
    std::vector<int> valueLens;

    DictLiteralNode(std::vector<AstNodePtr> k, std::vector<AstNodePtr> v)
        : keys(std::move(k)), values(std::move(v)) {}

    //   toString
    std::string toString() const override {
        std::string r = "{";
        for (std::size_t i = 0; i < keys.size(); ++i){
            if (i > 0) r += ", ";
            r += keys[i]->toString() + " : " + values[i]->toString();
        }
        r += "}";
        return r;
    }

    std::string toC() const override {
        //    C++ 
        if (keys.empty() && values.empty()) {
            return "{}";
        }

        //   targetType Dict / FinalDict
        std::string container = "vox::Dict";
        std::string ktVox = "vox::Any", vtVox = "vox::Any";

        if (!targetType.empty() && targetType.back() == '>') {
            std::string innerVox;
            if (targetType.compare(0, 10, "FinalDict<") == 0) {
                container = "vox::FinalDict";
                innerVox = targetType.substr(10, targetType.size() - 11);
            } else if (targetType.compare(0, 5, "Dict<") == 0) {
                container = "vox::Dict";
                innerVox = targetType.substr(5, targetType.size() - 6);
            }

            if (!innerVox.empty()) {
                // 
                std::vector<std::string> parts;
                int depth = 0;
                std::size_t start = 0;
                for (std::size_t i = 0; i < innerVox.size(); ++i) {
                    char c = innerVox[i];
                    if (c == '<' || c == '(') depth++;
                    else if (c == '>' || c == ')') depth--;
                    else if (c == ',' && depth == 0) {
                        parts.push_back(innerVox.substr(start, i - start));
                        start = i + 1;
                    }
                }
                parts.push_back(innerVox.substr(start));
                for (auto& p : parts) {
                    while (!p.empty() && p.front() == ' ') p.erase(p.begin());
                    while (!p.empty() && p.back()  == ' ') p.pop_back();
                }
                if (parts.size() >= 2) {
                    if (!parts[0].empty()) ktVox = parts[0];
                    if (!parts[1].empty()) vtVox = parts[1];
                }
            }
        }

        std::string kt = mapTypeToC(ktVox);
        std::string vt = mapTypeToC(vtVox);

        //   Value  shared_ptr add 
        if (vt.rfind("std::shared_ptr<", 0) == 0) {
            std::string r = "([]() { " + container + "<" + kt + ", " + vt + "> _vox_d;";
            for (std::size_t i = 0; i < keys.size() && i < values.size(); ++i) {
                r += " _vox_d.add(" + (keys[i] ? keys[i]->toC() : "vox::Any()") + ", "
                                    + (values[i] ? values[i]->toC() : "vox::Any()") + ");";
            }
            r += " return _vox_d; })()";
            return r;
        }

        // initializer_list 
        std::string r = container + "<" + kt + ", " + vt + ">{";
        for (std::size_t i = 0; i < keys.size() && i < values.size(); ++i) {
            if (i > 0) r += ", ";

            std::string keyC = keys[i] ? keys[i]->toC() : "vox::Any()";
            if (std::dynamic_pointer_cast<StringNode>(keys[i]) &&
                kt == "vox::String"){
                keyC = "vox::String(" + keyC + ")";
            }

            r += "{"
                + keyC
                + ", "
                + (values[i] ? values[i]->toC() : "vox::Any()")
                + "}";
        }
        r += "}";
        return r;
    }

    bool needsStringInclude() const override {
        for (const auto& k : keys) if (k->needsStringInclude()) return true;
        for (const auto& v : values) if (v->needsStringInclude()) return true;
        return false;
    }
};

class VariableDeclNode : public AstNode {
public:
    std::string typeName;
    std::vector<std::string> names;
    std::vector<AstNodePtr> values;
    std::vector<std::shared_ptr<VarAccessSpec>> accessors;
    bool isConst;
    bool isPrivate = false;
    bool isGlobal = false;      //  
    bool isTopLevelApp = false; // ??::vox_g_
    bool isHeapCaptured = false;   //   ref lambda 
    bool isReactive = false;    //  
    int line = 0;
    int col = 0;
    std::string sourceFile;     //  .v  guard 
    std::string sourceLine;     // 
    int initCol = 0;            // 
    int initLen = 0;


    VariableDeclNode(std::string argType,
                     std::vector<std::string> argNames,
                     std::vector<AstNodePtr> argValues,
                     bool argIsConst = false, 
                     int srcLine = 0, int srcCol = 0)
        : typeName(std::move(argType)),
          names(std::move(argNames)),
          values(std::move(argValues)),
          isConst(argIsConst), 
          line(srcLine), col(srcCol) {}

    std::string toCExtern() const override {
        std::string r;
        std::string base = mapTypeToC(typeName);
        for (const auto& n : names){
            // Global storage/uses are emitted as raw "vox_g_" + the Vox name
            // throughout codegen (including main()'s hot-statement globals).
            // Applying vox_safe_cpp_name() here made e.g. a top-level variable
            // named `main` appear as vox_g_vox_user_main in the hot prefix
            // while helpers referenced vox_g_main. Keep extern declarations on
            // the same canonical spelling; the vox_g_ prefix already keeps the
            // result a valid C++ identifier.
            std::string cn = isGlobal ? ("vox_g_" + n) : vox_safe_cpp_name(n);
            r += "extern " + std::string(isConst ? "const " : "") + base + " " + cn + ";\n";
        }
        return r;
    }

    std::vector<std::string> publicExportedNames() const override {
        if (isPrivate) return {};
        return names;
    }
    bool isPrivateTopLevel() const override { return isPrivate; }

    std::string toString() const override {
        std::string result = isConst ? "ConstVariable(Type(" : "Variable(Type(";
        result += typeName + "),";
        if (names.size() == 1){
            result += "Name(" + names[0] + "),Value(";
            result += valueToString(0);
            result += ")";
        } else {
            result += "Names(";
            for (std::size_t i = 0; i < names.size(); ++i){
                if (i > 0) result += ",";
                result += names[i];
            }
            result += "),Values(";
            for (std::size_t i = 0; i < values.size(); ++i){
                if (i > 0) result += ",";
                result += valueToString(i);
            }
            result += ")";
        }
        result += ")";
        return result;
    }

    std::string toC() const override {
        std::string baseType = mapTypeToC(typeName);
        std::string pre;                 
        std::string result;

        //   Reactive 
        if (isReactive) {
            baseType = "vox::Reactive<" + baseType + ">";
        }

        if (isConst) result += "const ";

        //  
        if (isHeapCaptured && !isGlobal){
            result += "std::shared_ptr<" + baseType + ">";
        } else {
            result += baseType;
        }

        for (std::size_t i = 0; i < names.size(); ++i){
            if (i == 0) result += " ";
            else        result += ", ";
            
            if (isGlobal) result += "vox_g_" + vox_safe_cpp_name(names[i]);
            else          result += vox_safe_cpp_name(names[i]);
            
            if (i < values.size() && values[i]){
                if (auto ae = std::dynamic_pointer_cast<AssignExprNode>(values[i])){
                    for (const auto& p : ae->assigns){
                        pre += p.target->toC() + " " + p.op + " "
                            + p.value->toC() + ";\n";
                    }
                    std::string v = ae->finalExpr ? ae->finalExpr->toC() : "0";
                    if (isHeapCaptured && !isGlobal) {
                        result += " = std::make_shared<" + baseType + ">(" + v + ")";
                    } else {
                        result += " = " + v;
                    }
                } else {
                    std::string valC = values[i]->toC();
                    //   FrameGuard
                    //   
                    //    lambda
                    //   namespace  `[&]` 
                    if (vox_codegen_in_function_body() && !isGlobal && !isHeapCaptured) {
                        //  await  lambda co_await 
                        //    `([&]{...}())` 
                        //   "co_await cannot be used in a function with a deduced
                        //   return type" FrameGuard
                        if (valC.find("co_await") == std::string::npos) {
                            valC = vox_codegen_wrap_expr(valC, line);
                        }
                    }
                    // namespace  Vox 
                    //  guard DLL  traceback
                    if (!isHeapCaptured && !isReactive && vox_is_shared_owned(typeName) &&
                        valC != "{}" &&
                        valC.find("vox_global_init") == std::string::npos &&
                        valC.rfind("vox::vox_adapt_new_value<", 0) != 0) {
                        valC = "vox::vox_adapt_new_value<" + baseType + ">(" + valC + ")";
                    }
                    if (!vox_codegen_in_function_body() && valC != "{}" &&
                        valC.find("vox_global_init") == std::string::npos) {
                        std::string guardFile = sourceFile.empty()
                            ? vox_codegen_source_file() : sourceFile;
                        std::string guardLine = sourceLine.empty()
                            ? vox_codegen_source_line(line) : sourceLine;
                        int guardCol = initCol;
                        int guardLen = initLen;
                        if (guardCol <= 0 && !guardLine.empty()) {
                            auto eq = guardLine.find('=');
                            if (eq != std::string::npos) {
                                std::size_t b = eq + 1;
                                while (b < guardLine.size() &&
                                       (guardLine[b] == ' ' || guardLine[b] == '\t')) ++b;
                                std::size_t e = guardLine.size();
                                while (e > b && (guardLine[e - 1] == ';' ||
                                       guardLine[e - 1] == ' ' || guardLine[e - 1] == '\t')) --e;
                                if (e > b) {
                                    guardCol = (int)b;
                                    guardLen = (int)(e - b);
                                }
                            }
                        }
                        if (guardCol <= 0) guardCol = 0;
                        if (guardLen <= 0) guardLen = (int)guardLine.size();
                        valC = "vox::vox_global_init([]() { return (" + valC + "); }, \"" +
                               escapeCString(guardFile) + "\", " +
                               std::to_string(line) + ", " +
                               std::to_string(guardCol) + ", " +
                               std::to_string(guardLen) + ", \"" +
                               escapeCString(guardLine) + "\")";
                    }
                    if (isHeapCaptured && !isGlobal) {
                        result += " = std::make_shared<" + baseType + ">(" + valC + ")";
                    } else {
                        result += " = " + valC;
                    }
                }
            } else if (isHeapCaptured && !isGlobal) {
                result += " = std::make_shared<" + baseType + ">()";
            }
        }
        result += ";";
        std::string helperCode;
        if (!isGlobal) {
            for (std::size_t i = 0; i < names.size(); ++i) {
                if (i >= accessors.size() || !accessors[i]) continue;
                const auto& sp = accessors[i];
                const std::string cname = vox_safe_cpp_name(names[i]);
                if (sp->readBody) {
                    helperCode += "auto vox_acc_get_" + cname + " = [&]() -> "
                                + mapTypeToC(typeName) + " {\n" + sp->readBody->toC() + "};\n";
                }
                if (sp->writeBody) {
                    helperCode += "auto vox_acc_set_" + cname + " = [&]("
                                + mapTypeToC(typeName) + " value) {\n"
                                + sp->writeBody->toC() + "};\n";
                }
            }
        }
        return pre + result + helperCode;
    }
    bool needsStringInclude() const override {
        if (typeName == "string") return true;
        for (const auto& v : values){
            if (v && v->needsStringInclude()) return true;
        }
        return false;
    }

    //  ProgramNode  main 
    bool isTopLevelDefinition() const override { return isGlobal; }

private:
    std::string valueToString(std::size_t index) const {
        if (index >= values.size() || !values[index]) return " ";
        return values[index]->toString();
    }
};

// ============================================================
//   `(Pipe p = new Pipe(...), p)`
//   
//    =  result 
//    lambda
//       ([&]() { Pipe p = ...; return (result); }())
// ============================================================
class DeclExprNode : public AstNode {
public:
    std::vector<std::shared_ptr<VariableDeclNode>> decls;
    AstNodePtr result;
    int line = 0;
    std::string resultType;   // typeCheck 

    DeclExprNode(std::vector<std::shared_ptr<VariableDeclNode>> d,
                 AstNodePtr r, int srcLine = 0)
        : decls(std::move(d)), result(std::move(r)), line(srcLine) {}

    std::string toString() const override {
        std::string r = "DeclExpr(";
        for (std::size_t i = 0; i < decls.size(); ++i){
            if (i > 0) r += "; ";
            if (decls[i]) r += decls[i]->toString();
        }
        r += "; ";
        r += result ? result->toString() : std::string();
        r += ")";
        return r;
    }

    std::string toC() const override {
        // namespace scope const  [&]
        const char* capture = vox_codegen_in_function_body() ? "[&]" : "[]";

        std::string r = "(";
        r += capture;
        r += "() {\n";
        for (const auto& d : decls){
            if (d){ r += d->toC(); r += "\n"; }
        }
        r += "return (";
        r += result ? result->toC() : std::string("{}");
        r += ");\n";
        r += "}())";
        return r;
    }

    bool needsStringInclude() const override {
        for (const auto& d : decls){
            if (d && d->needsStringInclude()) return true;
        }
        return result ? result->needsStringInclude() : false;
    }
};

// ============  ============
struct Constraint {
    std::string className;              // "vox_mod_Code_edit::Range"
    std::vector<AstNodePtr> args;       // [-10, 10]

    std::string toCCheck(const std::string& varName) const {
        //   ()  {}GCC " + "
        //    most vexing parse  (void) 
        std::string r = "(void)" + className + "(" + varName;
        for (const auto& a : args) r += ", " + a->toC();
        r += ");";
        return r;
    }
    bool needsStringInclude() const {
        for (const auto& a : args) if (a && a->needsStringInclude()) return true;
        return false;
    }
};

//   Constraint  & 
struct ConstraintSet {
    std::vector<Constraint> items;

    std::string toCCheck(const std::string& varName) const {
        std::string r;
        for (std::size_t i = 0; i < items.size(); ++i){
            if (i > 0) r += "\n";
            r += items[i].toCCheck(varName);
        }
        return r;
    }

    bool needsStringInclude() const {
        for (const auto& c : items){
            if (c.needsStringInclude()) return true;
        }
        return false;
    }
};

class AssignmentNode : public AstNode {
public:
    std::string name;
    AstNodePtr target;
    AstNodePtr value;
    int line = 0;
    int col = 0;

    bool hasTrace = false;
    std::string traceFile;
    std::string traceSource;
    int traceColStart = 0;
    int traceColLen = 0;

    bool isCompound = false;
    std::string compoundOp;
    std::optional<ConstraintSet> constraint;    // 
    bool isAnyTarget = false;   //  LHS  any 
    std::string assignTypeName;    // LHS static type (set by Parser typecheck)
    bool isHeapCaptured = false;   //   ref lambda 
    bool isWeakLhs = false; //  LHS  weak 
    bool expandCompound = false;   //   +=  = +
    std::shared_ptr<VarAccessSpec> accessor;
    bool accessorRaw = false;
    bool accessorIsField = false;
    bool accessorIsStatic = false;
    std::string accessorOwnerClass;

    AssignmentNode(std::string argName, AstNodePtr argValue, int srcLine = 0, int srcCol = 0)
        : name(std::move(argName)), target(nullptr),
          value(std::move(argValue)), line(srcLine), col(srcCol) {}

    AssignmentNode(AstNodePtr argTarget, AstNodePtr argValue, int srcLine = 0, int srcCol = 0)
        : name(""), target(std::move(argTarget)),
          value(std::move(argValue)), line(srcLine), col(srcCol) {}

    std::string wrapTrace(const std::string& code) const {
        if (!hasTrace ||
            traceFile.empty() ||
            traceSource.empty() ||
            line <= 0){
            return code;
        }

        return "{ vox::FrameGuard _vfg(\""
            + escapeCString(traceFile) + "\", "
            + std::to_string(line) + ", \""
            + escapeCString(traceSource) + "\", "
            + std::to_string(traceColStart) + ", "
            + std::to_string(traceColLen) + ", -1, 0, "
            + vox_codegen_function_literal() + "); "
            + code
            + " }";
    }

    std::string toString() const override {
        return "Assign(" + name + " = " + (value ? value->toString() : std::string()) + ")";
    }
    
    std::string accessorGetterExpr(const std::string& rawLhs) const {
        if (target) {
            if (auto ma = std::dynamic_pointer_cast<MemberAccessNode>(target)) {
                if (ma->accessor && !ma->accessorRaw && ma->accessor->readBody)
                    return ma->toCMember("vox_acc_get_" + vox_safe_cpp_name(ma->member) + "()");
            } else if (auto vn = std::dynamic_pointer_cast<VariableNode>(target)) {
                if (vn->accessor && !vn->accessorRaw && vn->accessor->readBody) {
                    if (vn->accessorIsField)
                        return std::string(vn->accessorIsStatic ? (vn->accessorOwnerClass + "::") : "this->")
                             + "vox_acc_get_" + vox_safe_cpp_name(vn->name) + "()";
                    return "vox_acc_get_" + vox_safe_cpp_name(vn->name) + "()";
                }
            }
        } else if (accessor && !accessorRaw && accessor->readBody) {
            if (accessorIsField)
                return std::string(accessorIsStatic ? (accessorOwnerClass + "::") : "this->")
                     + "vox_acc_get_" + vox_safe_cpp_name(name) + "()";
            return "vox_acc_get_" + vox_safe_cpp_name(name) + "()";
        }
        return rawLhs;
    }

    std::string accessorAssign(const std::string& rawLhs, const std::string& rhs) const {
        if (target) {
            if (auto ma = std::dynamic_pointer_cast<MemberAccessNode>(target)) {
                if (ma->accessor && !ma->accessorRaw && ma->accessor->writeBody)
                    return ma->toCMember("vox_acc_set_" + vox_safe_cpp_name(ma->member) + "(" + rhs + ")");
            } else if (auto vn = std::dynamic_pointer_cast<VariableNode>(target)) {
                if (vn->accessor && !vn->accessorRaw && vn->accessor->writeBody) {
                    if (vn->accessorIsField)
                        return std::string(vn->accessorIsStatic ? (vn->accessorOwnerClass + "::") : "this->")
                             + "vox_acc_set_" + vox_safe_cpp_name(vn->name) + "(" + rhs + ")";
                    return "vox_acc_set_" + vox_safe_cpp_name(vn->name) + "(" + rhs + ")";
                }
            }
        } else if (accessor && !accessorRaw && accessor->writeBody) {
            if (accessorIsField)
                return std::string(accessorIsStatic ? (accessorOwnerClass + "::") : "this->")
                     + "vox_acc_set_" + vox_safe_cpp_name(name) + "(" + rhs + ")";
            return "vox_acc_set_" + vox_safe_cpp_name(name) + "(" + rhs + ")";
        }
        return rawLhs + " = " + rhs;
    }

    std::string toC() const override {
        std::string lhs = target ? target->toC() : name;
        
        //  
        if (!target && isHeapCaptured) {
            lhs = "(*" + lhs + ")";
        }

        std::string pre;
        std::string rhsC;
        if (value){
            if (auto ae = std::dynamic_pointer_cast<AssignExprNode>(value)){
                for (const auto& p : ae->assigns){
                    pre += p.target->toC() + " " + p.op + " "
                         + p.value->toC() + ";\n";
                }
                rhsC = ae->finalExpr ? ae->finalExpr->toC() : "0";
            } else {
                //  
                rhsC = value->toC();
            }
        }

        // A shared-owned class with `_new_(T)` cannot rely on C++ implicit
        // conversion to shared_ptr; construct the owner explicitly.
        if (!assignTypeName.empty() && !isCompound && !constraint.has_value() &&
            !isWeakLhs && vox_is_shared_owned(assignTypeName) && !rhsC.empty()) {
            rhsC = "vox::vox_adapt_new_value<" + mapTypeToC(assignTypeName) + ">(" + rhsC + ")";
        }

        const std::string getter = accessorGetterExpr(lhs);
        const bool customSet = (accessor && !accessorRaw && accessor->writeBody) ||
            (target && (std::dynamic_pointer_cast<MemberAccessNode>(target)
                        ? (std::dynamic_pointer_cast<MemberAccessNode>(target)->accessor &&
                           !std::dynamic_pointer_cast<MemberAccessNode>(target)->accessorRaw &&
                           std::dynamic_pointer_cast<MemberAccessNode>(target)->accessor->writeBody)
                        : (std::dynamic_pointer_cast<VariableNode>(target) &&
                           std::dynamic_pointer_cast<VariableNode>(target)->accessor &&
                           !std::dynamic_pointer_cast<VariableNode>(target)->accessorRaw &&
                           std::dynamic_pointer_cast<VariableNode>(target)->accessor->writeBody)));

        if (isWeakLhs && !isCompound && !customSet && getter == lhs){
            return wrapTrace(pre + "vox::vox_weak_assign(" + lhs + ", " + rhsC + ");");
        }

        if (constraint.has_value()){
            std::string tmp = "_vox_tmp_" + std::to_string(line) + "_" + name;
            std::string body;
            if (isCompound && !compoundOp.empty()){
                body = "{ auto " + tmp + " = " + getter + "; "
                    + tmp + " " + compoundOp + " " + rhsC
                    + "; " + constraint->toCCheck(tmp)
                    + " " + accessorAssign(lhs, tmp) + "; }";
            } else {
                body = "{ auto " + tmp + " = " + rhsC + "; "
                    + constraint->toCCheck(tmp)
                    + " " + accessorAssign(lhs, tmp) + "; }";
            }
            return wrapTrace(pre + body);
        }

        if (isCompound && !compoundOp.empty()){
            if (expandCompound || customSet || getter != lhs){
                std::string baseOp = compoundOp.substr(0, compoundOp.size() - 1);
                return wrapTrace(pre + accessorAssign(lhs, getter + " " + baseOp + " " + rhsC) + ";");
            }
            return pre + lhs + " " + compoundOp + " " + rhsC + ";";
        }
        return wrapTrace(pre + accessorAssign(lhs, rhsC) + ";");
    }

    bool needsStringInclude() const override {
        if (value && value->needsStringInclude()) return true;
        if (constraint.has_value() && constraint->needsStringInclude()) return true;
        return false;
    }
};

class ImportNode : public AstNode {
public:
    std::string moduleName;
    std::string resolvedPath;
    bool local;
    bool importAll;

    ImportNode(std::string argModuleName,
               std::string argResolvedPath,
               bool argLocal,
               bool argImportAll = false)
        : moduleName(std::move(argModuleName)),
          resolvedPath(std::move(argResolvedPath)),
          local(argLocal),
          importAll(argImportAll) {}

    std::string toString() const override {
        return "Import(" + moduleName + (importAll ? ".*" : "") + " -> " + resolvedPath + ")";
    }
    std::string toC() const override { return ""; }
    bool isLocal() const { return local; }
    bool isHeaderInclude() const override { return !local; }

    std::string headerIncludeLine() const override {
        std::string r = "#include \"" + resolvedPath + "\"";
        if (importAll){
            std::string ns = moduleName;
            auto dot = ns.rfind('.');
            if (dot != std::string::npos) ns = ns.substr(dot + 1);
            r += "\nusing namespace " + ns + ";";
        }
        return r;
    }
};

class ArrayLiteralNode : public AstNode {
public:
    std::vector<AstNodePtr> items;
    explicit ArrayLiteralNode(std::vector<AstNodePtr> i) : items(std::move(i)) {}
    std::string toString() const override {
        std::string r = "Array(";
        for (std::size_t i = 0; i < items.size(); ++i){
            if (i > 0) r += ", ";
            r += items[i]->toString();
        }
        r += ")";
        return r;
    }
    std::string toC() const override {
        std::string r = "{";
        for (std::size_t i = 0; i < items.size(); ++i){
            if (i > 0) r += ", ";
            r += items[i]->toC();
        }
        r += "}";
        return r;
    }
    bool needsStringInclude() const override {
        for (const auto& x : items) if (x->needsStringInclude()) return true;
        return false;
    }
};

struct Param {
    std::string type;
    std::string name;
    bool isRef = false;
    bool isVariadic = false;
    bool afterSlash = false;
    bool isPosOnly = false;
    bool isKwOnly = false;
    bool isConst = false;
    int line = 0;
    AstNodePtr defaultValue;
    std::optional<ConstraintSet> constraint;    // 
};

inline std::string vox_gen_param(const Param& p, bool includeDefault) {
    std::string ct = mapTypeToC(p.type);
    std::string res;
    if (p.isConst) res += "const ";
    
    //   Reactive ref
    bool forceRef = (p.type.rfind("Reactive<", 0) == 0);
    
    if (p.isRef || forceRef) {
        res += ct + "& " + p.name;
    } else {
        bool isUserClass = (ct.find("::") != std::string::npos && ct.rfind("vox::", 0) != 0 && ct.rfind("std::", 0) != 0);
        bool isUpper = (!ct.empty() && std::isupper((unsigned char)ct[0]));
        //   const T&
        if (isUserClass || isUpper) {
            res += "const " + ct + "& " + p.name; 
        } else {
            res += ct + " " + p.name;
        }
    }
    
    if (includeDefault && p.defaultValue) {
        if (std::dynamic_pointer_cast<NullNode>(p.defaultValue)) {
            res += " = " + nullAsType(p.type);
        } else {
            res += " = " + p.defaultValue->toC();
        }
    }
    return res;
}

// ===================== signal =====================
class SignalDeclNode : public AstNode {
public:
    std::string name;              //  namespace
    std::vector<Param> params;
    int line = 0;

    SignalDeclNode(std::string n, std::vector<Param> p, int srcLine = 0)
        : name(std::move(n)), params(std::move(p)), line(srcLine) {}

    std::string toString() const override {
        std::string r = "Signal(" + name + "(";
        for (std::size_t i = 0; i < params.size(); ++i){
            if (i > 0) r += ", ";
            r += params[i].type + " " + params[i].name;
        }
        r += "))";
        return r;
    }

    std::string toC() const override {
        std::string sigType = "vox::Signal<";
        for (std::size_t i = 0; i < params.size(); ++i){
            if (i > 0) sigType += ", ";
            sigType += mapTypeToC(params[i].type);
        }
        sigType += ">";
        return "[[gnu::init_priority(101)]] inline " + sigType + " " + name + ";";
    }

    bool isTopLevelDefinition() const override { return true; }
};


class BlockNode : public AstNode {
public:
    std::vector<AstNodePtr> statements;
    BlockNode() = default;
    void add(AstNodePtr node) { statements.push_back(std::move(node)); }
    std::string toString() const override {
        std::string result;
        for (std::size_t i = 0; i < statements.size(); ++i){
            result += statements[i]->toString();
            if (i + 1 < statements.size()) result += "\n";
        }
        return result;
    }
    std::string toC() const override {
        std::string result;
        bool hotBase = vox_codegen_hot_stmt_active() && vox_codegen_hot_stmt_disable_depth() == 0;
        bool hasLocal = false;
        if (hotBase) {
            for (const auto& st : statements) {
                if (!st) continue;
                if (auto v = std::dynamic_pointer_cast<VariableDeclNode>(st)) {
                    if (!v->isGlobal) { hasLocal = true; break; }
                }
                if (st->toString().rfind("NestedFunction(", 0) == 0) { hasLocal = true; break; }
            }
        }
        if (hasLocal) {
            // Locals belong to the Vox function activation, not to an outlined
            // helper. Keep this block (and nested blocks) on the normal path.
            VoxHotStmtDisableScope disableLocals;
            for (const auto& stmt : statements){
                if (!stmt) continue;
                std::string code = stmt->toC();
                if (code.empty()) continue;
                result += code;
                result += "\n";
            }
            return result;
        }
        if (hotBase) {
            std::string savedPath = vox_codegen_hot_stmt_block_path();
            // Keep the block sequence monotonic for the whole function/main.
            // Restoring it here would give every sibling if/while body the same
            // path, so their first statements would alias the same helper (and
            // one statement could silently replace another).
            int blockId = vox_codegen_hot_stmt_block_seq()++;
            vox_codegen_hot_stmt_block_path() = savedPath + "/b" + std::to_string(blockId);
            for (std::size_t si = 0; si < statements.size(); ++si) {
                const auto& stmt = statements[si];
                if (!stmt) continue;
                std::string code = stmt->toC();
                if (code.empty()) continue;
                bool safe = vox_codegen_hot_stmt_active() &&
                            vox_codegen_hot_stmt_disable_depth() == 0 &&
                            vox_codegen_hot_statement_safe(code);
                if (safe) {
                    std::string call = vox_hot_register_stmt_unit(
                        code, vox_codegen_hot_stmt_block_path() + "/s" + std::to_string(si));
                    if (!call.empty()) code = call;
                }
                result += code;
                result += "\n";
            }
            vox_codegen_hot_stmt_block_path() = savedPath;
            return result;
        }
        for (const auto& stmt : statements){
            if (!stmt) continue;
            std::string code = stmt->toC();
            if (code.empty()) continue;
            result += code;
            result += "\n";
        }
        return result;
    }
    bool needsStringInclude() const override {
        for (const auto& s : statements){
            if (s->needsStringInclude()) return true;
        }
        return false;
    }
};

class BlockExprNode : public AstNode {
public:
    std::shared_ptr<BlockNode> stmts;
    AstNodePtr last;
    BlockExprNode(std::shared_ptr<BlockNode> s, AstNodePtr l)
        : stmts(std::move(s)), last(std::move(l)) {}
    std::string toC() const override {
        VoxHotStmtDisableScope hotDisable;
        std::string r = "([&]() -> decltype(auto) {\n";
        if (stmts) r += stmts->toC();
        //   `(int x; x = 5)`AssignmentNode::toC() 
        //    FrameGuard return 
        if (auto as = std::dynamic_pointer_cast<AssignmentNode>(last)){
            r += as->toC();
            std::string lhs = as->target ? as->target->toC() : as->name;
            if (!as->target && as->isHeapCaptured) lhs = "(*" + lhs + ")";
            r += "return " + lhs + ";\n";
        } else {
            r += "return " + (last ? last->toC() : std::string("vox::Any{}")) + ";\n";
        }
        r += "}())";
        return r;
    }
    std::string toString() const override { return "BlockExpr"; }
};



// ===================== Lambda =====================
struct LambdaParam {
    std::string type;
    std::string name;
    bool isConst = false;
    std::optional<ConstraintSet> constraint;   // 
};

class LambdaNode : public AstNode {
public:
    std::string returnType;
    std::vector<LambdaParam> params;
    std::shared_ptr<BlockNode> body;
    bool hasHeapCapture = false;   //  
    bool byRef;
    int line = 0;

    LambdaNode(std::string rt, std::vector<LambdaParam> p,
               std::shared_ptr<BlockNode> b, bool refCapture = false,
               int srcLine = 0)
        : returnType(std::move(rt)), params(std::move(p)),
          body(std::move(b)), byRef(refCapture), line(srcLine) {}

    std::string toString() const override {
        std::string r = "Lambda(" + returnType + "(";
        for (std::size_t i = 0; i < params.size(); ++i){
            if (i > 0) r += ", ";
            r += params[i].type + " " + params[i].name;
        }
        r += ")" + std::string(byRef ? " ref" : "") + " => { "
           + (body ? body->toString() : "") + " })";
        return r;
    }

    std::string toC() const override {
        VoxHotStmtDisableScope hotDisable;
        //   [=]  shared_ptr
        std::string captureStr = byRef ? "&" : "=";
        if (byRef && hasHeapCapture) {
            captureStr = "=";
        }

        std::string r = "[" + captureStr + "](";
        for (std::size_t i = 0; i < params.size(); ++i){
            if (i > 0) r += ", ";
            if (params[i].isConst) r += "const ";
            r += mapTypeToC(params[i].type) + " " + params[i].name;
        }
        r += ") -> " + mapTypeToC(returnType) + " {\n";
        for (const auto& p : params){
            if (p.constraint.has_value()){
                r += "    " + p.constraint->toCCheck(p.name) + "\n";
            }
        }
        if (body) r += body->toC();
        r += "}";
        return r;
    }

    bool needsStringInclude() const override { return true; }
};

class NestedFunctionNode : public AstNode {
public:
    std::string returnType;
    std::string name;
    std::vector<Param> params;
    std::shared_ptr<BlockNode> body;
    bool byRef;
    int line = -1;
    int col  = -1;

    NestedFunctionNode(std::string rt, std::string n,
                       std::vector<Param> p,
                       std::shared_ptr<BlockNode> b,
                       bool refCapture = false)
        : returnType(std::move(rt)), name(std::move(n)),
          params(std::move(p)), body(std::move(b)), byRef(refCapture) {}

    std::string toString() const override {
        return "NestedFunction(" + name + ")";
    }

    std::string toC() const override {
        VoxHotStmtDisableScope hotDisable;
        // std::function<Ret(Params)> name = [=](Params) -> Ret { body };
        std::string retC = mapTypeToC(returnType);
        std::string fnType = "std::function<" + retC + "(";
        for (std::size_t i = 0; i < params.size(); ++i){
            if (i > 0) fnType += ", ";
            fnType += mapTypeToC(params[i].type);
        }
        fnType += ")>";

        std::string r = fnType + " " + name + " = ";
        r += std::string("[") + (byRef ? "&" : "=") + "](";
        for (std::size_t i = 0; i < params.size(); ++i){
            if (i > 0) r += ", ";
            if (params[i].isRef) r += mapTypeToC(params[i].type) + "& ";
            else                 r += mapTypeToC(params[i].type) + " ";
            r += params[i].name;
        }
        r += ") -> " + retC + " {\n";
        for (const auto& p : params){
            if (p.constraint.has_value()){
                r += "    " + p.constraint->toCCheck(p.name) + "\n";
            }
        }
        if (body) r += body->toC();
        r += "};\n";
        return r;
    }

    bool needsStringInclude() const override { return true; }
};

inline bool& vox_codegen_void_return() { static thread_local bool v = false; return v; }

class ReturnNode : public AstNode {
public:
    AstNodePtr expression;
    int line = 0;
    int col = 0;
    bool inMain = false;
    bool isCoroutine = false; //  

    explicit ReturnNode(AstNodePtr expr, int srcLine = 0, int srcCol = 0)
        : expression(std::move(expr)), line(srcLine), col(srcCol) {}

    std::string toString() const override {
        return "Return(" + (expression ? expression->toString() : "") + ")";
    }
    std::string toC() const override {
        std::string prefix = isCoroutine ? "co_return" : "return";
        const std::string fn = vox_codegen_current_function();
        bool constructorLike = fn.find("_init_") != std::string::npos ||
                               fn.find("_del_") != std::string::npos;
        //  "C.C".
        auto dotPos = fn.find('.');
        if (dotPos != std::string::npos && fn.substr(0, dotPos) == fn.substr(dotPos + 1))
            constructorLike = true;
        std::string code = (expression && !vox_codegen_void_return() && !constructorLike)
            ? (prefix + " " + expression->toC() + ";")
            : (prefix + ";");
        //  return expr 
        //   `{ FrameGuard ...; return expr; }`  RAII 
        return vox_codegen_wrap_statement(code, line);
    }
    bool needsStringInclude() const override {
        return expression ? expression->needsStringInclude() : false;
    }
};

class IfNode : public AstNode {
public:
    AstNodePtr condition;
    std::shared_ptr<BlockNode> thenBody;
    AstNodePtr elseBranch;

    //  if  Vox 
    std::string traceFile;
    std::string traceSource;
    int line = 0;
    int col = 0;

    IfNode(AstNodePtr cond,
           std::shared_ptr<BlockNode> then,
           AstNodePtr els,
           int srcLine = 0,
           int srcCol = 0,
           std::string srcFile = "",
           std::string srcText = "")
        : condition(std::move(cond)),
          thenBody(std::move(then)),
          elseBranch(std::move(els)),
          traceFile(std::move(srcFile)),
          traceSource(std::move(srcText)),
          line(srcLine),
          col(srcCol) {}

    std::string toString() const override {
        std::string r = "If(" + (condition ? condition->toString() : "") + ") { "
                      + (thenBody ? thenBody->toString() : "") + " }";
        if (elseBranch){
            if (auto nested = std::dynamic_pointer_cast<IfNode>(elseBranch)){
                r += " ElseIf " + nested->toString();
            } else if (auto blk = std::dynamic_pointer_cast<BlockNode>(elseBranch)){
                r += " Else { " + blk->toString() + " }";
            }
        }
        return r;
    }

    std::string toC() const override {
        std::string cond = condition ? condition->toC() : "false";

        //  FrameGuard 
        //  condition  IndexOutException 
        if (line > 0 && !traceFile.empty()) {
            cond = "([&]() { vox::FrameGuard _vfg(\""
                + escapeCString(traceFile) + "\", "
                + std::to_string(line) + ", \""
                + escapeCString(traceSource) + "\", "
                + std::to_string(col) + ", "
                + std::to_string(traceSource.size()) + ", -1, 0, "
                + vox_codegen_function_literal() + "); return "
                + cond + "; })()";
        }

        std::string r = "if (vox::vox_truthy(" + cond + ")) {\n";
        if (thenBody) r += thenBody->toC();
        r += "}";

        if (elseBranch){
            if (auto nested = std::dynamic_pointer_cast<IfNode>(elseBranch)){
                r += " else " + nested->toC();
            } else if (auto blk = std::dynamic_pointer_cast<BlockNode>(elseBranch)){
                r += " else {\n" + blk->toC() + "}";
            }
        }

        return r;
    }

    bool needsStringInclude() const override {
        if (condition && condition->needsStringInclude())  return true;
        if (thenBody  && thenBody->needsStringInclude())   return true;
        if (elseBranch && elseBranch->needsStringInclude())return true;
        return false;
    }
};

class TernaryNode : public AstNode {
public:
    AstNodePtr condition;
    AstNodePtr thenExpr;
    AstNodePtr elseExpr;

    TernaryNode(AstNodePtr c, AstNodePtr t, AstNodePtr e)
        : condition(std::move(c)),
          thenExpr(std::move(t)),
          elseExpr(std::move(e)) {}

    std::string toString() const override {
        return "Ternary(" + condition->toString() + " ? "
             + thenExpr->toString() + " : " + elseExpr->toString() + ")";
    }

    std::string toC() const {
        bool thenIsString = std::dynamic_pointer_cast<StringNode>(thenExpr) != nullptr;
        bool elseIsString = std::dynamic_pointer_cast<StringNode>(elseExpr) != nullptr;

        if (thenIsString && !elseIsString){
            //  String
            return "(vox::vox_truthy(" + condition->toC() + ") ? vox::String(" + thenExpr->toC() + ")"
                + " : vox::vox_str(" + elseExpr->toC() + "))";
        }
        if (elseIsString && !thenIsString){
            return "(vox::vox_truthy(" + condition->toC() + ") ? vox::vox_str(" + thenExpr->toC() + ")"
                + " : vox::String(" + elseExpr->toC() + "))";
        }
        //  /   
        return "(" + condition->toC() + " ? " + thenExpr->toC() + " : " + elseExpr->toC() + ")";
    }

    bool needsStringInclude() const override {
        return condition->needsStringInclude()
            || thenExpr->needsStringInclude()
            || elseExpr->needsStringInclude();
    }
};

class WhileNode : public AstNode {
public:
    AstNodePtr condition;
    std::shared_ptr<BlockNode> body;

    WhileNode(AstNodePtr c, std::shared_ptr<BlockNode> b)
        : condition(std::move(c)), body(std::move(b)) {}

    std::string toString() const override {
        return "While(" + (condition ? condition->toString() : "") + ") { "
             + (body ? body->toString() : "") + " }";
    }
    std::string toC() const override {
        //   condition  AssignExprNode   for 
        //    init 
        if (auto ae = std::dynamic_pointer_cast<AssignExprNode>(condition)){
            std::string init;
            for (const auto& p : ae->assigns){
                if (!init.empty()) init += ", ";
                init += p.target->toC() + " " + p.op + " " + p.value->toC();
            }
            std::string r = "for (" + init + "; "
                          + (ae->finalExpr ? ae->finalExpr->toC() : "true")
                          + "; ) {\n";
            if (body) r += body->toC();
            r += "}";
            return r;
        }

        std::string r = "while (vox::vox_truthy(" + (condition ? condition->toC() : "false") + ")) {\n";
        if (body) r += body->toC();
        r += "}";
        return r;
    }
    bool needsStringInclude() const override {
        if (condition && condition->needsStringInclude()) return true;
        return body ? body->needsStringInclude() : false;
    }
};

class DoWhileNode : public AstNode {
public:
    std::shared_ptr<BlockNode> body;
    AstNodePtr condition;

    DoWhileNode(std::shared_ptr<BlockNode> b, AstNodePtr c)
        : body(std::move(b)), condition(std::move(c)) {}

    std::string toString() const override {
        return "DoWhile { " + (body ? body->toString() : "")
             + " } While(" + (condition ? condition->toString() : "") + ")";
    }
    std::string toC() const override {
        //   condition  AssignExprNode  init 
        if (auto ae = std::dynamic_pointer_cast<AssignExprNode>(condition)){
            std::string r = "{\n";
            for (const auto& p : ae->assigns){
                r += "    " + p.target->toC() + " " + p.op + " "
                   + p.value->toC() + ";\n";
            }
            r += "    do {\n";
            if (body) r += body->toC();
            r += "    } while ("
               + (ae->finalExpr ? ae->finalExpr->toC() : "false")
               + ");\n";
            r += "}";
            return r;
        }

        // 
        std::string r = "do {\n";
        if (body) r += body->toC();
        r += "} while (" + (condition ? condition->toC() : "false") + ");";
        return r;
    }
    bool needsStringInclude() const override {
        if (condition && condition->needsStringInclude()) return true;
        return body ? body->needsStringInclude() : false;
    }
};

class ForNode : public AstNode {
public:
    AstNodePtr init;
    AstNodePtr cond;
    AstNodePtr step;
    std::shared_ptr<BlockNode> body;

    ForNode(
        AstNodePtr i,
        AstNodePtr c,
        AstNodePtr s,
        std::shared_ptr<BlockNode> b
    )
        : init(std::move(i)),
          cond(std::move(c)),
          step(std::move(s)),
          body(std::move(b)) {}

    std::string toString() const override {
        return "For("
            + (init ? init->toString() : "")
            + "; "
            + (cond ? cond->toString() : "")
            + "; "
            + (step ? step->toString() : "")
            + ") { "
            + (body ? body->toString() : "")
            + " }";
    }

private:
    static void trimLeft(std::string& s) {
        std::size_t pos = 0;

        while (pos < s.size() &&
               (s[pos] == ' ' ||
                s[pos] == '\t' ||
                s[pos] == '\r' ||
                s[pos] == '\n')) {
            ++pos;
        }

        if (pos > 0) {
            s.erase(0, pos);
        }
    }

    static void trimRight(std::string& s) {
        while (!s.empty() &&
               (s.back() == ' ' ||
                s.back() == '\t' ||
                s.back() == '\r' ||
                s.back() == '\n')) {
            s.pop_back();
        }
    }

    static void trim(std::string& s) {
        trimLeft(s);
        trimRight(s);
    }

    static bool hasOuterBlock(const std::string& code) {
        std::string s = code;
        trim(s);

        return s.size() >= 2 &&
               s.front() == '{' &&
               s.back() == '}';
    }

    /*
     * step  toC() 

         {
             vox::FrameGuard ...;
             i = (i - 1);
         }

     *  for  lambda

         ([&]() {
             vox::FrameGuard ...;
             i = (i - 1);
         }())

     * lambda  FrameGuard 
     */
    static std::string emitForStep(const AstNodePtr& node) {
        if (!node) {
            return {};
        }

        std::string code = node->toC();
        trim(code);

        if (code.empty()) {
            return {};
        }

        //  i++ lambda
        if (!hasOuterBlock(code)) {
            while (!code.empty() && code.back() == ';') {
                code.pop_back();
                trimRight(code);
            }

            return "([&]() { " + code + "; }())";
        }

        //  FrameGuard 
        return "([&]() " + code + "())";
    }

public:
    std::string toC() const override {
        VoxHotStmtDisableScope hotDisable;
        auto stripTrailingSemicolon = [](std::string s) {
            while (!s.empty() &&
                   (s.back() == ';' ||
                    s.back() == ' ' ||
                    s.back() == '\t' ||
                    s.back() == '\r' ||
                    s.back() == '\n')) {
                s.pop_back();
            }
            return s;
        };

        std::string r = "for (";

        // init 
        // for (int i = 0; ...)
        if (init) {
            r += stripTrailingSemicolon(init->toC());
        }

        r += "; ";

        if (cond) {
            r += stripTrailingSemicolon(cond->toC());
        }

        r += "; ";

        if (step) {
            r += emitForStep(step);
        }

        r += ") {\n";

        if (body) {
            r += body->toC();
        }

        r += "}";
        return r;
    }
};

struct ForeachVar {
    std::string type;
    std::string name;
    AstNodePtr iterable;
    int line = 0;
    int col = 0;
    int len = 1;
    //   class / struct
    //   foreach 
    //   v1.7.0  auto&&
    //      class 
    //     `foreach (Pipe p; p in pipes) p.move();` 
    bool isUserClass = false;
    // List comprehension only: `Type name = expression` derived binding.
    bool isAssignment = false;
    AstNodePtr assignValue;
};

class ForeachNode : public AstNode {
public:
    std::vector<ForeachVar> vars;
    std::shared_ptr<BlockNode> body;

    ForeachNode(
        std::vector<ForeachVar> v,
        std::shared_ptr<BlockNode> b
    )
        : vars(std::move(v)),
          body(std::move(b)) {}

    std::string toString() const override {
        std::string r = "Foreach(";

        for (std::size_t i = 0; i < vars.size(); ++i) {
            if (i > 0) {
                r += ", ";
            }

            r += vars[i].type + " " + vars[i].name + " in ";
            r += vars[i].iterable
                ? vars[i].iterable->toString()
                : "<null>";
        }

        r += ") { ";
        r += body ? body->toString() : std::string();
        r += " }";
        return r;
    }

private:
    static void trim(std::string& s) {
        std::size_t begin = 0;
        while (begin < s.size() &&
               (s[begin] == ' ' ||
                s[begin] == '\t' ||
                s[begin] == '\r' ||
                s[begin] == '\n')) {
            ++begin;
        }

        std::size_t end = s.size();
        while (end > begin &&
               (s[end - 1] == ' ' ||
                s[end - 1] == '\t' ||
                s[end - 1] == '\r' ||
                s[end - 1] == '\n')) {
            --end;
        }

        s = s.substr(begin, end - begin);
    }

    static void removeTrailingSemicolon(std::string& s) {
        trim(s);

        while (!s.empty() && s.back() == ';') {
            s.pop_back();
            trim(s);
        }
    }

    static bool isWrappedBlock(const std::string& code) {
        std::string s = code;
        trim(s);

        return s.size() >= 2 &&
               s.front() == '{' &&
               s.back() == '}';
    }

    static std::string emitIterable(const AstNodePtr& node) {
        if (!node) {
            return "{}";
        }

        std::string code = node->toC();
        trim(code);

        if (code.empty()) {
            return "{}";
        }

        /*
         *  iterable  toC()  FrameGuard
         * 
         *
         *     numbers
         *     makeList()
         */
        if (code.find("FrameGuard") == std::string::npos) {
            removeTrailingSemicolon(code);
            return code;
        }

        /*
         *  iterable  toC() 
         *
         *     {
         *         vox::FrameGuard ...;
         *         return expression;
         *     }
         *
         *  lambda traceback
         */
        if (isWrappedBlock(code)) {
            return "([&]() -> decltype(auto) " + code + "())";
        }

        /*
         *  FrameGuard 
         */
        removeTrailingSemicolon(code);

        return "([&]() -> decltype(auto) { "
               "return (" + code + "); "
               "}())";
    }

public:
    std::string toC() const override {
        VoxHotStmtDisableScope hotDisable;
        const std::size_t n = vars.size();
        std::string r = "{\n";

        if (n == 0) {
            r += "}";
            return r;
        }

        // 1. 
        for (std::size_t i = 0; i < n; ++i) {
            const std::string idx = std::to_string(i);

            // For shared-owned (std::shared_ptr / weak_ptr) foreach elements,
            // iterate a snapshot of the collection. A method may delete self,
            // whose _del_ removes it from the list (e.g. bulletManager.remove
            // (self)); mutating the live vector would invalidate the iterator
            // and crash.
            //
            // Ordinary user classes are value-owned (not shared_ptr). They
            // must NOT take this snapshot: binding the foreach variable with
            // auto&& has always let `foreach (Pipe p; p in pipes) p.move();`
            // mutate the element in the original collection. Snapshotting all
            // user classes silently changed that into a copy and broke old
            // programs.
            bool snapshotForDelete = false;
            if (n == 1 && !vars[i].type.empty() &&
                vars[i].type != "any" && vars[i].type != "auto") {
                std::string ct = mapTypeToC(vars[i].type);
                if (ct.rfind("std::shared_ptr<", 0) == 0 || ct.rfind("std::weak_ptr<", 0) == 0)
                    snapshotForDelete = true;
            }
            if (snapshotForDelete)
                r += "    auto __vox_coll_" + idx + " = ";
            else
                r += "    auto&& __vox_coll_" + idx + " = ";
            r += emitIterable(vars[i].iterable);
            r += ";\n";

            r += "    auto __vox_it_storage_" + idx;
            r += " = vox::vox_with_object(__vox_coll_" + idx + ")._begin_();\n";
            r += "    auto&& __vox_it_" + idx + " = vox::vox_with_object(__vox_it_storage_" + idx + ");\n";
        }

        // 2.  iterable
        // Lazy iteration: only _begin_ runs up front. _current_ is fetched
        // inside the body iteration; _next_ runs in the for-increment after
        // the body (so continue advances, while break does not).
        r += "    for (; ";

        for (std::size_t i = 0; i < n; ++i) {
            if (i > 0) {
                r += " || ";
            }

            r += "!__vox_it_" + std::to_string(i) + "._done_()";
        }

        r += "; ";
        if (n == 1) {
            r += "__vox_it_0._next_()";
        } else {
            r += "([&]() { ";
            for (std::size_t i = 0; i < n; ++i) {
                const std::string si = std::to_string(i);
                r += "if (!__vox_it_" + si + "._done_()) { __vox_it_" + si + "._next_(); } ";
            }
            r += "}())";
        }
        r += ") {\n";

        // 3. 
        if (n == 1) {
            const std::string vt = vars[0].type;
            if (!vt.empty() && vt != "any" && vt != "auto" && vt.back() != '?') {
                const std::string ct = mapTypeToC(vt);
                std::string cur = "__vox_it_0._current_()";

                //   class / struct
                //    `foreach (Pipe p; p in pipes) p.move();` 
                //   v1.7.0  auto&&
                if (vars[0].isUserClass) {
                    r += "        auto&& " + vars[0].name + " = " + cur + ";\n";
                } else {
                    std::string cast;
                    if (vt == "double") {
                        cast = "vox::vox_cast_double(" + cur + ")";
                    } else if (vt == "float") {
                        cast = "vox::vox_cast_float(" + cur + ")";
                    } else if (vt == "int" || vt == "int32" || vt == "int64" || vt == "int8" || vt == "int16" ||
                               vt == "uint8" || vt == "uint16" || vt == "uint32" || vt == "uint64" ||
                               vt == "bool" || vt == "char") {
                        cast = "(" + ct + ")vox::vox_cast_int(" + cur + ")";
                    } else {
                        cast = cur;
                    }
                    r += "        " + ct + " " + vars[0].name + " = " + cast + ";\n";
                }
            } else {
                r += "        auto&& ";
                r += vars[0].name;
                r += " = __vox_it_0._current_();\n";
            }
        } else {
            for (std::size_t i = 0; i < n; ++i) {
                const std::string idx = std::to_string(i);
                const std::string cType = mapTypeToC(vars[i].type);
                const bool isOpt =
                    !vars[i].type.empty() &&
                    vars[i].type.back() == '?';

                if (isOpt) {
                    if (cType.find("std::optional<") == 0) {
                        r += "        " + cType + " ";
                        r += vars[i].name + ";\n";
                    } else {
                        r += "        std::optional<" + cType + "> ";
                        r += vars[i].name + ";\n";
                    }
                } else {
                    r += "        " + cType + " ";
                    r += vars[i].name + "{};\n";
                }

                r += "        if (!__vox_it_" + idx;
                r += "._done_()) {\n";

                const std::string currentVal =
                    "__vox_it_" + idx + "._current_()";

                std::string baseType = vars[i].type;
                if (!baseType.empty() && baseType.back() == '?') {
                    baseType.pop_back();
                }

                if (baseType == "int" ||
                    baseType == "int8" ||
                    baseType == "int16" ||
                    baseType == "int32" ||
                    baseType == "int64" ||
                    baseType == "uint8" ||
                    baseType == "uint16" ||
                    baseType == "uint32" ||
                    baseType == "uint64" ||
                    baseType == "byte") {
                    r += "            " + vars[i].name;
                    r += " = vox::vox_cast_int(";
                    r += currentVal + ");\n";
                } else if (baseType == "string") {
                    r += "            " + vars[i].name;
                    r += " = vox::vox_str(";
                    r += currentVal + ");\n";
                } else if (baseType == "double") {
                    r += "            " + vars[i].name;
                    r += " = vox::vox_cast_double(";
                    r += currentVal + ");\n";
                } else if (baseType == "float") {
                    r += "            " + vars[i].name;
                    r += " = vox::vox_cast_float(";
                    r += currentVal + ");\n";
                } else if (baseType == "bool") {
                    r += "            " + vars[i].name;
                    r += " = vox::vox_cast_bool(";
                    r += currentVal + ");\n";
                } else {
                    r += "            " + vars[i].name;
                    r += " = " + currentVal + ";\n";
                }

                r += "        }\n";
            }
        }

        // 4. 
        if (body) {
            r += body->toC();
        }

        // 5. 
        r += "    }\n";
        r += "}";
        return r;
    }

    bool needsStringInclude() const override {
        for (const auto& v : vars) {
            if (v.iterable && v.iterable->needsStringInclude()) {
                return true;
            }
        }

        return body ? body->needsStringInclude() : false;
    }
};

class ListCompNode : public AstNode {
public:
    AstNodePtr expr;                       // 
    std::vector<ForeachVar> vars;          // 
    AstNodePtr condition;                  // when 
    AstNodePtr whileCond;                  //  while  break
    std::string targetType;                //   Parser 

    ListCompNode(AstNodePtr e, std::vector<ForeachVar> v, AstNodePtr c, AstNodePtr wc = nullptr)
        : expr(std::move(e)), vars(std::move(v)), condition(std::move(c)), whileCond(std::move(wc)) {}

    std::string toString() const override {
        std::string r = "ListComp(" + expr->toString() + "; ";
        for (std::size_t i = 0; i < vars.size(); ++i) {
            if (i > 0) r += ", ";
            if (vars[i].isAssignment)
                r += vars[i].type + " " + vars[i].name + " = " +
                     (vars[i].assignValue ? vars[i].assignValue->toString() : std::string("?"));
            else
                r += vars[i].type + " " + vars[i].name + " in " + vars[i].iterable->toString();
        }
        if (condition) r += " when " + condition->toString();
        if (whileCond) r += " while " + whileCond->toString();
        r += ")";
        return r;
    }

    std::string toC() const override {
        std::string elemType = "vox::Any";

        if (targetType.size() > 5 &&
            targetType.compare(0, 5, "List<") == 0 &&
            targetType.back() == '>') {
            elemType = mapTypeToC(
                targetType.substr(5, targetType.size() - 6)
            );
        }

        const std::string listType = "vox::List<" + elemType + ">";
        std::vector<ForeachVar> iterVars;
        std::vector<const ForeachVar*> bindingVars;
        for (const auto& v : vars) {
            if (v.isAssignment) bindingVars.push_back(&v);
            else iterVars.push_back(v);
        }
        const std::size_t n = iterVars.size();

        std::string r = "([&]() {\n";
        r += "    " + listType + " _vox_comp_res;\n";

        // Evaluate each iterable once and keep its FrameGuard.
        for (std::size_t i = 0; i < n; ++i) {
            const std::string idx = std::to_string(i);

            r += "    auto&& __vox_coll_" + idx + " = ";
            r += emitWithTrace(iterVars[i].iterable, "{}");
            r += ";\n";

            r += "    auto __vox_it_storage_" + idx;
            r += " = vox::vox_with_object(__vox_coll_" + idx + ")._begin_();\n";
            r += "    auto&& __vox_it_" + idx + " = vox::vox_with_object(__vox_it_storage_" + idx + ");\n";
        }

        // No variables means there is no iterator termination condition.
        r += "    for (; ";
        if (n == 0) {
            r += "false";
        } else {
            for (std::size_t i = 0; i < n; ++i) {
                if (i > 0) {
                    r += " || ";
                }
                r += "!__vox_it_" + std::to_string(i) + "._done_()";
            }
        }
        r += "; ";
        if (n == 1) {
            r += "__vox_it_0._next_()";
        } else {
            r += "([&]() { ";
            for (std::size_t i = 0; i < n; ++i) {
                const std::string si = std::to_string(i);
                r += "if (!__vox_it_" + si + "._done_()) { __vox_it_" + si + "._next_(); } ";
            }
            r += "}())";
        }
        r += ") {\n";

        if (n == 1) {
            r += "        auto&& " + iterVars[0].name;
            r += " = __vox_it_0._current_();\n";
        } else {
            for (std::size_t i = 0; i < n; ++i) {
                const std::string idx = std::to_string(i);
                const std::string cType = mapTypeToC(iterVars[i].type);
                const bool isOpt =
                    !iterVars[i].type.empty() && iterVars[i].type.back() == '?';

                if (isOpt) {
                    if (cType.find("std::optional<") == 0) {
                        r += "        " + cType + " " + iterVars[i].name + ";\n";
                    } else {
                        r += "        std::optional<" + cType + "> ";
                        r += iterVars[i].name + ";\n";
                    }
                } else {
                    r += "        " + cType + " " + iterVars[i].name + "{};\n";
                }

                r += "        if (!__vox_it_" + idx + "._done_()) {\n";

                const std::string currentVal =
                    "__vox_it_" + idx + "._current_()";

                std::string baseType = iterVars[i].type;
                if (!baseType.empty() && baseType.back() == '?') {
                    baseType.pop_back();
                }

                if (baseType == "int" ||
                    baseType == "string" ||
                    baseType == "bool" ||
                    baseType == "char") {
                    r += "            " + iterVars[i].name;
                    r += " = vox::vox_cast_" + baseType;
                    r += "(" + currentVal + ");\n";
                } else {
                    r += "            " + iterVars[i].name;
                    r += " = " + currentVal + ";\n";
                }

                r += "        }\n";
            }
        }

        // Derived bindings: evaluated after all iterator variables are bound,
        // in source order.  They can reference iterators and earlier bindings.
        for (const ForeachVar* bv : bindingVars) {
            r += "        " + mapTypeToC(bv->type) + " " + bv->name + " = ";
            r += emitWithTrace(bv->assignValue, "{}");
            r += ";\n";
        }

        if (whileCond) {
            r += "        if (!vox::vox_truthy(";
            r += emitWithTrace(whileCond, "false");
            r += ")) {\n";
            r += "            break;\n";
            r += "        }\n";
        }

        if (condition) {
            r += "        if (vox::vox_truthy(";
            r += emitWithTrace(condition, "false");
            r += ")) {\n";
            r += "            _vox_comp_res.add(";
            r += emitWithTrace(expr, "{}");
            r += ");\n";
            r += "        }\n";
        } else {
            r += "        _vox_comp_res.add(";
            r += emitWithTrace(expr, "{}");
            r += ");\n";
        }

        r += "    }\n";
        r += "    return _vox_comp_res;\n";
        r += "})()";
        return r;
    }

    bool needsStringInclude() const override { return true; }

private:
    static void trim(std::string& s) {
        std::size_t begin = 0;
        while (begin < s.size() &&
               (s[begin] == ' ' ||
                s[begin] == '\t' ||
                s[begin] == '\r' ||
                s[begin] == '\n')) {
            ++begin;
        }

        std::size_t end = s.size();
        while (end > begin &&
               (s[end - 1] == ' ' ||
                s[end - 1] == '\t' ||
                s[end - 1] == '\r' ||
                s[end - 1] == '\n')) {
            --end;
        }

        s = s.substr(begin, end - begin);
    }

    static std::string emitIterable(const AstNodePtr& node) {
        if (!node) {
            return "{}";
        }

        std::string code = node->toC();
        trim(code);

        if (code.empty()) {
            return "{}";
        }

        //  lambda 
        if (code.find("FrameGuard") == std::string::npos) {
            while (!code.empty() && code.back() == ';') {
                code.pop_back();
                trim(code);
            }
            return code;
        }

        //  toC()  FrameGuard 
        //  decltype(auto)
        if (code.front() == '{' && code.back() == '}') {
            return "([&]() -> decltype(auto) " + code + "())";
        }

        //  FrameGuard  lambda
        while (!code.empty() && code.back() == ';') {
            code.pop_back();
            trim(code);
        }
        return "([&]() -> decltype(auto) { return (" + code + "); }())";
    }

    static std::string emitWithTrace(const AstNodePtr& node, const std::string& fallback) {
        if (!node) {
            return fallback;
        }

        std::string code = node->toC();
        trim(code);

        if (code.empty()) {
            return fallback;
        }

        const bool hasTrace = code.find("FrameGuard") != std::string::npos;

        if (hasTrace && code.front() == '{' && code.back() == '}') {
            return "([&]() -> decltype(auto) " + code + "())";
        }

        while (!code.empty() && code.back() == ';') {
            code.pop_back();
            trim(code);
        }

        if (code.empty()) {
            return fallback;
        }

        if (hasTrace) {
            return "([&]() -> decltype(auto) { "
                "return (" + code + "); "
                "}())";
        }

        return code;
    }
};

class IsNullNode : public AstNode {
public:
    AstNodePtr expr;

    explicit IsNullNode(AstNodePtr e) : expr(std::move(e)) {}

    std::string toString() const override {
        return "IsNull(" + expr->toString() + ")";
    }

    std::string toC() const override {
        return "vox::vox_is_null(" + expr->toC() + ")";
    }

    bool needsStringInclude() const override { return true; }
};

class NullCoalesceNode : public AstNode {
public:
    AstNodePtr left;
    AstNodePtr right;

    //  ??  ??
    int line = 0;
    int col  = 0;

    NullCoalesceNode(AstNodePtr l,
                     AstNodePtr r,
                     int srcLine = 0,
                     int srcCol = 0)
        : left(std::move(l)),
          right(std::move(r)),
          line(srcLine),
          col(srcCol) {}

    std::string toString() const override {
        return "NullCoalesce("
             + (left ? left->toString() : "")
             + ", "
             + (right ? right->toString() : "")
             + ")";
    }

    std::string toC() const override {
        // 
        return "vox::vox_coalesce("
             + (left ? left->toC() : "{}")
             + ", "
             + (right ? right->toC() : "{}")
             + ")";
    }

    bool needsStringInclude() const override {
        return (left && left->needsStringInclude())
            || (right && right->needsStringInclude());
    }
};

class RaiseNode : public AstNode {
public:
    std::string exceptionName;
    AstNodePtr message;
    std::string path;
    std::string code;
    int line;
    int col1Start, col1Len, col2Start, col2Len;
    std::vector<std::string> locals;

    RaiseNode(std::string argName, AstNodePtr argMessage,
              std::string argPath = "", std::string argCode = "",
              int argLine = 0,
              int c1 = 0, int l1 = 0, int c2 = -1, int l2 = 0,
              std::vector<std::string> loc = {})
        : exceptionName(std::move(argName)),
          message(std::move(argMessage)),
          path(std::move(argPath)),
          code(std::move(argCode)),
          line(argLine),
          col1Start(c1), col1Len(l1),
          col2Start(c2), col2Len(l2),
          locals(std::move(loc)) {}

    std::string toString() const override {
        return "Raise(" + exceptionName + "("
             + (message ? message->toString() : std::string()) + "))";
    }

    std::string toC() const override {
        std::string msgC = message ? message->toC() : "\"\"";
        std::string msgArg;
        if (std::dynamic_pointer_cast<StringNode>(message)) {
            msgArg = msgC;
        } else {
            msgArg = "((" + msgC + ").raw())";
        }

        //   locals map
        std::string localsArg = "std::map<std::string, std::string>{";
        for (std::size_t i = 0; i < locals.size(); ++i){
            if (i > 0) localsArg += ", ";
            localsArg += "{\"" + escapeCString(locals[i]) + "\", "
                       + "vox::vox_local_repr(" + locals[i] + ")}";
        }
        localsArg += "}";

        return "throw " + exceptionName + "(\""
            + escapeCString(exceptionName) + "\", "
            + msgArg + ", "
            + "\"" + escapeCString(path)    + "\", "
            + "\"" + escapeCString(code)    + "\", "
            + std::to_string(line) + ", "
            + std::to_string(col1Start) + ", "
            + std::to_string(col1Len)   + ", "
            + std::to_string(col2Start) + ", "
            + std::to_string(col2Len)   + ", "
            + localsArg + ", "
            + vox_codegen_function_literal()
            + ");";
    }

    bool needsStringInclude() const override {
        return message ? message->needsStringInclude() : false;
    }
};

class FunctionDeclNode : public AstNode {
public:
    std::vector<Attribute> attributes;    //  
    std::string returnType;
    std::string name;
    std::vector<std::string> subscribesTo;     //   "::"
    std::vector<int> subscribesToOrders;
    std::vector<std::string> resolvedTargets;   // Parser  C++
    std::vector<int> resolvedOrders; 
    std::vector<Param> params;
    std::shared_ptr<BlockNode> body;
    bool isExtern;
    bool isPrivate = false;
    bool isModuleInline = false;   // imported module free function  C++ inline
    bool isModify = false;   //   modify 
    bool isConst = false;
    int line = 0;
    std::vector<std::string> templateParams;   //  

    //  Parser  typeCheckStmt 
    struct DecoratorAdapt {
        bool decParamIsAny = false;    //  anyvox::Any 
        std::string decParamRet;       // 
        std::string decoratorRet;      // 
        bool castReturn = false;       // wrapper  Any
        std::string castTo;            // cast = wrapper returnType
    };
    DecoratorAdapt decoratorAdapt;

    FunctionDeclNode(std::string retType, std::string funcName,
                     std::vector<Param> argParams,
                     std::shared_ptr<BlockNode> argBody,
                     bool argIsExtern = false,
                     int srcLine = 0)
        : returnType(std::move(retType)), name(std::move(funcName)),
          params(std::move(argParams)), body(std::move(argBody)),
          isExtern(argIsExtern), line(srcLine) {}

    std::string toCDecl() const override {
        std::string r;
        bool variadic = false;
        for (const auto& p : params) if (p.isVariadic) variadic = true;
        if (!templateParams.empty() || variadic){
            r += "template <";
            bool first = true;
            for (const auto& tp : templateParams){
                if (!first) r += ", ";
                first = false;
                r += "typename " + tp;
            }
            if (variadic){
                if (!first) r += ", ";
                r += "typename... __VoxVariadic";
            }
            r += ">\n";
        }
        r += mapTypeToC(returnType) + " " + vox_safe_cpp_name(name) + "(";
        for (std::size_t i = 0; i < params.size(); ++i){
            if (i > 0) r += ", ";
            if (params[i].isVariadic) r += "__VoxVariadic...";
            else                      r += vox_gen_param(params[i], false);
        }
        r += ");";
        return r;
    }

    std::vector<std::string> publicExportedNames() const override {
        if (isPrivate || isExtern) return {};
        return {name};
    }
    bool isPrivateTopLevel() const override { return isPrivate; }

    std::string toString() const override {
        std::string result = "Function(ReturnType(" + returnType + "), Name(" + name + "), Params(";
        for (std::size_t i = 0; i < params.size(); ++i){
            if (i > 0) result += ",";
            result += params[i].type + " " + params[i].name;
        }
        result += "), Body(" + (body ? body->toString() : std::string("extern")) + "))";
        return result;
    }

    // 
    std::string generateFuncCode(const std::string& funcName) const {
        VoxCodegenFunctionScope codegenScope(name);
        VoxCodegenTemplateScope templateScope(templateParams);

    // ============ extern ============
        if (isExtern){
            std::string templateHeader;
            if (!templateParams.empty()){
                templateHeader = "template <";
                for (std::size_t i = 0; i < templateParams.size(); ++i){
                    if (i > 0) templateHeader += ", ";
                    templateHeader += "typename " + templateParams[i];
                }
                templateHeader += ">\n";
            }

            std::string result = templateHeader;
            result += mapTypeToC(returnType) + " " + funcName + "(";
            for (std::size_t i = 0; i < params.size(); ++i){
                if (i > 0) result += ", ";
                result += vox_gen_param(params[i], false);
            }
            result += ");";
            return result;
        }

        //   body `retType name(params);`
        //    ProgramNode 
        if (!body){
            return "";
        }

        // ============  ============
        bool hasVariadic = false;
        for (const auto& p : params){
            if (p.isVariadic){ hasVariadic = true; break; }
        }

        //  template 
        std::string templateHeader;
        if (!templateParams.empty() || hasVariadic){
            templateHeader = "template <";
            bool first = true;
            for (const auto& p : templateParams){
                if (!first) templateHeader += ", ";
                first = false;
                templateHeader += "typename " + p;
            }
            if (hasVariadic){
                if (!first) templateHeader += ", ";
                templateHeader += "typename... __VoxVariadic";
            }
            templateHeader += ">\n";
        }

        std::string result = templateHeader;

        // Free zero-argument app functions are safe to split into per-statement
        // helper TUs in hot mode. Functions with parameters/methods may refer to
        // activation-local state, so they stay on the normal codegen path.
        bool hotEligible = !hasVariadic && templateParams.empty() &&
                           params.empty() && !isModuleInline;
        VoxHotCodegenFunctionScope hotFnScope(hotEligible,
            "fn:" + name + "|" + returnType);

        // ----------  ----------
        if (hasVariadic){
            result += mapTypeToC(returnType) + " " + funcName + "(";

            bool first = true;
            for (const auto& p : params){
                if (p.isVariadic) continue;
                if (!first) result += ", ";
                first = false;
                if (p.isConst) result += "const ";
                if (p.isRef)   result += mapTypeToC(p.type) + "& ";
                else           result += mapTypeToC(p.type) + " ";
                result += p.name;
                //  
                if (p.defaultValue){
                    if (std::dynamic_pointer_cast<NullNode>(p.defaultValue)){
                        result += " = " + nullAsType(p.type);
                    } else {
                        result += " = " + p.defaultValue->toC();
                    }
                }
            }
            for (const auto& p : params){
                if (!p.isVariadic) continue;
                if (!first) result += ", ";
                first = false;
                result += "__VoxVariadic... __vox_var_" + p.name;
            }
            result += ") {\n";
            for (const auto& p : params){
                if (p.isVariadic){
                    result += "    vox::List<" + mapTypeToC(p.type) + "> " + p.name + ";\n";
                    if (p.type == "string"){
                        result += "    (" + p.name + ".add(vox::vox_str(__vox_var_" + p.name + ")), ...);\n";
                    } else {
                        result += "    (" + p.name + ".add(__vox_var_" + p.name + "), ...);\n";
                    }
                }
            }
            for (const auto& p : params){
                if (!p.isVariadic && p.constraint.has_value()){
                    result += "    " + p.constraint->toCCheck(p.name) + "\n";
                }
            }
            {
                bool oldVoidRet = vox_codegen_void_return();
                if (name == "_init_" || name == "_del_") vox_codegen_void_return() = true;
                std::string bodyCode = body->toC();
                if (name == "_init_" || name == "_del_") {
                    const std::string selfRet = "return (*this);";
                    std::size_t pp = 0;
                    while ((pp = bodyCode.find(selfRet, pp)) != std::string::npos) {
                        bodyCode.replace(pp, selfRet.size(), "return;");
                        pp += 7;
                    }
                }
                result += bodyCode;
                vox_codegen_void_return() = oldVoidRet;
            }

            //  Task<void>  co_return;
            bool isVoidTask = (returnType.rfind("Task<void>", 0) == 0
                            || returnType == "vox::Task<void>");
            if (isVoidTask){
                result += "    co_return;\n";
            }

            result += "}";
        }
        // ----------  ----------
        else {
            result += mapTypeToC(returnType) + " " + funcName + "(";
            for (std::size_t i = 0; i < params.size(); ++i){
                if (i > 0) result += ", ";
                result += vox_gen_param(params[i], true);
            }
            result += ") {\n";
            for (const auto& p : params){
                if (p.constraint.has_value()){
                    result += "    " + p.constraint->toCCheck(p.name) + "\n";
                }
            }
            {
                bool oldVoidRet = vox_codegen_void_return();
                if (name == "_init_" || name == "_del_") vox_codegen_void_return() = true;
                std::string bodyCode = body->toC();
                if (name == "_init_" || name == "_del_") {
                    const std::string selfRet = "return (*this);";
                    std::size_t pp = 0;
                    while ((pp = bodyCode.find(selfRet, pp)) != std::string::npos) {
                        bodyCode.replace(pp, selfRet.size(), "return;");
                        pp += 7;
                    }
                }
                result += bodyCode;
                vox_codegen_void_return() = oldVoidRet;
            }

            //  Task<void>  co_return;
            //    C++  "no return statement in function returning non-void" 
            bool isVoidTask = (returnType.rfind("Task<void>", 0) == 0
                            || returnType == "vox::Task<void>");
            if (isVoidTask){
                result += "    co_return;\n";
            }

            result += "}";
        }
        return result;
    }

    //  "int a, string b"
    std::string generateParamString() const {
        std::string res;
        for (size_t i = 0; i < params.size(); ++i) {
            if (i > 0) res += ", ";
            res += vox_gen_param(params[i], false); //  
        }
        return res;
    }

    std::string toC() const override {
        if (isExtern || attributes.empty()) {
            std::string code = generateFuncCode(vox_safe_cpp_name(name));
            for (std::size_t i = 0; i < resolvedTargets.size(); ++i) {
                int order = (i < resolvedOrders.size()) ? resolvedOrders[i] : 0;
                code += "\n[[gnu::constructor]] static void vox_signal_connect_" + std::to_string(line) + "_" +
                        std::to_string(i) + "() { " + resolvedTargets[i] +
                        ".connect(&" + std::string(isModuleInline ? "" : "::") + vox_safe_cpp_name(name) +
                        ", " + std::to_string(order) + "); }";
            }
            return code;
        }

        std::string implName = vox_safe_cpp_name(name) + "_vox_impl_" + std::to_string(line);
        std::string implCode = generateFuncCode(implName);
        std::string decName  = attributes[0].name;

        // ============  wrapper  thunk ============
        std::string capture, callArgs;
        for (std::size_t i = 0; i < params.size(); ++i) {
            if (i > 0) { capture += ", "; callArgs += ", "; }
            capture  += params[i].name;
            callArgs += params[i].name;
        }
        std::string implCall = implName + "(" + callArgs + ")";

        // lambda 
        //   -  any   std::function
        //   -   
        std::string lambdaRet;
        if (decoratorAdapt.decParamIsAny) {
            lambdaRet = mapTypeToC(returnType);
        } else {
            lambdaRet = mapTypeToC(decoratorAdapt.decParamRet);
        }

        // lambda  body"""impl "
        std::string body;
        if (returnType == "void") {
            body = implCall + ";";                                    // impl 
        } else if (!decoratorAdapt.decParamIsAny &&
                decoratorAdapt.decParamRet == "void") {
            body = implCall + ";";                                    // 
        } else if (!decoratorAdapt.decParamIsAny &&
                decoratorAdapt.decParamRet == "any") {
            body = "return vox::Any(" + implCall + ");";              // 
        } else {
            body = "return " + implCall + ";";                        // 
        }

        std::string lambda = "[" + capture + "]() -> " + lambdaRet +
                            " { " + body + " }";

        // ============  ============
        std::string adaptedArg;
        if (decoratorAdapt.decParamIsAny) {
            //  any   std::function  Any
            // Any  IsStdFunction  _caller
            std::string fnType = "std::function<" + mapTypeToC(returnType) + "()>";
            adaptedArg = "vox::Any(" + fnType + "(" + lambda + "))";
        } else {
            //    lambda std::function
            adaptedArg = lambda;
        }

        // ============  wrapper ============
        std::string wrapper = mapTypeToC(returnType) + " " + vox_safe_cpp_name(name) +
                            "(" + generateParamString() + ") {\n";

        std::string decCall = decName + "(" + adaptedArg;
        for (const auto& arg : attributes[0].args) {
            decCall += ", " + arg->toC();
        }
        decCall += ")";

        if (returnType == "void") {
            wrapper += "    " + decCall + ";\n";
        } else if (decoratorAdapt.castReturn) {
            wrapper += "    return " + anyCastExpr(returnType, decCall) + ";\n";
        } else {
            wrapper += "    return " + decCall + ";\n";
        }
        wrapper += "}\n";

        return implCode + "\n" + wrapper;
    }

    // Any   cast CastNode::toC 
    static std::string anyCastExpr(const std::string& t, const std::string& expr) {
        if (t == "string") return "vox::vox_str(" + expr + ")";
        if (t == "int")    return "vox::vox_cast_int(" + expr + ")";
        if (t == "int64")  return "vox::vox_cast_int64(" + expr + ")";
        if (t == "int8")   return "static_cast<int8_t>(vox::vox_cast_int(" + expr + "))";
        if (t == "int16")  return "static_cast<int16_t>(vox::vox_cast_int(" + expr + "))";
        if (t == "int32")  return "static_cast<int32_t>(vox::vox_cast_int(" + expr + "))";
        if (t == "uint8")  return "static_cast<uint8_t>(vox::vox_cast_int(" + expr + "))";
        if (t == "uint16") return "static_cast<uint16_t>(vox::vox_cast_int(" + expr + "))";
        if (t == "uint32") return "static_cast<uint32_t>(vox::vox_cast_int(" + expr + "))";
        if (t == "uint64") return "static_cast<uint64_t>(vox::vox_cast_int64(" + expr + "))";
        if (t == "bool")   return "vox::vox_cast_bool(" + expr + ")";
        if (t == "char")   return "vox::vox_cast_char(" + expr + ")";
        if (t == "float")  return "vox::vox_cast_float(" + expr + ")";
        if (t == "double") return "vox::vox_cast_double(" + expr + ")";
        return "static_cast<" + mapTypeToC(t) + ">(" + expr + ")";
    }

    bool needsStringInclude() const override {
        if (returnType == "string") return true;
        for (const auto& p : params){
            if (p.type == "string") return true;
        }
        return body ? body->needsStringInclude() : false;
    }
    bool isTopLevelDefinition() const override { return true; }
};

class ExternBlockNode : public AstNode {
public:
    std::vector<AstNodePtr> decls;
    void add(AstNodePtr n){ decls.push_back(std::move(n)); }
    std::vector<std::string> publicExportedNames() const override {
        std::vector<std::string> names;
        for (const auto& d : decls){
            if (auto f = std::dynamic_pointer_cast<FunctionDeclNode>(d)){
                names.push_back(f->name);
            }
        }
        return names;
    }

    std::string toString() const override {
        return "Extern(" + std::to_string(decls.size()) + " decls)";
    }
    std::string toC() const override {
        std::string r;
        for (const auto& d : decls){
            r += d->toC();
            r += "\n";
        }
        return r;
    }
    bool isTopLevelDefinition() const override { return false; }  //  ProgramNode 
};

class NamespaceNode : public AstNode {
public:
    std::string name;
    bool isPrivate = false;
    bool importAll;
    bool isPlaceholder = false;                // 
    bool alreadyTypeChecked = false;           //  
    //   header  using namespace 
    bool parentNsPresent = false;
    //  from X using a, b;   public  using 
    //  from / using /
    std::string importDisplay;
    std::string sourceFile;
    int importLine = 0;
    std::vector<std::string> importNames;
    // Imports renamed by `using Old = Alias;`: the old short name is freed
    // for a later conflicting import and skipped by conflict checking.
    std::vector<std::string> renamedImportNames;
    // (original imported name, new local alias) pairs emitted as
    // `using Alias = module::Original;` in generated C++.
    std::vector<std::pair<std::string, std::string>> renamedImportAliases;
    std::vector<std::string> internalUsings;
    //   `from X using a;`  using X::a;
    std::vector<std::pair<std::string, std::string>> internalUsingNames;
    std::vector<AstNodePtr> statements;

    NamespaceNode(std::string n, bool all)
        : name(std::move(n)), importAll(all) {}

    void add(AstNodePtr node) { statements.push_back(std::move(node)); }

    std::vector<std::string> publicExportedNames() const override {
        if (isPrivate) return {};
        return {name};
    }
    //  main 
    // //
    static bool isDeferredModuleVar(const VariableDeclNode& var) {
        std::string t = var.typeName;
        auto cut = t.find_first_of("<?[ ");
        if (cut != std::string::npos) t = t.substr(0, cut);
        auto p = t.rfind("::");
        if (p != std::string::npos) t = t.substr(p + 2);
        auto d = t.rfind('.');
        if (d != std::string::npos) t = t.substr(d + 1);
        //  namespace /
        if (t == "int" || t == "int8_t" || t == "int16_t" || t == "int32_t" ||
            t == "int64_t" || t == "uint8_t" || t == "uint16_t" || t == "uint32_t" ||
            t == "uint64_t" || t == "bool" || t == "char" || t == "float" ||
            t == "double" || t == "string" || t == "void") return false;
        if (vox_enum_type_names().count(t) > 0) return false;
        return true;
    }
    static std::string deferredModuleType(const VariableDeclNode& var) {
        std::string t = mapTypeToC(var.typeName);
        if (var.typeName == "any") t = "vox::Any";
        if (var.isReactive) t = "vox::Reactive<" + t + ">";
        return t;
    }
    bool isPrivateTopLevel() const override { return isPrivate; }

    std::string toString() const override {
        return "Namespace(" + name + (importAll ? ".*" : "") + ")";
    }

    //  header include
    void collectIncludes(std::string& out) const {
        for (const auto& s : statements){
            if (s->isHeaderInclude()){
                out += s->headerIncludeLine() + "\n";
            } else if (auto ns = std::dynamic_pointer_cast<NamespaceNode>(s)){
                ns->collectIncludes(out);   // <-- 
            }
        }
    }

    std::string toCHeader() const {
        std::string r = "namespace " + name + " {\n";
        r += "void __vox_init_ns_" + name + "();\n";
        if (name.rfind("vox_mod_", 0) == 0) {
            auto pos = name.rfind('_');
            if (pos != std::string::npos && pos > 8 && parentNsPresent) {
                r += "using namespace " + name.substr(0, pos) + ";\n";
            }
        }
        for (const auto& un : internalUsingNames){
            r += "using " + un.first + "::" + un.second + ";\n";
        }
        VoxExternalMethodsScope scope(true);
        for (const auto& s : statements){
            if (s->isHeaderInclude()) continue;
            std::string cn;
            if (auto sub = std::dynamic_pointer_cast<NamespaceNode>(s)){
                if (sub->isPlaceholder) r += "    using namespace " + sub->name + ";\n";
                else r += sub->toCHeader() + "\n";
            } else if (s->isClassLike(cn)){
                r += s->toC() + "\n";
            } else if (std::dynamic_pointer_cast<EnumNode>(s) ||
                       std::dynamic_pointer_cast<ExternBlockNode>(s)){
                r += s->toC() + "\n";
            } else if (auto fn = std::dynamic_pointer_cast<FunctionDeclNode>(s)){
                if (!fn->isExtern){
                    if (!fn->templateParams.empty()) r += fn->toC() + "\n";
                    else r += "    " + fn->toCDecl() + "\n";
                }
            } else if (auto var = std::dynamic_pointer_cast<VariableDeclNode>(s)){
                if (isDeferredModuleVar(*var)) {
                    std::string t = deferredModuleType(*var);
                    std::string cq = var->isConst ? "const " : "";
                    for (const auto& n : var->names){
                        r += "    extern " + cq + t + "& vox_g_" + n + ";\n";
                        r += "    extern " + cq + t + "& " + n + ";\n";
                    }
                } else {
                    r += "    " + s->toCExtern();
                }
            } else if (std::dynamic_pointer_cast<SignalDeclNode>(s)){
                r += s->toC() + "\n";
            }
        }
        r += "}\n";
        return r;
    }

    std::string toCImpl() const override {
        std::string r = "namespace " + name + " {\n";
        for (const auto& un : internalUsingNames){
            r += "using " + un.first + "::" + un.second + ";\n";
        }
        std::string initBody;
        for (const auto& s : statements){
            if (s->isHeaderInclude()) continue;
            std::string cn;
            if (auto sub = std::dynamic_pointer_cast<NamespaceNode>(s)){
                if (sub->isPlaceholder) continue;
                r += sub->toCImpl() + "\n";
            } else if (s->isClassLike(cn)){
                r += s->toCImpl() + "\n";
            } else if (auto fn = std::dynamic_pointer_cast<FunctionDeclNode>(s)){
                if (!fn->isExtern && fn->body && fn->templateParams.empty()) r += fn->toC() + "\n";
            } else if (auto var = std::dynamic_pointer_cast<VariableDeclNode>(s)){
                if (isDeferredModuleVar(*var)) {
                    std::string t = deferredModuleType(*var);
                    std::string cq = var->isConst ? "const " : "";
                    for (std::size_t i = 0; i < var->names.size(); ++i){
                        const std::string& n = var->names[i];
                        std::string st = "__vox_storage_" + n;
                        r += "alignas(" + t + ") static unsigned char " + st +
                             "[sizeof(" + t + ")];\n";
                        r += cq + t + "& vox_g_" + n +
                             " = *reinterpret_cast<" + t + "*>(" + st + ");\n";
                        r += cq + t + "& " + n + " = vox_g_" + n + ";\n";
                        std::string val = (i < var->values.size() && var->values[i])
                            ? var->values[i]->toC() : (t + "{}");
                        initBody += "    new (" + st + ") " + t + "(" + val + ");\n";
                    }
                } else {
                    r += var->toC() + "\n";
                }
            } else if (!s->isTopLevelDefinition() &&
                       !std::dynamic_pointer_cast<ExternBlockNode>(s)) {
                initBody += s->toC() + "\n";
            }
        }
        r += "void __vox_init_ns_" + name + "() {\n" + initBody + "}\n";
        r += "}\n";
        return r;
    }

    std::string toC(bool skipIncludes) const override {
        VoxCodegenSourceScope sourceScope(sourceFile, "");
        //  placeholder using namespace namespace X { }
        if (isPlaceholder){
            return "using namespace " + name + ";\n";
        }

        std::string r;

        if (!skipIncludes){
            std::string includes;
            collectIncludes(includes);
            if (!includes.empty()){
                r += includes + "\n";
            }
        }

        r += "namespace " + name + " {\n";

        for (const auto& u : internalUsings){
            r += "using namespace " + u + ";\n";
        }
        for (const auto& un : internalUsingNames){
            r += "using " + un.first + "::" + un.second + ";\n";
        }

        //   C++  ABI / using 
        std::string privNs = "vox_priv_";
        for (char c : name) privNs += (std::isalnum((unsigned char)c) || c == '_') ? c : '_';

        bool hasPrivate = false;
        for (const auto& s : statements){
            if (s->isPrivateTopLevel()) { hasPrivate = true; break; }
        }

        auto emitFuncForward = [&](const FunctionDeclNode* fn) {
            std::string out;
            bool hasVariadic = false;
            for (const auto& p : fn->params){
                if (p.isVariadic){ hasVariadic = true; break; }
            }
            if (!fn->templateParams.empty() || hasVariadic){
                out += "template <";
                bool first = true;
                for (const auto& tp : fn->templateParams){
                    if (!first) out += ", ";
                    first = false;
                    out += "typename " + tp;
                }
                if (hasVariadic){
                    if (!first) out += ", ";
                    out += "typename... __VoxVariadic";
                }
                out += ">\n";
            }
            out += mapTypeToC(fn->returnType) + " " + vox_safe_cpp_name(fn->name) + "(";
            for (std::size_t i = 0; i < fn->params.size(); ++i){
                if (i > 0) out += ", ";
                const Param& p = fn->params[i];
                if (p.isVariadic) out += "__VoxVariadic...";
                else              out += vox_gen_param(p, false);
            }
            out += ");\n";
            return out;
        };

        if (hasPrivate){
            r += "namespace " + privNs + " {\nnamespace {\n";
            for (const auto& s : statements){
                if (!s->isPrivateTopLevel()) continue;
                std::string decl = s->forwardDecl();
                if (!decl.empty()) r += decl + "\n";
            }
            for (const auto& s : statements){
                auto fn = std::dynamic_pointer_cast<FunctionDeclNode>(s);
                if (!fn || !fn->isPrivate || fn->isExtern || !fn->body) continue;
                r += emitFuncForward(fn.get());
            }
            r += "} // anonymous\n}\n";
            r += "using namespace " + privNs + ";\n";
        }

        //   public class 
        for (const auto& s : statements){
            if (s->isPrivateTopLevel()) continue;
            std::string decl = s->forwardDecl();
            if (!decl.empty()){
                r += decl + "\n";
            }
        }

        //   public 
        for (const auto& s : statements){
            auto fn = std::dynamic_pointer_cast<FunctionDeclNode>(s);
            if (!fn) continue;
            if (fn->isPrivate || fn->isExtern || !fn->body) continue;
            r += emitFuncForward(fn.get());
        }

        r += "\n";

        //   Debug.log
        std::string initBody;
        for (const auto& s : statements){
            if (s->isHeaderInclude()) continue;
            if (s->isPrivateTopLevel()){
                if (auto pv = std::dynamic_pointer_cast<VariableDeclNode>(s)){
                    if (isDeferredModuleVar(*pv)) {
                        std::string t = deferredModuleType(*pv);
                        std::string cq = pv->isConst ? "const " : "";
                        r += "namespace " + privNs + " {\nnamespace {\n";
                        for (std::size_t i = 0; i < pv->names.size(); ++i){
                            const std::string& n = pv->names[i];
                            std::string st = "__vox_storage_" + n;
                            r += "alignas(" + t + ") static unsigned char " + st +
                                 "[sizeof(" + t + ")];\n";
                            r += cq + t + "& vox_g_" + n +
                                 " = *reinterpret_cast<" + t + "*>(" + st + ");\n";
                            r += cq + t + "& " + n + " = vox_g_" + n + ";\n";
                            std::string val = (i < pv->values.size() && pv->values[i])
                                ? pv->values[i]->toC() : (t + "{}");
                            initBody += "    new (" + st + ") " + t + "(" + val + ");\n";
                        }
                        r += "} // anonymous\n}\n";
                        continue;
                    }
                }
                r += "namespace " + privNs + " {\nnamespace {\n";
                r += s->toC();
                r += "\n} // anonymous\n}\n";
                continue;
            }
            if (auto ns = std::dynamic_pointer_cast<NamespaceNode>(s)){
                r += ns->toC(true) + "\n";   // <--  include
            } else if (auto var = std::dynamic_pointer_cast<VariableDeclNode>(s)){
                if (isDeferredModuleVar(*var)) {
                    std::string t = deferredModuleType(*var);
                    std::string cq = var->isConst ? "const " : "";
                    for (std::size_t i = 0; i < var->names.size(); ++i){
                        const std::string& n = var->names[i];
                        std::string st = "__vox_storage_" + n;
                        r += "alignas(" + t + ") static unsigned char " + st +
                             "[sizeof(" + t + ")];\n";
                        r += cq + t + "& vox_g_" + n +
                             " = *reinterpret_cast<" + t + "*>(" + st + ");\n";
                        r += cq + t + "& " + n + " = vox_g_" + n + ";\n";
                        std::string val = (i < var->values.size() && var->values[i])
                            ? var->values[i]->toC() : (t + "{}");
                        initBody += "    new (" + st + ") " + t + "(" + val + ");\n";
                    }
                } else {
                    r += s->toC() + "\n";
                }
            } else if (s->isTopLevelDefinition() ||
                       std::dynamic_pointer_cast<ExternBlockNode>(s)) {
                r += s->toC() + "\n";
            } else {
                initBody += s->toC() + "\n";
            }
        }

        r += "void __vox_init_ns_" + name + "() {\n";
        r += initBody;
        r += "}\n";
        r += "}\n";

        if (importAll){
            // Do NOT use `using namespace name;`: that would also expose
            // private declarations and can make C++ ambiguous when two
            // modules contain a same-named private helper. Import public
            // top-level declarations one by one instead.
            std::set<std::string> publicNames;
            for (const auto& s : statements){
                // C++ using-declaration  namespace namespace
                // 
                if (std::dynamic_pointer_cast<NamespaceNode>(s)) continue;
                for (const auto& n : s->publicExportedNames()) publicNames.insert(n);
            }
            for (const auto& n : publicNames){
                std::string alias;
                for (const auto& ra : renamedImportAliases) {
                    if (ra.first == n) { alias = ra.second; break; }
                }
                if (!alias.empty()) {
                    r += "using " + alias + " = " + name + "::" + n + ";\n";
                    continue;
                }
                r += "using " + name + "::" + n + ";\n";
            }
        } else if (!importNames.empty()){
            //  from X using a, b;  
            for (const auto& n : importNames){
                std::string alias;
                for (const auto& ra : renamedImportAliases) {
                    if (ra.first == n) { alias = ra.second; break; }
                }
                if (!alias.empty()) {
                    r += "using " + alias + " = " + name + "::" + n + ";\n";
                    continue;
                }
                r += "using " + name + "::" + n + ";\n";
            }
        }
        return r;
    }

    std::string toC() const override {
        return toC(false);
    }

    bool needsStringInclude() const override {
        for (const auto& s : statements){
            if (s->needsStringInclude()) return true;
        }
        return false;
    }

    bool isTopLevelDefinition() const override { return true; }
};

// ===================== try / catch / finally / break / continue / switch =====================
struct CatchClause {
    std::string exceptionType;              //  "ValueException"
    std::string variableName;               // 
    std::shared_ptr<BlockNode> body;        // catch 
};

class TryNode : public AstNode {
public:
    std::shared_ptr<BlockNode> tryBody;
    std::vector<CatchClause> catches;
    std::shared_ptr<BlockNode> finallyBody;

    TryNode(std::shared_ptr<BlockNode> tb,
            std::vector<CatchClause> cs,
            std::shared_ptr<BlockNode> fb)
        : tryBody(std::move(tb)),
          catches(std::move(cs)),
          finallyBody(std::move(fb)) {}

    std::string toString() const override {
        std::string r = "Try { " + (tryBody ? tryBody->toString() : "") + " }";
        for (const auto& c : catches){
            r += " Catch(" + c.exceptionType;
            if (!c.variableName.empty()) r += " " + c.variableName;
            r += ") { " + (c.body ? c.body->toString() : "") + " }";
        }
        if (finallyBody){
            r += " Finally { " + finallyBody->toString() + " }";
        }
        return r;
    }

    std::string toC() const override {
        VoxHotStmtDisableScope hotDisable;
        std::string tryPart = "try {\n";
        if (tryBody) tryPart += tryBody->toC();
        tryPart += "}";
        for (const auto& c : catches){
            //   vox::  vox:: 
            std::string catchType = c.exceptionType;
            if (vox_is_builtin_exception_name(catchType)){
                std::string shortName = catchType;
                auto pos = shortName.rfind("::");
                if (pos != std::string::npos) shortName = shortName.substr(pos + 2);
                pos = shortName.rfind('.');
                if (pos != std::string::npos) shortName = shortName.substr(pos + 1);
                catchType = "vox::" + shortName;
            } else {
                catchType = mapTypeToC(catchType);
            }
            tryPart += " catch (const " + catchType + "& " + c.variableName + ") {\n";
            tryPart += c.body->toC();
            tryPart += "}";
        }

        if (!finallyBody){
            return tryPart;
        }

        //   {}  finally 
        std::string fb = "{\n" + finallyBody->toC() + "}\n";

        //   catch try tryBody  try
        if (catches.empty()){
            std::string r;
            r += "try {\n";
            if (tryBody) r += tryBody->toC();
            r += "} catch (...) {\n";
            r += fb;
            r += "    throw;\n";
            r += "}\n";
            r += fb;
            return r;
        }

        //   catch try
        std::string r;
        r += "try {\n";
        r += "    " + tryPart + "\n";
        r += "} catch (...) {\n";
        r += fb;
        r += "    throw;\n";
        r += "}\n";
        r += fb;
        return r;
    }

    bool needsStringInclude() const override {
        if (tryBody && tryBody->needsStringInclude()) return true;
        for (const auto& c : catches){
            if (c.body && c.body->needsStringInclude()) return true;
        }
        return finallyBody ? finallyBody->needsStringInclude() : false;
    }
};

class BreakNode : public AstNode {
public:
    int line = 0;
    explicit BreakNode(int srcLine = 0) : line(srcLine) {}
    std::string toString() const override { return "Break()"; }
    std::string toC() const override { return "break;"; }
};

class ContinueNode : public AstNode {
public:
    int line = 0;
    explicit ContinueNode(int srcLine = 0) : line(srcLine) {}
    std::string toString() const override { return "Continue()"; }
    std::string toC() const override { return "continue;"; }
};

struct SwitchCase {
    AstNodePtr value;                       // case nullptr = default
    AstNodePtr whenCond;                    //  when 
    std::shared_ptr<BlockNode> body;
    std::string typeCase;                   // non-empty: `case Type:` runtime type match
};

class SwitchNode : public AstNode {
public:
    AstNodePtr expr;
    std::vector<SwitchCase> cases;
    int line = 0;

    SwitchNode(AstNodePtr e, std::vector<SwitchCase> c, int srcLine = 0)
        : expr(std::move(e)), cases(std::move(c)), line(srcLine) {}

    std::string toString() const override {
        std::string r = "Switch(" + (expr ? expr->toString() : "") + ") {";
        for (const auto& c : cases){
            r += c.value ? " Case(" + c.value->toString() + ")" : " Default";
            r += " { " + (c.body ? c.body->toString() : "") + " }";
        }
        r += " }";
        return r;
    }

    std::string toC() const override {
        std::string r = "{\n";
        r += "    auto _vox_switch_val = " + (expr ? expr->toC() : "0") + ";\n";
        bool first = true;
        const SwitchCase* defaultCase = nullptr;

        for (const auto& c : cases) {
            if (c.value || !c.typeCase.empty()) {
                r += first ? "    if (" : "    else if (";
                first = false;
                if (!c.typeCase.empty()) {
                    r += "vox::vox_is_type_ex(_vox_switch_val, \"" + escapeCString(voxTagOfTypeName(c.typeCase)) + "\")";
                } else {
                    // 
                    r += "vox::vox_truthy(_vox_switch_val == " + c.value->toC() + ")";
                }
                
                //  when 
                if (c.whenCond) {
                    r += " && vox::vox_truthy(" + c.whenCond->toC() + ")";
                }
                
                r += ") {\n";
                if (c.body) r += c.body->toC();
                r += "    }\n";
            } else {
                defaultCase = &c;
            }
        }

        if (defaultCase) {
            if (defaultCase->whenCond) {
                r += first ? "    if (" : "    else if (";
                r += "vox::vox_truthy(" + defaultCase->whenCond->toC() + ")";
                r += ") {\n";
            } else {
                r += first ? "    {\n" : "    else {\n";
            }
            if (defaultCase->body) r += defaultCase->body->toC();
            r += "    }\n";
        }
        r += "}\n";
        return r;
    }

    bool needsStringInclude() const override {
        if (expr && expr->needsStringInclude()) return true;
        for (const auto& c : cases){
            if (!c.typeCase.empty()) return true;
            if (c.value && c.value->needsStringInclude()) return true;
            if (c.whenCond && c.whenCond->needsStringInclude()) return true;
            if (c.body && c.body->needsStringInclude()) return true;
        }
        return false;
    }
};

// ===================== with =====================
class WithNode : public AstNode {
public:
    std::string typeName;                 //  = auto
    std::string varName;                  // 
    AstNodePtr init;                      // 
    std::shared_ptr<BlockNode> body;
    int line = 0;                         //  

    WithNode(std::string t, std::string v, AstNodePtr i, std::shared_ptr<BlockNode> b, int ln = 0)
        : typeName(std::move(t)), varName(std::move(v)),
          init(std::move(i)), body(std::move(b)), line(ln) {}  //  

    std::string toString() const override {
        return "With(" + varName + ") { "
             + (body ? body->toString() : "") + " }";
    }

    std::string toC() const override {
        std::string v = varName;
        std::string guard;
        
        std::string r = "{\n";
        if (!v.empty()) {
            //  
            guard = "_VoxWithGuard_" + v;
            std::string declType = typeName.empty() ? "auto" : mapTypeToC(typeName);
            r += "    " + declType + " " + v + " = " + (init ? init->toC() : "{}") + ";\n";
            r += "    struct " + guard + " {\n";
            r += "        decltype(" + v + ")& _obj;\n";
            r += "        " + guard + "(decltype(" + v + ")& o) : _obj(o) { vox::vox_with_object(_obj)._startWith_(); }\n";
            r += "        ~" + guard + "() { vox::vox_with_object(_obj)._endWith_(); }\n";
            r += "    } _wg_" + v + "{" + v + "};\n";
        } else {
            //   auto&& 
            //    lvalue ( draw) rvalue ( new Draw())
            v = "_vox_with_obj";
            guard = "_VoxWithGuard_" + v;
            r += "    auto&& " + v + " = " + (init ? init->toC() : "{}") + ";\n";
            r += "    struct " + guard + " {\n";
            r += "        decltype(" + v + ")& _obj;\n";
            r += "        " + guard + "(decltype(" + v + ")& o) : _obj(o) { vox::vox_with_object(_obj)._startWith_(); }\n";
            r += "        ~" + guard + "() { vox::vox_with_object(_obj)._endWith_(); }\n";
            r += "    } _wg_" + v + "{" + v + "};\n";
        }

        if (body) r += body->toC();
        r += "}\n";
        return r;
    }

    bool needsStringInclude() const override {
        if (init && init->needsStringInclude()) return true;
        return body ? body->needsStringInclude() : false;
    }
};

class AwaitNode : public AstNode {
public:
    AstNodePtr expr;
    int line = 0;

    AwaitNode(AstNodePtr e, int srcLine = 0) : expr(std::move(e)), line(srcLine) {}

    std::string toString() const override {
        return "Await(" + (expr ? expr->toString() : "") + ")";
    }
    std::string toC() const override {
        return "(co_await " + (expr ? expr->toC() : "") + ")";
    }
    bool needsStringInclude() const override {
        return expr ? expr->needsStringInclude() : false;
    }
};

// =====================  =====================
struct ClassField {
    std::string access;
    bool isStatic;
    bool isConst = false;
    bool isReactive = false;
    std::string typeName;
    std::string name;
    AstNodePtr init;
    std::optional<ConstraintSet> constraint;
    std::shared_ptr<VarAccessSpec> accessor;
    int line = 0;
};

struct ClassMethod {
    std::string access;
    bool isStatic;
    bool isOverride;
    bool isCtor;
    bool isDtor = false;              //  _del_
    bool isAbstract = false;         //  
    bool isConst = false;
    bool hasBody = false;
    std::string returnType;
    std::string name;
    std::vector<Param> params;
    std::shared_ptr<BlockNode> body;
    std::vector<std::string> subscribesTo;         // "self.e" / "super.e" / "e"
    std::vector<std::string> subscribesToShort;    //  "e"
    std::vector<std::vector<Param>> subscribesToParams;
    int line = 0;
};

struct ClassSignal {
    std::string access;
    std::string name;
    std::vector<Param> params;
    int line = 0;
};

struct FriendPermission {
    bool read = true;
    bool write = true;
};

class ClassNode : public AstNode {
public:
    std::vector<Attribute> attributes;
    std::string name;
    std::vector<std::string> bases;
    std::vector<bool> baseIsInterface;      //   bases 
    std::vector<bool> baseIsVirtual;        // diamond-relevant user class bases use C++ virtual inheritance
    std::vector<ClassField> fields;
    std::vector<ClassSignal> signals;
    std::vector<ClassMethod> methods;
    std::map<std::string, std::pair<int, int>> appendFriendLocations;
    bool isStruct = false;
    bool isInterface = false;
    bool isAbstract = false;         // 
    bool isPrivate = false;
    bool isCanAppend = false;   //  
    bool isAppend = false;      //   append 
    int line = 0;                    // 
    std::vector<std::string> templateParams;   // 

    bool allowAppendFriend = false;                // friend append;
    std::set<std::string> appendFriendMethods;      // friend heal, restoreMp;
    std::map<std::string, FriendPermission> appendFriendPermissions; // name or "*" -> read/write
    std::vector<std::string> friendDecls;           //  C++ friend 

    ClassNode() = default;
    ClassNode(std::string n, std::vector<std::string> b, int srcLine = 0)
        : name(std::move(n)), bases(std::move(b)), line(srcLine) {}

    bool isClassLike(std::string& outName) const override {
        outName = name;
        return true;
    }

    std::vector<std::string> publicExportedNames() const override {
        if (isPrivate) return {};
        return {name};
    }
    bool isPrivateTopLevel() const override { return isPrivate; }

    std::string toString() const override {
        std::string r = "Class(" + name;
        if (!bases.empty()){
            r += " extends ";
            for (std::size_t i = 0; i < bases.size(); ++i){
                if (i > 0) r += ",";
                r += bases[i];
            }
        }
        r += ")";
        return r;
    }

    std::string toC() const override {
        //    
        bool anyFieldConstraint = false;
        for (const auto& f : fields){
            if (f.constraint.has_value()){ anyFieldConstraint = true; break; }
        }

        // ========== interface ==========
        if (isInterface) {
            std::string r;
            if (!templateParams.empty()){
                r += "template <";
                for (std::size_t i = 0; i < templateParams.size(); ++i){
                    if (i > 0) r += ", ";
                    r += "typename " + templateParams[i];
                }
                r += ">\n";
            }
            r += "class " + name;
            if (!bases.empty()){
                r += " : ";
                for (std::size_t i = 0; i < bases.size(); ++i){
                    if (i > 0) r += ", ";
                    bool isIface = (i < baseIsInterface.size()) ? baseIsInterface[i] : true;
                    if (isIface) r += "virtual public " + bases[i];
                    else         r += "public " + bases[i];
                }
            }
            r += " {\npublic:\n";
            r += "    virtual ~" + name + "() = default;\n\n";
            r += "    " + name + "(vox::NoInit) {}\n\n";
            for (const auto& m : methods){
                r += "    virtual " + mapTypeToC(m.returnType) + " " + m.name + "(";
                for (std::size_t i = 0; i < m.params.size(); ++i){
                    if (i > 0) r += ", ";
                    r += mapTypeToC(m.params[i].type) + " " + m.params[i].name;
                    if (m.params[i].defaultValue){
                        r += " = " + m.params[i].defaultValue->toC();
                    }
                }
                r += ") const = 0;\n"; //   const
            }
            r += "\n    virtual vox::String vox_type_name() const { return \"" + name + "\"; }\n";
            r += "    virtual bool vox_is_type(const vox::String& t) const {\n";
            r += "        if (t == \"" + name + "\") return true;\n";
            for (std::size_t i = 0; i < bases.size(); ++i){
                if ((i < baseIsInterface.size()) ? baseIsInterface[i] : true) {
                    r += "        if (" + bases[i] + "::vox_is_type(t)) return true;\n";
                }
            }
            r += "        return false;\n    }\n";
            r += "    virtual bool vox_reflect_has(const std::string& __vox_name) const {\n";
            for (const auto& b : bases) {
                r += "        if (" + b + "::vox_reflect_has(__vox_name)) return true;\n";
            }
            {
                std::set<std::string> reflNames;
                for (const auto& f : fields) if (f.access == "public") reflNames.insert(f.name);
                for (const auto& m : methods) if (m.access == "public") reflNames.insert(m.name);
                if (reflNames.empty()) {
                    r += "        return false;\n";
                } else {
                    r += "        return ";
                    bool firstRefl = true;
                    for (const auto& n : reflNames) {
                        if (!firstRefl) r += " || ";
                        firstRefl = false;
                        r += "__vox_name == \"" + escapeCString(n) + "\"";
                    }
                    r += ";\n";
                }
            }
            r += "    }\n";
            r += "    virtual bool vox_reflect_read(const std::string&, vox::Any&) const { return false; }\n";
            r += "    virtual bool vox_reflect_write(const std::string&, const vox::Any&) const { return false; }\n";
            r += "    virtual bool vox_reflect_call(const std::string&, const std::vector<vox::Any>&, vox::Any&) const { return false; }\n";

            //   
            bool isExceptionClass = false;
            for (const auto& b : bases){
                if (b == "Exception" || b == "vox::Exception") {
                    isExceptionClass = true;
                    break;
                }
            }
            
            if (isExceptionClass) {
                r += "public:\n";
                r += "    " + name + "() : vox::Exception() {}\n";
                r += "    " + name + "(vox::NoInit) : vox::Exception(vox::NoInit()) {}\n";
                r += "    " + name + "(std::string t, std::string m) : vox::Exception(std::move(t), std::move(m)) {}\n";
                r += "    " + name + "(std::string t, std::string m, std::string p, std::string c, int l) : vox::Exception(std::move(t), std::move(m), std::move(p), std::move(c), l) {}\n";
                //   raise  11 
                r += "    " + name + "(std::string t, std::string m, std::string p, std::string sl, int l, int c1, int l1, int c2, int l2, std::map<std::string, std::string> loc, std::string fn) : vox::Exception(std::move(t), std::move(m), std::move(p), std::move(sl), l, c1, l1, c2, l2, std::move(loc), std::move(fn)) {}\n\n";
                
                // 
                r += "    virtual bool vox_is_type(const std::string& t) const { return t == \"" + name + "\" || vox::Exception::vox_is_type(t); }\n\n";
            }

            r += "};";
            
            return r;
        }

        //  append    other
        if (isAppend) {
            std::string r;
            auto emitSignature = [&](const ClassMethod& m, bool withDefaults){
                std::string rt = m.returnType.empty() ? "void" : mapTypeToC(m.returnType);
                std::string s = rt + " " + name + "_" + m.name
                              + "(" + mapTypeToC(name) + "& other";
                for (const auto& p : m.params){
                    s += ", ";
                    if (p.isRef) s += mapTypeToC(p.type) + "& ";
                    else         s += mapTypeToC(p.type) + " ";
                    s += p.name;
                    if (withDefaults && p.defaultValue){
                        s += " = " + p.defaultValue->toC();
                    }
                }
                s += ")";
                return s;
            };
            for (const auto& m : methods){
                if (m.isCtor || m.isDtor || m.isOverride) continue;
                r += emitSignature(m, false) + ";\n";
            }
            r += "\n";
            for (const auto& m : methods){
                if (m.isCtor || m.isDtor || m.isOverride) continue;
                r += emitSignature(m, true) + " {\n";
                if (m.body) {
                    VoxCodegenFunctionScope codegenScope(name + "." + m.name);
                    bool oldVoidRet = vox_codegen_void_return();
                    if (m.name == "_init_" || m.name == "_del_") vox_codegen_void_return() = true;
                    {
                        std::string bodyCode = m.body->toC();
                        if (m.name == "_init_" || m.name == "_del_") {
                            const std::string selfRet = "return (*this);";
                            std::size_t p = 0;
                            while ((p = bodyCode.find(selfRet, p)) != std::string::npos) {
                                bodyCode.replace(p, selfRet.size(), "return;");
                                p += 7;
                            }
                        }
                        r += bodyCode;
                    }
                    vox_codegen_void_return() = oldVoidRet;
                }
                r += "}\n\n";
            }
            return r;
        }

        std::string r;
        //  
        if (!templateParams.empty()){
            r += "template <";
            for (std::size_t i = 0; i < templateParams.size(); ++i){
                if (i > 0) r += ", ";
                r += "typename " + templateParams[i];
            }
            r += ">\n";
        }
        const bool voxSelfShared = vox_is_shared_owned(name);
        r += "class " + name;
        if (!bases.empty()){
            r += " : ";
            for (std::size_t i = 0; i < bases.size(); ++i){
                if (i > 0) r += ", ";
                bool isIface = (i < baseIsInterface.size()) ? baseIsInterface[i] : false;
                bool isVirtual = isIface ||
                    (i < baseIsVirtual.size() && baseIsVirtual[i]);
                if (isVirtual){
                    r += "virtual public " + bases[i];
                } else {
                    r += "public " + bases[i];
                }
            }
        }
        if (voxSelfShared) {
            r += (bases.empty() ? " : " : ", ");
            r += "public std::enable_shared_from_this<" + name + ">";
        }
        r += " {\n";

        // ========== public  ==========
        r += "public:\n";
        if (voxSelfShared) {
            // Passing `self` as a value argument (e.g. list.add(self)) needs
            // the owning shared_ptr, not the raw `(*this)` object.
            r += "    std::shared_ptr<" + name + "> _vox_self_shared_() const {\n";
            r += "        auto w = std::enable_shared_from_this<" + name + ">::weak_from_this();\n";
            r += "        if (auto sp = w.lock()) return std::const_pointer_cast<" + name + ">(sp);\n";
            r += "        // During _init_ the shared_ptr is not fully constructed yet, and\n";
            r += "        // during ~T() the weak reference has already expired.  A non-owning\n";
            r += "        // alias is enough for list.add(self)/list.remove(self).\n";
            r += "        return std::shared_ptr<" + name + ">(const_cast<" + name + "*>(this), [](" + name + "*) {});\n";
            r += "    }\n\n";
        }

        //   _del_
        bool hasDtor = false;
        for (const auto& m : methods){
            if (m.isDtor){ hasDtor = true; break; }
        }
        bool hasDtorDef = false;
        for (const auto& m : methods) if (m.isDtor && m.body) { hasDtorDef = true; break; }
        if (hasDtorDef) {
            // State guard shared by the C++ destructor and explicit
            // `delete self` / `obj._del_()`: user cleanup runs exactly once.
            r += "    mutable bool _vox_destroyed_ = false;\n\n";
        }
        if (hasDtor){
            if (vox_codegen_external_methods() && hasDtorDef) r += "    virtual ~" + name + "();\n\n";
            else if (hasDtorDef) r += "    virtual ~" + name + "() { _del_(); }\n\n";
            else r += "    virtual ~" + name + "() = default;\n\n";
        } else {
            r += "    virtual ~" + name + "() = default;\n\n";
        }
        if (hasDtorDef) {
            r += "    void _vox_destroy_() const { _del_(); }\n\n";
        }

        // ====================  ====================
        if (hasDtor) {
            // 
            r += "    " + name + "(const " + name + "&) = delete;\n\n";
            r += "    " + name + "(" + name + "&& other) noexcept {\n";
            for (const auto& f : fields){
                if (f.isStatic) continue;
                r += "        this->" + f.name + " = std::move(other." + f.name + ");\n";
                //   decltype  List  int  -1 
                r += "        other." + f.name + " = decltype(other." + f.name + "){};\n"; 
            }
            for (const auto& s : signals){
                r += "        this->" + s.name + " = std::move(other." + s.name + ");\n";
            }
            for (const auto& b : bases){
                r += "        " + b + "::operator=(std::move(other));\n";
            }
            r += "    }\n\n";
            
            r += "    " + name + "& operator=(const " + name + "&) = delete;\n\n";
            r += "    " + name + "& operator=(" + name + "&& other) noexcept {\n";
            r += "        if (this != &other) {\n";
            r += "            _del_();\n"; // 
            r += "            _vox_destroyed_ = false;\n";
            for (const auto& f : fields){
                if (f.isStatic) continue;
                r += "            this->" + f.name + " = std::move(other." + f.name + ");\n";
                //   
                r += "            other." + f.name + " = decltype(other." + f.name + "){};\n"; 
            }
            for (const auto& s : signals){
                r += "            this->" + s.name + " = std::move(other." + s.name + ");\n";
            }
            for (const auto& b : bases){
                r += "            " + b + "::operator=(std::move(other));\n";
            }
            r += "        }\n";
            r += "        return *this;\n";
            r += "    }\n\n";
        } else {
            // 
            r += "    " + name + "(const " + name + "& other)";
            std::vector<std::string> initList;
            for (const auto& f : fields){
                if (f.isStatic) continue;
                initList.push_back(f.name + "(other." + f.name + ")");
            }
            for (const auto& s : signals){
                initList.push_back(s.name + "(other." + s.name + ")");
            }
            for (std::size_t i = 0; i < bases.size(); ++i){
                initList.push_back(bases[i] + "(other)");
            }
            if (!initList.empty()){
                r += "\n        : ";
                for (std::size_t i = 0; i < initList.size(); ++i){
                    if (i > 0) r += ",\n          ";
                    r += initList[i];
                }
                r += "\n    ";
            }
            std::set<std::string> subscribedSigs;
            for (const auto& m : methods){
                if (m.isCtor) continue;
                for (const auto& sn : m.subscribesToShort) subscribedSigs.insert(sn);
            }
            if (subscribedSigs.empty()){
                r += "{}\n\n";
            } else {
                r += "{\n";
                for (const auto& sn : subscribedSigs){
                    r += "        this->" + sn + "._handlers.clear();\n";
                }
                for (const auto& m : methods){
                    if (m.isCtor) continue;
                    for (std::size_t si = 0; si < m.subscribesToShort.size(); ++si){
                        const std::string& shortName = m.subscribesToShort[si];
                        const auto& params = (si < m.subscribesToParams.size()) ? m.subscribesToParams[si] : std::vector<Param>{};
                        std::string lambdaArgs, callArgs;
                        for (std::size_t k = 0; k < params.size(); ++k){
                            if (k > 0){ lambdaArgs += ", "; callArgs += ", "; }
                            lambdaArgs += mapTypeToC(params[k].type) + " " + params[k].name;
                            callArgs += params[k].name;
                        }
                        r += "        this->" + shortName + ".connect([this](" + lambdaArgs + ") {\n";
                        r += "            this->" + m.name + "(" + callArgs + ");\n";
                        r += "        });\n";
                    }
                }
                r += "    }\n\n";
            }
            
            bool hasConstField = false;
            for (const auto& f : fields){
                if (f.isConst && !f.isStatic){ hasConstField = true; break; }
            }
            if (hasConstField){
                r += "    " + name + "& operator=(const " + name + "&) = delete;\n\n";
            } else {
                r += "    " + name + "& operator=(const " + name + "& other) {\n";
                r += "        if (this != &other) {\n";
                for (const auto& f : fields){
                    if (f.isStatic) continue;
                    r += "            this->" + f.name + " = other." + f.name + ";\n";
                }
                for (std::size_t i = 0; i < bases.size(); ++i){
                    bool isIface = (i < baseIsInterface.size()) ? baseIsInterface[i] : false;
                    if (!isIface) r += "            " + bases[i] + "::operator=(other);\n";
                }
                for (const auto& sn : subscribedSigs){
                    r += "            this->" + sn + "._handlers.clear();\n";
                }
                for (const auto& m : methods){
                    if (m.isCtor) continue;
                    for (std::size_t si = 0; si < m.subscribesToShort.size(); ++si){
                        const std::string& shortName = m.subscribesToShort[si];
                        const auto& params = (si < m.subscribesToParams.size()) ? m.subscribesToParams[si] : std::vector<Param>{};
                        std::string lambdaArgs, callArgs;
                        for (std::size_t k = 0; k < params.size(); ++k){
                            if (k > 0){ lambdaArgs += ", "; callArgs += ", "; }
                            lambdaArgs += mapTypeToC(params[k].type) + " " + params[k].name;
                            callArgs += params[k].name;
                        }
                        r += "            this->" + shortName + ".connect([this](" + lambdaArgs + ") {\n";
                        r += "                this->" + m.name + "(" + callArgs + ");\n";
                        r += "            });\n";
                    }
                }
                r += "        }\n";
                r += "        return *this;\n";
                r += "    }\n\n";
            }
        }
        // ==========================================================

        //   _new_ 
        for (const auto& m : methods) {
            if (m.name == "_new_" && m.params.size() == 1) {
                //  _init_ 
                bool hasSameInit = false;
                for (const auto& m2 : methods) {
                    if (m2.isCtor && m2.params.size() == 1 && m2.params[0].type == m.params[0].type) {
                        hasSameInit = true;
                        break;
                    }
                }
                if (hasSameInit) {
                    // The identical _init_(string) already generates
                    // Class(const vox::String&). Still keep the const char*
                    // overload of _new_(string) so string literals work with
                    // implicit conversion (e.g. `DynamicInt n = "123";`).
                    if (m.params[0].type == "string") {
                        std::string pName = m.params[0].name;
                        r += "    " + name + "(const char* " + pName + ") {\n";
                        r += "        _new_(vox::String(" + pName + "));\n";
                        r += "    }\n\n";
                    }
                    continue;
                }

                std::string pType = mapTypeToC(m.params[0].type);
                std::string pName = m.params[0].name;
                
                std::vector<std::string> ctorInitList;
                auto isTemplateParam = [&](const std::string& t) {
                    for (const auto& tp : templateParams) if (t == tp) return true;
                    return false;
                };
                auto isBasic = [&](const std::string& t) {
                    if (isTemplateParam(t)) return true;
                    if (t == "int" || t == "string" || t == "bool" || t == "char" || t == "void" || t == "any" ||
                        t == "float" || t == "double" || 
                        t == "int8" || t == "int16" || t == "int32" || t == "int64" ||
                        t == "uint8" || t == "uint16" || t == "uint32" || t == "uint64" ||
                        t.rfind("List<", 0) == 0 || t.rfind("FinalList<", 0) == 0 ||
                        t.rfind("Dict<", 0) == 0 || t.rfind("FinalDict<", 0) == 0 ||
                t.rfind("tuple<", 0) == 0 || t.rfind("tuple[", 0) == 0 ||
                t.rfind("std::tuple<", 0) == 0 || t.rfind("Reactive<", 0) == 0 ||
                t.rfind("vox::Reactive<", 0) == 0 || t.rfind("Task<", 0) == 0 ||
                t.rfind("std::tuple", 0) == 0) return true;
                    if (t.find("(") != std::string::npos) return true;
                    return false;
                };
                for (const auto& f : fields) {
                    if (f.isStatic) continue;
                    if (isTemplateParam(f.typeName)) {
                        ctorInitList.push_back(f.name + "()");
                        continue;
                    }
                    if (!isBasic(f.typeName)){
                        std::string _c = mapTypeToC(f.typeName);
                        bool _smart = _c.rfind("std::shared_ptr<", 0) == 0 ||
                                      _c.rfind("std::weak_ptr<", 0) == 0 ||
                                      _c.rfind("std::optional<", 0) == 0;
                        if (!_smart) ctorInitList.push_back(f.name + "(vox::NoInit())");
                    }
                }
                for (const auto& b : bases) {
                    ctorInitList.push_back(b + "(vox::NoInit())");
                }
                
                r += "    " + name + "(const " + pType + "& " + pName + ")";
                if (!ctorInitList.empty()) {
                    r += "\n        : ";
                    for (std::size_t i = 0; i < ctorInitList.size(); ++i) {
                        if (i > 0) r += ",\n          ";
                        r += ctorInitList[i];
                    }
                    r += "\n    ";
                }
                r += "{\n";
                r += "        _new_(" + pName + ");\n";
                r += "    }\n\n";

                //   _new_  string const char*  C++ 
                if (m.params[0].type == "string") {
                    r += "    " + name + "(const char* " + pName + ")";
                    if (!ctorInitList.empty()) {
                        r += "\n        : ";
                        for (std::size_t i = 0; i < ctorInitList.size(); ++i) {
                            if (i > 0) r += ",\n          ";
                            r += ctorInitList[i];
                        }
                        r += "\n    ";
                    }
                    r += "{\n";
                    r += "        _new_(vox::String(" + pName + "));\n";
                    r += "    }\n\n";
                }
            }
        }

        //  "" _init_ 
        bool hasDefaultCtor = false;
        for (const auto& m : methods){
            if (!m.isCtor) continue;
            bool allHaveDefaults = true;
            for (const auto& p : m.params){
                if (!p.defaultValue){ allHaveDefaults = false; break; }
            }
            if (m.params.empty() || allHaveDefaults){
                hasDefaultCtor = true;
                break;
            }
        }
        if (!hasDefaultCtor){
            if (anyFieldConstraint){
                r += "    " + name + "() { _vox_check_fields_(); }\n\n";
            } else {
                r += "    " + name + "() = default;\n\n";
            }
        }

        //   _init_
        auto isTemplateParam = [&](const std::string& t) {
            for (const auto& tp : templateParams) if (t == tp) return true;
            return false;
        };
        auto isBasicType = [&](const std::string& t) {
            if (isTemplateParam(t)) return true;
            if (t == "int" || t == "string" || t == "bool" || t == "char" || t == "void" || t == "any" ||
                t == "float" || t == "double" ||
                t == "int8" || t == "int16" || t == "int32" || t == "int64" ||
                t == "uint8" || t == "uint16" || t == "uint32" || t == "uint64" ||
                t.rfind("List<", 0) == 0 || t.rfind("FinalList<", 0) == 0 ||
                t.rfind("Dict<", 0) == 0 || t.rfind("FinalDict<", 0) == 0 ||
                t.rfind("tuple<", 0) == 0 || t.rfind("tuple[", 0) == 0 ||
                t.rfind("std::tuple<", 0) == 0 || t.rfind("Reactive<", 0) == 0 ||
                t.rfind("vox::Reactive<", 0) == 0 || t.rfind("Task<", 0) == 0 ||
                t.rfind("std::tuple", 0) == 0) return true;
            //   shared_ptr / weak_ptr  NoInit
            if (t.rfind("weak ", 0) == 0) return true;
            if (t.find("(") != std::string::npos) return true;
            return false;
        };
        
        //   / optional  vox::NoInit()
        //   std::shared_ptr<Clock>  NoInit 
        auto skipNoInit = [&](const std::string& t) {
            std::string c = mapTypeToC(t);
            return c.rfind("std::shared_ptr<", 0) == 0 ||
                   c.rfind("std::weak_ptr<", 0) == 0 ||
                   c.rfind("std::optional<", 0) == 0;
        };
        
        std::vector<std::string> noInits;
        for (const auto& f : fields) {
            if (f.isStatic) continue;
            if (isTemplateParam(f.typeName)) {
                noInits.push_back(f.name + "()");
                continue;
            }
            if (!isBasicType(f.typeName) && !skipNoInit(f.typeName)) {
                //   weak  NoInit()
                if (f.typeName.rfind("weak ", 0) == 0) continue;
                noInits.push_back(f.name + "(vox::NoInit())");
            }
        }
        for (const auto& s : signals) {
            noInits.push_back(s.name + "(vox::NoInit())");
        }
        for (const auto& b : bases) {
            noInits.push_back(b + "(vox::NoInit())");
        }
        
        r += "    " + name + "(vox::NoInit)";
        if (!noInits.empty()) {
            r += "\n        : ";
            for (std::size_t i = 0; i < noInits.size(); ++i) {
                if (i > 0) r += ",\n          ";
                r += noInits[i];
            }
            r += "\n    ";
        }
        r += " {}\n\n";

        // ========== struct /  / toString ==========
        if (isStruct){
            bool hasCtor = false;
            for (const auto& m : methods){
                if (m.isCtor){ hasCtor = true; break; }
            }

            if (!hasCtor){
                bool anyField = false;
                for (const auto& f : fields){
                    if (!f.isStatic){ anyField = true; break; }
                }
                if (anyField){
                    r += "    " + name + "(";
                    bool first = true;
                    for (const auto& f : fields){
                        if (f.isStatic) continue;
                        if (!first) r += ", ";
                        first = false;
                        r += mapTypeToC(f.typeName) + " _" + f.name;
                    }
                    r += ")";
                    bool firstInit = true;
                    for (const auto& f : fields){
                        if (f.isStatic) continue;
                        if (firstInit){ r += "\n        : "; firstInit = false; }
                        else            r += ",\n          ";
                        r += f.name + "(_" + f.name + ")";
                    }
                    r += "\n    {";
                    if (anyFieldConstraint) r += " _vox_check_fields_(); ";
                    r += "}\n\n";
                }
            }

            r += "    vox::String toString() const {\n";
            r += "        vox::String _r = \"" + name + "(\";\n";
            {
                bool first = true;
                for (const auto& f : fields){
                    if (f.isStatic) continue;
                    if (!first){
                        r += "        _r += \", \";\n";
                    }
                    first = false;
                    r += "        _r += \"" + f.name + "=\";\n";
                    r += "        _r += vox::vox_str(" + f.name + ");\n";
                }
            }
            r += "        _r += \")\";\n";
            r += "        return _r;\n";
            r += "    }\n\n";
        }

        //  typeof 
        r += "    virtual vox::String vox_type_name() const { return \"" + name + "\"; }\n\n";

        //  is 
        if (bases.empty()){
            r += "    virtual bool vox_is_type(const vox::String& t) const {\n";
            r += "        return t == \"" + name + "\";\n";
            r += "    }\n\n";
        } else {
            r += "    virtual bool vox_is_type(const vox::String& t) const {\n";
            r += "        if (t == \"" + name + "\") return true;\n";
            for (const auto& b : bases){
                r += "        if (" + b + "::vox_is_type(t)) return true;\n";
            }
            r += "        return false;\n";
            r += "    }\n\n";
        }

        // Runtime class reflection: public fields / methods, including base classes.
        r += "    virtual bool vox_reflect_has(const std::string& __vox_name) const {\n";
        for (const auto& b : bases){
            r += "        if (" + b + "::vox_reflect_has(__vox_name)) return true;\n";
        }
        {
            std::set<std::string> reflNames;
            for (const auto& f : fields) if (f.access == "public") reflNames.insert(f.name);
            for (const auto& m : methods) if (m.access == "public") reflNames.insert(m.name);
            if (reflNames.empty()) {
                r += "        return false;\n";
            } else {
                r += "        return ";
                bool firstRefl = true;
                for (const auto& n : reflNames) {
                    if (!firstRefl) r += " || ";
                    firstRefl = false;
                    r += "__vox_name == \"" + escapeCString(n) + "\"";
                }
                r += ";\n";
            }
        }
        r += "    }\n\n";

        // Dynamic field read: honors custom read accessors and skips write-only properties.
        auto reflFieldReadExpr = [&](const ClassField& f) -> std::string {
            if (f.accessor && f.accessor->readBody) {
                return "vox_acc_get_" + vox_safe_cpp_name(f.name) + "()";
            }
            std::string expr = f.isStatic ? f.name : ("this->" + f.name);
            if (f.isReactive) {
                expr = "static_cast<" + mapTypeToC(f.typeName) + ">(" + expr + ")";
            }
            return expr;
        };
        r += "    virtual bool vox_reflect_read(const std::string& __vox_name, vox::Any& __vox_out) const {\n";
        for (const auto& f : fields) {
            if (f.access != "public") continue;
            if (f.accessor && !f.accessor->read) continue;
            r += "        if (__vox_name == \"" + escapeCString(f.name) + "\") { __vox_out = vox::Any(" + reflFieldReadExpr(f) + "); return true; }\n";
        }
        for (const auto& b : bases) {
            if (b == "Exception" || b == "vox::Exception") continue;
            r += "        if (" + b + "::vox_reflect_read(__vox_name, __vox_out)) return true;\n";
        }
        r += "        return false;\n    }\n\n";

        // Dynamic field write: obeys const fields and write accessors.
        r += "    virtual bool vox_reflect_write(const std::string& __vox_name, const vox::Any& __vox_value) const {\n";
        for (const auto& f : fields) {
            if (f.access != "public" || f.isConst) continue;
            if (f.accessor && !f.accessor->write) continue;
            const std::string ctype = mapTypeToC(f.typeName);
            const std::string fromAny = "vox::vox_from_any<" + ctype + ">(__vox_value)";
            r += "        if (__vox_name == \"" + escapeCString(f.name) + "\" && vox::vox_any_can_cast<" + ctype + ">(__vox_value)) { ";
            if (f.accessor && f.accessor->writeBody) {
                r += "vox_acc_set_" + vox_safe_cpp_name(f.name) + "(" + fromAny + "); ";
            } else {
                const std::string target = f.isStatic ? f.name : ("this->" + f.name);
                r += target + " = " + fromAny + "; ";
            }
            r += "return true; }\n";
        }
        for (const auto& b : bases) {
            if (b == "Exception" || b == "vox::Exception") continue;
            r += "        if (" + b + "::vox_reflect_write(__vox_name, __vox_value)) return true;\n";
        }
        r += "        return false;\n    }\n\n";

        // Dynamic public method dispatch by name. Variadic and ref-parameter methods are not
        // exposed to dynamic calls (they cannot be bound from runtime Any arguments safely).
        r += "    virtual bool vox_reflect_call(const std::string& __vox_name, const std::vector<vox::Any>& __vox_args, vox::Any& __vox_out) const {\n";
        for (const auto& m : methods) {
            if (m.access != "public" || m.isCtor || m.isDtor || m.isAbstract) continue;
            bool dynamicCallable = true;
            for (const auto& p : m.params) {
                if (p.isRef || p.isVariadic || p.type.rfind("Reactive<", 0) == 0) { dynamicCallable = false; break; }
            }
            if (!dynamicCallable) continue;
            const int total = (int)m.params.size();
            for (int n = 0; n <= total; ++n) {
                bool omitOk = true;
                for (int i = n; i < total; ++i) {
                    if (!m.params[i].defaultValue) { omitOk = false; break; }
                }
                if (!omitOk) continue;
                std::string argExprs;
                std::string argChecks;
                for (int i = 0; i < total; ++i) {
                    if (i) argExprs += ", ";
                    if (i < n) {
                        const std::string ct = mapTypeToC(m.params[i].type);
                        argExprs += "vox::vox_from_any<" + ct + ">(__vox_args[" + std::to_string(i) + "])";
                        argChecks += " && vox::vox_any_can_cast<" + ct + ">(__vox_args[" + std::to_string(i) + "])";
                    } else {
                        const auto& dv = m.params[i].defaultValue;
                        if (std::dynamic_pointer_cast<NullNode>(dv)) argExprs += nullAsType(m.params[i].type);
                        else argExprs += dv->toC();
                    }
                }
                const std::string callExpr = "this->" + m.name + "(" + argExprs + ")";
                r += "        if (__vox_name == \"" + escapeCString(m.name) + "\" && __vox_args.size() == " + std::to_string(n) + argChecks + ") { ";
                if (m.returnType.empty() || m.returnType == "void") {
                    r += callExpr + "; __vox_out = vox::Any{}; return true; }\n";
                } else if (m.returnType == "any") {
                    r += "__vox_out = " + callExpr + "; return true; }\n";
                } else {
                    r += "__vox_out = vox::Any(" + callExpr + "); return true; }\n";
                }
            }
        }
        for (const auto& b : bases) {
            if (b == "Exception" || b == "vox::Exception") continue;
            r += "        if (" + b + "::vox_reflect_call(__vox_name, __vox_args, __vox_out)) return true;\n";
        }
        r += "        return false;\n    }\n\n";

        // Dynamic construction by class name. Only concrete non-generic classes are registered.
        if (!isAbstract && templateParams.empty() && !isPrivate) {
            const bool sharedOwned = vox_is_shared_owned(name);
            r += "    static vox::Any __vox_reflect_new(const vox::List<vox::Any>& __vox_args, bool& __vox_ok) {\n";
            r += "        __vox_ok = false;\n";
            bool hasPublicCtor = false;
            for (const auto& m : methods) if (m.isCtor && m.access == "public") { hasPublicCtor = true; break; }
            auto emitNewBranch = [&](const std::vector<Param>& params, int n) {
                std::string argsExpr;
                std::string argChecks;
                for (int i = 0; i < (int)params.size(); ++i) {
                    if (i) argsExpr += ", ";
                    if (i < n) {
                        const std::string ct = mapTypeToC(params[i].type);
                        argsExpr += "vox::vox_from_any<" + ct + ">(__vox_args[" + std::to_string(i) + "])";
                        argChecks += " && vox::vox_any_can_cast<" + ct + ">(__vox_args[" + std::to_string(i) + "])";
                    } else {
                        const auto& dv = params[i].defaultValue;
                        if (std::dynamic_pointer_cast<NullNode>(dv)) argsExpr += nullAsType(params[i].type);
                        else argsExpr += dv->toC();
                    }
                }
                std::string constructed = sharedOwned
                    ? ("std::make_shared<" + name + ">(" + argsExpr + ")")
                    : (name + "(" + argsExpr + ")");
                r += "        if (__vox_args.size() == " + std::to_string(n) + argChecks + ") { __vox_ok = true; return vox::Any(" + constructed + "); }\n";
            };
            if (!hasPublicCtor) {
                emitNewBranch({}, 0);
            } else {
                for (const auto& m : methods) {
                    if (!m.isCtor || m.access != "public") continue;
                    bool okCtor = true;
                    for (const auto& p : m.params) {
                        if (p.isRef || p.isVariadic || p.type.rfind("Reactive<", 0) == 0) { okCtor = false; break; }
                    }
                    if (!okCtor) continue;
                    const int total = (int)m.params.size();
                    for (int n = 0; n <= total; ++n) {
                        bool omitOk = true;
                        for (int i = n; i < total; ++i) {
                            if (!m.params[i].defaultValue) { omitOk = false; break; }
                        }
                        if (omitOk) emitNewBranch(m.params, n);
                    }
                }
            }
            r += "        return vox::Any{};\n    }\n";
            r += "#ifndef VOX_HOT_NO_REFLECT_REGISTER\n";
            r += "    inline static bool __vox_reflect_registered = vox::vox_register_any_factory(\"" + escapeCString(name) + "\", &" + name + "::__vox_reflect_new);\n";
            r += "#endif\n\n";
        }

        //   friend 
        std::set<std::string> magic;
        for (const auto& m : methods){
            if (m.isStatic || m.isCtor) continue;
            if (m.params.size() != 1) continue;
            magic.insert(m.name);
        }

        // ==========  fields / methods  ==========

        auto emitFields = [&](const std::string& access){
            for (const auto& f : fields){
                if (f.access != access) continue;

                r += "    ";
                if (f.isStatic && f.isConst){
                    r += "static constexpr ";
                } else if (f.isStatic){
                    r += "static inline ";
                } else if (f.isConst){
                    r += "const ";
                } else {
                    r += "mutable "; //   mutable  const 
                }
                std::string fieldType = f.isReactive ? ("Reactive<" + f.typeName + ">") : f.typeName;
                r += mapTypeToC(fieldType) + " " + f.name;
                if (f.init) {
                    if (f.isReactive) r += " = " + mapTypeToC(fieldType) + "(" + f.init->toC() + ")";
                    else r += " = " + f.init->toC();
                }
                else {
                    //  bool  true/false
                    const std::string& t = f.typeName;
                    if (t == "bool") r += " = false";
                    else if (t == "char") r += " = 0";
                    else if (t == "float" || t == "double") r += " = 0.0";
                    else if (t == "int" || t == "int8" || t == "int16" || t == "int32" ||
                             t == "int64" || t == "uint8" || t == "uint16" || t == "uint32" ||
                             t == "uint64") r += " = 0";
                }
                r += ";\n";
            }
        };
        auto emitMethods = [&](const std::string& access){
            for (const auto& m : methods){
                if (m.access != access) continue;

                bool hasVariadic = false;
                for (const auto& p : m.params){
                    if (p.isVariadic){ hasVariadic = true; break; }
                }

                if (m.isCtor){
                    if (hasVariadic){
                        r += "    template<typename... __VoxVariadic>\n";
                        r += "    " + name + "(";
                    } else {
                        r += "    " + name + "(";
                    }
                    {
                        bool first = true;
                        for (const auto& p : m.params){
                            if (p.isVariadic) continue;
                            if (!first) r += ", ";
                            first = false;
                            if (p.isRef) r += mapTypeToC(p.type) + "& ";
                            else         r += mapTypeToC(p.type) + " ";
                            r += p.name;
                        }
                        for (const auto& p : m.params){
                            if (!p.isVariadic) continue;
                            if (!first) r += ", ";
                            first = false;
                            r += "__VoxVariadic... __vox_var_" + p.name;
                        }
                    }
                    r += ")";

                    std::vector<std::string> ctorInitList;
                    auto isTemplateParam = [&](const std::string& t) {
                    for (const auto& tp : templateParams) if (t == tp) return true;
                    return false;
                };
                auto isBasic = [&](const std::string& t) {
                    if (isTemplateParam(t)) return true;
                        if (t == "int" || t == "string" || t == "bool" || t == "char" || t == "void" || t == "any" ||
                            t == "float" || t == "double" || 
                            t == "int8" || t == "int16" || t == "int32" || t == "int64" ||
                            t == "uint8" || t == "uint16" || t == "uint32" || t == "uint64" ||
                            t.rfind("List<", 0) == 0 || t.rfind("FinalList<", 0) == 0 ||
                            t.rfind("Dict<", 0) == 0 || t.rfind("FinalDict<", 0) == 0 ||
                            t.rfind("tuple<", 0) == 0 || t.rfind("tuple[", 0) == 0 ||
                            t.rfind("std::tuple<", 0) == 0 || t.rfind("Reactive<", 0) == 0 ||
                            t.rfind("vox::Reactive<", 0) == 0 || t.rfind("Task<", 0) == 0) return true;
                        if (t.find("(") != std::string::npos) return true;
                        return false;
                    };
                    for (const auto& f : fields) {
                        if (f.isStatic) continue;
                        if (!isBasic(f.typeName)){
                            std::string _c = mapTypeToC(f.typeName);
                            bool _smart = _c.rfind("std::shared_ptr<", 0) == 0 ||
                                          _c.rfind("std::weak_ptr<", 0) == 0 ||
                                          _c.rfind("std::optional<", 0) == 0;
                            if (!_smart) ctorInitList.push_back(f.name + "(vox::NoInit())");
                        }
                    }
                    for (const auto& b : bases) {
                        ctorInitList.push_back(b + "(vox::NoInit())");
                    }
                    
                    if (!ctorInitList.empty()) {
                        r += "\n        : ";
                        for (std::size_t i = 0; i < ctorInitList.size(); ++i) {
                            if (i > 0) r += ",\n          ";
                            r += ctorInitList[i];
                        }
                        r += "\n    ";
                    } else {
                        r += " ";
                    }
                    r += "{\n";

                    for (const auto& p : m.params){
                        if (p.isVariadic){
                            r += "        vox::List<" + mapTypeToC(p.type) + "> " + p.name + ";\n";
                            if (p.type == "string"){
                                r += "        (" + p.name + ".add(vox::vox_str(__vox_var_" + p.name + ")), ...);\n";
                            } else {
                                r += "        (" + p.name + ".add(__vox_var_" + p.name + "), ...);\n";
                            }
                        }
                    }
                    if (anyFieldConstraint){
                        r += "        _vox_check_fields_();\n";
                    }

                    int ctorCount = 0;
                    for (const auto& mm : methods){
                        if (mm.isCtor) ctorCount++;
                    }

                    if (ctorCount == 1){
                        r += "        _init_(";
                        {
                            bool firstArg = true;
                            for (const auto& p : m.params){
                                if (!firstArg) r += ", ";
                                firstArg = false;
                                if (p.isVariadic){
                                    r += "__vox_var_" + p.name + "...";
                                } else {
                                    r += p.name;
                                }
                            }
                        }
                        r += ");\n";
                    } else {
                        VoxCodegenFunctionScope codegenScope(name + "." + m.name);
                        r += m.body->toC();
                    }
                    
                    for (const auto& m2 : methods){
                        if (m2.isCtor) continue;
                        for (std::size_t si = 0; si < m2.subscribesToShort.size(); ++si){
                            const std::string& shortName = m2.subscribesToShort[si];
                            const auto& params = (si < m2.subscribesToParams.size()) ? m2.subscribesToParams[si] : std::vector<Param>{};
                            std::string lambdaArgs, callArgs;
                            for (std::size_t k = 0; k < params.size(); ++k){
                                if (k > 0){ lambdaArgs += ", "; callArgs += ", "; }
                                lambdaArgs += mapTypeToC(params[k].type) + " " + params[k].name;
                                callArgs += params[k].name;
                            }
                            r += "        this->" + shortName + ".connect([this](" + lambdaArgs + ") {\n";
                            r += "            this->" + m2.name + "(" + callArgs + ");\n";
                            r += "        });\n";
                        }
                    }
                    r += "    }\n";

                    if (hasVariadic){
                        r += "    template<typename... __VoxVariadic>\n";
                        r += "    void _init_(";
                    } else {
                        r += "    virtual void _init_(";
                    }
                    {
                        bool first = true;
                        for (const auto& p : m.params){
                            if (p.isVariadic) continue;
                            if (!first) r += ", ";
                            first = false;
                            if (p.isRef) r += mapTypeToC(p.type) + "& ";
                            else         r += mapTypeToC(p.type) + " ";
                            r += p.name;
                        }
                        for (const auto& p : m.params){
                            if (!p.isVariadic) continue;
                            if (!first) r += ", ";
                            first = false;
                            r += "__VoxVariadic... __vox_var_" + p.name;
                        }
                    }
                    r += ")";
                    if (!m.isStatic) r += " const";
                    r += " {\n";
                    for (const auto& p : m.params){
                        if (p.isVariadic){
                            r += "        vox::List<" + mapTypeToC(p.type) + "> " + p.name + ";\n";
                            if (p.type == "string"){
                                r += "        (" + p.name + ".add(vox::vox_str(__vox_var_" + p.name + ")), ...);\n";
                            } else {
                                r += "        (" + p.name + ".add(__vox_var_" + p.name + "), ...);\n";
                            }
                        }
                    }
                    for (const auto& p : m.params){
                        if (!p.isVariadic && p.constraint.has_value()){
                            r += "        " + p.constraint->toCCheck(p.name) + "\n";
                        }
                    }
                    VoxCodegenFunctionScope codegenScope(name + "." + m.name);
                    bool oldVoidRet = vox_codegen_void_return();
                    if (m.name == "_init_" || m.name == "_del_") vox_codegen_void_return() = true;
                    {
                        std::string bodyCode = m.body->toC();
                        if (m.name == "_init_" || m.name == "_del_") {
                            const std::string selfRet = "return (*this);";
                            std::size_t pp = 0;
                            while ((pp = bodyCode.find(selfRet, pp)) != std::string::npos) {
                                bodyCode.replace(pp, selfRet.size(), "return;");
                                pp += 7;
                            }
                        }
                        r += bodyCode;
                    }
                    vox_codegen_void_return() = oldVoidRet;
                    r += "    }\n";
                    continue;
                }

                std::string prefix;
                if (m.isStatic)          prefix = "static ";
                else if (m.isDtor)       prefix = "";
                else                     prefix = "virtual ";
                std::string rt = m.returnType.empty() ? "void" : mapTypeToC(m.returnType);

                if (hasVariadic){
                    r += "    template<typename... __VoxVariadic>\n";
                    std::string prefix2 = prefix;
                    if (prefix2 == "virtual ") prefix2 = "";
                    r += "    " + prefix2 + rt + " " + m.name + "(";
                    bool first = true;
                    for (const auto& p : m.params){
                        if (p.isVariadic) continue;
                        if (!first) r += ", ";
                        first = false;
                        if (p.isRef) r += mapTypeToC(p.type) + "& ";
                        else         r += mapTypeToC(p.type) + " ";
                        r += p.name;
                        if (p.defaultValue){
                            if (std::dynamic_pointer_cast<NullNode>(p.defaultValue)){
                                r += " = " + nullAsType(p.type);
                            } else {
                                r += " = " + p.defaultValue->toC();
                            }
                        }
                    }
                    for (const auto& p : m.params){
                        if (!p.isVariadic) continue;
                        if (!first) r += ", ";
                        first = false;
                        r += "__VoxVariadic... __vox_var_" + p.name;
                    }
                    r += ")";
                    if (!m.isStatic) r += " const";
                    r += " {\n";
                    for (const auto& p : m.params){
                        if (p.isVariadic){
                            r += "        vox::List<" + mapTypeToC(p.type) + "> " + p.name + ";\n";
                            if (p.type == "string"){
                                r += "        (" + p.name + ".add(vox::vox_str(__vox_var_" + p.name + ")), ...);\n";
                            } else {
                                r += "        (" + p.name + ".add(__vox_var_" + p.name + "), ...);\n";
                            }
                        }
                    }
                    for (const auto& p : m.params){
                        if (!p.isVariadic && p.constraint.has_value()){
                            r += "        " + p.constraint->toCCheck(p.name) + "\n";
                        }
                    }
                    VoxCodegenFunctionScope codegenScope(name + "." + m.name);
                    bool oldVoidRet = vox_codegen_void_return();
                    if (m.name == "_init_" || m.name == "_del_") vox_codegen_void_return() = true;
                    {
                        std::string bodyCode = m.body->toC();
                        if (m.name == "_init_" || m.name == "_del_") {
                            const std::string selfRet = "return (*this);";
                            std::size_t pp = 0;
                            while ((pp = bodyCode.find(selfRet, pp)) != std::string::npos) {
                                bodyCode.replace(pp, selfRet.size(), "return;");
                                pp += 7;
                            }
                        }
                        r += bodyCode;
                    }
                    vox_codegen_void_return() = oldVoidRet;
                    r += "    }\n";
                } else {
                    r += "    " + prefix + rt + " " + m.name + "(";
                    for (std::size_t i = 0; i < m.params.size(); ++i){
                        if (i > 0) r += ", ";
                        r += vox_gen_param(m.params[i], true); // 
                    }
                    r += ")";

                    if (m.isAbstract){
                        //   static  const
                        //    abstract  const override  const
                        if (!m.isStatic) r += " const";
                        r += " = 0;\n";
                        continue;
                    }

                    if (!m.isStatic) r += " const"; 
                    if (m.isOverride && !bases.empty()) r += " override";
                    
                    if (vox_codegen_external_methods() && templateParams.empty() &&
                        m.body && !m.isOverride && !m.isDtor){
                        r += ";\n";
                        continue;
                    }

                    r += " {\n";
                    if (m.isDtor) {
                        r += "        if (_vox_destroyed_) return;\n";
                        r += "        _vox_destroyed_ = true;\n";
                    }
                    for (const auto& p : m.params){
                        if (p.constraint.has_value()){
                            r += "        " + p.constraint->toCCheck(p.name) + "\n";
                        }
                    }
                    VoxCodegenFunctionScope codegenScope(name + "." + m.name);
                    bool oldVoidRet = vox_codegen_void_return();
                    if (m.name == "_init_" || m.name == "_del_") vox_codegen_void_return() = true;
                    {
                        std::string bodyCode = m.body->toC();
                        if (m.name == "_init_" || m.name == "_del_") {
                            const std::string selfRet = "return (*this);";
                            std::size_t pp = 0;
                            while ((pp = bodyCode.find(selfRet, pp)) != std::string::npos) {
                                bodyCode.replace(pp, selfRet.size(), "return;");
                                pp += 7;
                            }
                        }
                        r += bodyCode;
                    }
                    vox_codegen_void_return() = oldVoidRet;
                    r += "    }\n";
                }
            }
        };

        auto emitSignals = [&](const std::string& access){
            for (const auto& s : signals){
                if (s.access != access) continue;
                std::string sigType = "vox::Signal<";
                for (std::size_t i = 0; i < s.params.size(); ++i){
                    if (i > 0) sigType += ", ";
                    sigType += mapTypeToC(s.params[i].type);
                }
                sigType += ">";
                r += "    " + sigType + " " + s.name + ";\n";
            }
        };

        r += "public:\n";
        emitFields("public"); emitSignals("public"); emitMethods("public");
        r += "protected:\n";
        emitFields("protected"); emitSignals("protected"); emitMethods("protected");
        r += "private:\n";
        emitFields("private"); emitSignals("private"); emitMethods("private");

        // Synthetic getter/setter methods for fields with custom accessors.
        {
            bool hasFieldAccessor = false;
            for (const auto& f : fields) {
                if (!f.accessor) continue;
                if (!f.accessor->readBody && !f.accessor->writeBody) continue;
                if (!hasFieldAccessor) { r += "\npublic:\n"; hasFieldAccessor = true; }
                const std::string ctype = mapTypeToC(f.typeName);
                const std::string fname = vox_safe_cpp_name(f.name);
                const std::string qual = f.isStatic ? "static " : "";
                const std::string cv = f.isStatic ? "" : " const";
                if (f.accessor->readBody) {
                    r += "    " + qual + ctype + " vox_acc_get_" + fname + "()" + cv + " {\n"
                       + f.accessor->readBody->toC() + "    }\n";
                }
                if (f.accessor->writeBody) {
                    r += "    " + qual + "void vox_acc_set_" + fname + "(" + ctype + " value)" + cv + " {\n"
                       + f.accessor->writeBody->toC() + "    }\n";
                }
            }
        }

        //   _bool_  operator bool if / && / check 
        for (const auto& m : methods){
            if (m.name == "_bool_" && !m.isStatic && !m.isCtor && m.params.empty()){
                r += "public:\n";
                r += "    operator bool() { return _bool_(); }\n\n";
                break;
            }
        }

        //   helper
        if (anyFieldConstraint){
            r += "private:\n";
            r += "    void _vox_check_fields_() {\n";
            for (const auto& f : fields){
                if (f.constraint.has_value()){
                    r += "        " + f.constraint->toCCheck(f.name) + "\n";
                }
            }
            r += "    }\n";
        }

        //   friend  
        for (const auto& fd : friendDecls) {
            r += "    friend " + fd + ";\n";
        }

        //   helper
        if (anyFieldConstraint){
            r += "private:\n";
            r += "    void _vox_check_fields_() {\n";
            for (const auto& f : fields){
                if (f.constraint.has_value()){
                    r += "        " + f.constraint->toCCheck(f.name) + "\n";
                }
            }
            r += "    }\n";
        }

        //   Bug friend  
        //  _div_ a < b / a * b 
        auto emitFriendDecl = [&](const std::string& magicName, const std::string& op){
            if (magic.count(magicName) == 0) return;
            for (const auto& m : methods){
                if (m.name != magicName) continue;
                if (m.isStatic || m.isCtor) continue;
                if (m.params.size() != 1) continue;

                std::string retC = mapTypeToC(m.returnType);
                std::string paramC = mapTypeToC(m.params[0].type);
                r += "    friend " + retC + " operator" + op
                   + "(const " + name + "& _a, const " + paramC + "& _b);\n";
            }
        };

        emitFriendDecl("_add_", "+");
        emitFriendDecl("_sub_", "-");
        emitFriendDecl("_mul_", "*");
        emitFriendDecl("_div_", "/");
        emitFriendDecl("_mod_", "%");
        emitFriendDecl("_eq_",  "==");
        emitFriendDecl("_ne_",  "!=");
        emitFriendDecl("_lt_",  "<");
        emitFriendDecl("_le_",  "<=");
        emitFriendDecl("_gt_",  ">");
        emitFriendDecl("_ge_",  ">=");

        //   
        bool isExceptionClass = false;
        for (const auto& b : bases){
            if (b == "Exception" || b == "vox::Exception") {
                isExceptionClass = true;
                break;
            }
        }
        
        if (isExceptionClass) {
            //  Exception raise  11 
            r += "public:\n";
            r += "    " + name + "(std::string t, std::string m, std::string p, std::string sl, int l, int c1, int l1, int c2, int l2, std::map<std::string, std::string> loc, std::string fn) : vox::Exception(std::move(t), std::move(m), std::move(p), std::move(sl), l, c1, l1, c2, l2, std::move(loc), std::move(fn)) {}\n\n";
        }

        r += "};";

        bool sharedCls = vox_is_shared_owned(name);
        std::string selfType = sharedCls ? ("std::shared_ptr<" + name + ">") : name;
        auto emitBinOp = [&](const std::string& magicName, const std::string& op){
            if (magic.count(magicName) == 0) return;
            for (const auto& m : methods){
                if (m.name != magicName) continue;
                if (m.isStatic || m.isCtor) continue;
                if (m.params.size() != 1) continue;

                std::string retC = mapTypeToC(m.returnType);
                std::string paramC = mapTypeToC(m.params[0].type);

                r += "inline " + retC + " operator" + op
                   + "(const " + selfType + "& _a, const " + paramC + "& _b) {\n";
                if (sharedCls) r += "    return _a->" + magicName + "(_b);\n";
                else           r += "    return const_cast<" + name + "&>(_a)." + magicName + "(_b);\n";
                r += "}\n\n";
            }
        };
        emitBinOp("_add_", "+");
        emitBinOp("_sub_", "-");
        emitBinOp("_mul_", "*");
        emitBinOp("_div_", "/");
        emitBinOp("_mod_", "%");
        emitBinOp("_eq_",  "==");
        emitBinOp("_ne_",  "!=");
        emitBinOp("_lt_",  "<");
        emitBinOp("_le_",  "<=");
        emitBinOp("_gt_",  ">");
        emitBinOp("_ge_",  ">=");

        // struct  ==  _eq_ 
        if (isStruct && magic.count("_eq_") == 0){
            r += "inline bool operator==(const " + name + "& _a, const " + name + "& _b) {\n";
            std::string cmp;
            for (const auto& f : fields){
                if (f.isStatic) continue;
                if (!cmp.empty()) cmp += " && ";
                cmp += "_a." + f.name + " == _b." + f.name;
            }
            if (cmp.empty()) r += "    return true;\n";
            else             r += "    return " + cmp + ";\n";
            r += "}\n\n";
        }

        //  !=  _ne_ == 
        if (magic.count("_ne_") == 0){
            if (isStruct || magic.count("_eq_")){
                r += "inline bool operator!=(const " + selfType + "& _a, const " + selfType + "& _b) {\n";
                r += "    return !(_a == _b);\n";
                r += "}\n\n";
            }
        }

        //  > <= >=  _lt_ 
        if (magic.count("_lt_")){
            if (magic.count("_gt_") == 0){
                r += "inline bool operator>(const " + selfType + "& _a, const " + selfType + "& _b) {\n";
                r += "    return _b < _a;\n";
                r += "}\n\n";
            }
            if (magic.count("_le_") == 0){
                r += "inline bool operator<=(const " + selfType + "& _a, const " + selfType + "& _b) {\n";
                r += "    return !(_b < _a);\n";
                r += "}\n\n";
            }
            if (magic.count("_ge_") == 0){
                r += "inline bool operator>=(const " + selfType + "& _a, const " + selfType + "& _b) {\n";
                r += "    return !(_a < _b);\n";
                r += "}\n\n";
            }
        }
        return r;
    }

    bool needsStringInclude() const override {
        for (const auto& f : fields){
            if (f.typeName == "string") return true;
            if (f.init && f.init->needsStringInclude()) return true;
        }
        for (const auto& m : methods){
            if (m.returnType == "string") return true;
            for (const auto& p : m.params){
                if (p.type == "string") return true;
            }
            if (m.body && m.body->needsStringInclude()) return true;
        }
        return false;
    }

    std::string forwardDecl() const override {
        if (isAppend) return "";   //  append  class Player;
        std::string r;
        if (!templateParams.empty()){
            r += "template <";
            for (std::size_t i = 0; i < templateParams.size(); ++i){
                if (i > 0) r += ", ";
                r += "typename " + templateParams[i];
            }
            r += ">\n";
        }
        r += "class " + name + ";";
        return r;
    }

    std::string toCImpl() const override {
        std::string r;
        if (!templateParams.empty()) return r;
        for (const auto& m : methods){
            if (m.isDtor && m.body){
                r += name + "::~" + name + "() { _del_(); }\n";
                break;
            }
        }
        for (const auto& m : methods){
            if (!m.body || m.isCtor || m.isDtor || m.isOverride) continue;
            bool variadic = false;
            for (const auto& p : m.params) if (p.isVariadic) variadic = true;
            if (variadic) continue;
            r += mapTypeToC(m.returnType.empty() ? "void" : m.returnType);
            r += " " + name + "::" + m.name + "(";
            for (std::size_t i = 0; i < m.params.size(); ++i){
                if (i > 0) r += ", ";
                r += vox_gen_param(m.params[i], false);
            }
            r += ")";
            if (!m.isStatic) r += " const";
            r += " {\n";
            for (const auto& p : m.params){
                if (p.constraint.has_value()){
                    r += "    " + p.constraint->toCCheck(p.name) + "\n";
                }
            }
            VoxCodegenFunctionScope codegenScope(name + "." + m.name);
            r += m.body->toC();
            r += "}\n";
        }
        return r;
    }

    bool isTopLevelDefinition() const override { return true; }
};

class SemicolonNode : public AstNode {
public:
    std::string toString() const override { return "Semicolon()"; }
    std::string toC() const override { return ""; }
};

class EndNode : public AstNode {
public:
    std::string toString() const override { return "END()"; }
    std::string toC() const override { return ""; }
};

// ===================== ProgramNode =====================
class ProgramNode : public AstNode {
public:
    std::string sourceFile;   // 
    std::string sourceText;
    std::vector<AstNodePtr> statements;
    ProgramNode() = default;
    explicit ProgramNode(std::vector<AstNodePtr> argStatements)
        : statements(std::move(argStatements)) {}
    void add(AstNodePtr node){ statements.push_back(std::move(node)); }

    std::string toString() const override {
        std::string result;
        for (std::size_t i = 0; i < statements.size(); ++i){
            result += statements[i]->toString();
            if (i + 1 < statements.size()) result += "\n";
        }
        return result;
    }

    std::string toCModuleHeader() const {
        std::string r = "#include \"vox_runtime.h\"\n";
        std::string includes;
        for (const auto& stmt : statements){
            if (auto ns = std::dynamic_pointer_cast<NamespaceNode>(stmt)){
                if (ns->name.rfind("vox_mod_", 0) == 0) ns->collectIncludes(includes);
            }
        }
        if (!includes.empty()) r += includes + "\n";
        for (const auto& stmt : statements){
            if (auto ns = std::dynamic_pointer_cast<NamespaceNode>(stmt)){
                if (ns->name.rfind("vox_mod_", 0) == 0) r += ns->toCHeader() + "\n";
            }
        }
        return r;
    }

    std::string toCModuleImpl() const {
        std::string r = "#include \"vox_modules.hpp\"\n\n";
        for (const auto& stmt : statements){
            if (auto ns = std::dynamic_pointer_cast<NamespaceNode>(stmt)){
                if (ns->name.rfind("vox_mod_", 0) == 0) r += ns->toCImpl() + "\n";
            }
        }
        return r;
    }

    //   const 
    //   const 
    //    main 
    std::set<std::string> constFieldClassNames() const {
        std::set<std::string> r;
        for (const auto& stmt : statements){
            if (auto cls = std::dynamic_pointer_cast<ClassNode>(stmt)){
                for (const auto& f : cls->fields){
                    if (f.isConst && !f.isStatic){ r.insert(cls->name); break; }
                }
            }
        }
        return r;
    }

    //  namespace 
    //    const  main  TU 
    //    vox_app_unit_*.cpp  vox run  DLL
    //    `Window c = init();` DllMain
    //    loader lock SDL  init/WASAPI  loader lock
    //   
    //   prefix TU  "inline " TU
    std::string globalStorageToC(const VariableDeclNode& var,
                                 const std::set<std::string>& constFieldClasses,
                                 const std::string& prefix) const {
        std::string result;
        std::string rawType = mapTypeToC(var.typeName);
        std::string baseType = rawType;
        //  
        if (var.isReactive) baseType = "vox::Reactive<" + rawType + ">";

        std::set<std::string> enumNames;
        for (const auto& stmt : statements){
            if (auto en = std::dynamic_pointer_cast<EnumNode>(stmt)){
                enumNames.insert(en->name);
            }
        }
        auto isBuiltinCType = [&](const std::string& t){
            std::string tShort = t;
            auto sp = tShort.rfind("::");
            if (sp != std::string::npos) tShort = tShort.substr(sp + 2);
            return t == "int" || t == "int8_t" || t == "int16_t" || t == "int32_t" || t == "int64_t"
                || t == "uint8_t" || t == "uint16_t" || t == "uint32_t" || t == "uint64_t"
                || t == "bool" || t == "char" || t == "float" || t == "double"
                || t == "void"
                || t.compare(0, 5, "vox::") == 0
                || t.compare(0, 14, "std::function<") == 0   //  
                || enumNames.count(t) > 0
                || vox_enum_type_names().count(tShort) > 0;  //   NoInit 
        };

        if (var.typeName == "any"){
            for (std::size_t i = 0; i < var.names.size(); ++i){
                std::string cppName = "vox_g_" + var.names[i];
                if (var.isConst && i < var.values.size() && var.values[i]){
                    result += prefix + "const " + baseType + " " + cppName
                            + "{" + var.values[i]->toC() + "};\n";
                } else {
                    result += prefix + baseType + " " + cppName + "{vox::Any()};\n";
                }
            }
            return result;
        }

        //   T?  {}
        if (!var.typeName.empty() && var.typeName.back() == '?'){
            for (std::size_t i = 0; i < var.names.size(); ++i){
                std::string cppName = "vox_g_" + var.names[i];
                result += prefix + baseType + " " + cppName + "{};\n";
            }
            return result;
        }

        if (var.isConst){
            for (std::size_t i = 0; i < var.names.size(); ++i){
                std::string cppName = "vox_g_" + var.names[i];
                result += prefix + "const " + baseType + " " + cppName;
                if (i < var.values.size() && var.values[i]){
                    std::string initC = var.values[i]->toC();
                    if (!var.isReactive && vox_is_shared_owned(var.typeName)) {
                        initC = "vox::vox_adapt_new_value<" + baseType + ">(" + initC + ")";
                    }
                    result += " = " + initC;
                }
                result += ";\n";
            }
            return result;
        }

        for (std::size_t i = 0; i < var.names.size(); ++i){
            std::string cppName = "vox_g_" + var.names[i];

            //  Reactive  {}  NoInit
            if (var.isReactive){
                if (i < var.values.size() && var.values[i]){
                    result += prefix + baseType + " " + cppName + "{" + var.values[i]->toC() + "};\n";
                } else {
                    result += prefix + baseType + " " + cppName + "{};\n";
                }
                continue;
            }

            if (isBuiltinCType(rawType)){
                result += prefix + baseType + " " + cppName + "{};\n";
            } else {
                std::string clsName = var.typeName;
                auto pos = clsName.rfind("::");
                if (pos != std::string::npos){
                    clsName = clsName.substr(pos + 2);
                }
                if (constFieldClasses.count(clsName) > 0){
                    if (i < var.values.size() && var.values[i]){
                        std::string initC = var.values[i]->toC();
                        if (!var.isReactive && vox_is_shared_owned(var.typeName)) {
                            initC = "vox::vox_adapt_new_value<" + baseType + ">(" + initC + ")";
                        }
                        result += prefix + baseType + " " + cppName + "{" + initC + "};\n";
                    } else {
                        result += prefix + baseType + " " + cppName + "{};\n";
                    }
                } else if (baseType.rfind("std::tuple<", 0) == 0 ||
                           baseType.rfind("std::shared_ptr<", 0) == 0 ||
                           baseType.rfind("std::weak_ptr<", 0) == 0){
                    //   tuple  NoInit  {} 
                    result += prefix + baseType + " " + cppName + "{};\n";
                } else {
                    result += prefix + baseType + " " + cppName + "{vox::NoInit()};\n";
                }
            }
        }
        return result;
    }

    std::string toCRootExceptionClasses() const {
        std::string r;
        for (const auto& stmt : statements){
            if (auto cls = std::dynamic_pointer_cast<ClassNode>(stmt)){
                bool isExc = false;
                for (const auto& b : cls->bases){
                    if (b == "Exception" || b == "vox::Exception"){ isExc = true; break; }
                }
                if (isExc) r += cls->toC() + "\n";
            }
        }
        return r;
    }

    std::string toCRootSignals() const {
        std::string r;
        for (const auto& stmt : statements){
            if (auto sig = std::dynamic_pointer_cast<SignalDeclNode>(stmt)) r += sig->toC() + "\n";
        }
        return r;
    }

    std::string toCRootHeader() const {
        std::string r = "#include \"vox_modules.hpp\"\n\n";
        r += toCRootEnums();
        r += toCRootExceptionClasses();
        r += toCRootForwardDecls();
        r += toCRootSignals();
        r += toCRootUsings();
        //  
        //   
        for (const auto& stmt : statements){
            auto fn = std::dynamic_pointer_cast<FunctionDeclNode>(stmt);
            if (!fn || fn->isExtern || fn->isPrivate) continue;
            if (!fn->templateParams.empty()) continue;
            bool variadicFn = false;
            for (const auto& p : fn->params) if (p.isVariadic) variadicFn = true;
            if (variadicFn) continue;
            r += fn->toCDecl() + "\n";
        }
        std::string cn;
        for (const auto& stmt : statements){
            if (auto ns = std::dynamic_pointer_cast<NamespaceNode>(stmt)){
                if (ns->name.rfind("vox_mod_", 0) != 0) r += ns->toCHeader() + "\n";
            } else if (stmt->isClassLike(cn)) {
                VoxExternalMethodsScope scope(true);
                r += stmt->toC() + "\n";
            } else if (auto fn = std::dynamic_pointer_cast<FunctionDeclNode>(stmt)){
                if (fn->isExtern) continue;
                bool variadicFn = false;
                for (const auto& p : fn->params) if (p.isVariadic) variadicFn = true;
                if (!fn->templateParams.empty() || variadicFn) r += fn->toC() + "\n";
                else r += fn->toCDecl() + "\n";
            } else if (auto var = std::dynamic_pointer_cast<VariableDeclNode>(stmt)){
                r += var->toCExtern();
            }
        }
        return r;
    }

    std::string toCRootImpl() const {
        std::string r;
        for (const auto& stmt : statements){
            if (auto ns = std::dynamic_pointer_cast<NamespaceNode>(stmt)){
                if (ns->name.rfind("vox_mod_", 0) != 0) r += ns->toCImpl() + "\n";
            } else {
                std::string cn;
                if (stmt->isClassLike(cn)) r += stmt->toCImpl() + "\n";
                else if (auto fn = std::dynamic_pointer_cast<FunctionDeclNode>(stmt)){
                    if (!fn->isExtern && fn->body && fn->templateParams.empty()) r += fn->toC() + "\n";
                } else if (auto var = std::dynamic_pointer_cast<VariableDeclNode>(stmt)){
                    std::string vc = var->toC();
                    for (std::size_t p = 0; (p = vc.find("[=]", p)) != std::string::npos; ) vc.replace(p, 3, "[]");
                    for (std::size_t p = 0; (p = vc.find("[&]", p)) != std::string::npos; ) vc.replace(p, 3, "[]");
                    r += vc + "\n";
                }
            }
        }
        return r;
    }

    std::string toCRootUsings() const {
        // 
        std::set<std::string> appGlobals;
        for (const auto& stmt : statements) {
            if (auto var = std::dynamic_pointer_cast<VariableDeclNode>(stmt)) {
                for (const auto& n : var->names) appGlobals.insert(n);
            }
        }
        std::string r;
        for (const auto& stmt : statements){
            if (auto ns = std::dynamic_pointer_cast<NamespaceNode>(stmt)){
                if (ns->name.rfind("vox_mod_", 0) != 0) continue;
                //  using namespace
                //  private 
                bool collides = false;
                for (const auto& s2 : ns->statements) {
                    if (auto v = std::dynamic_pointer_cast<VariableDeclNode>(s2)) {
                        for (const auto& n : v->names) {
                            if (appGlobals.count(n)) { collides = true; break; }
                        }
                    }
                    if (collides) break;
                }
                if (!collides) r += "using namespace " + ns->name + ";\n";
            }
        }
        return r;
    }

    std::string toCRootEnums() const {
        std::string r;
        for (const auto& stmt : statements){
            if (auto en = std::dynamic_pointer_cast<EnumNode>(stmt)) r += en->toC() + "\n";
        }
        return r;
    }

    std::string toCRootForwardDecls() const {
        std::string r;
        for (const auto& stmt : statements){
            std::string d = stmt->forwardDecl();
            if (!d.empty()) r += d + "\n";
        }
        return r;
    }

    std::string toCRootNamespaces() const {
        std::string r;
        for (const auto& stmt : statements){
            if (auto ns = std::dynamic_pointer_cast<NamespaceNode>(stmt)){
                if (ns->name.rfind("vox_mod_", 0) != 0) r += ns->toC() + "\n";
            }
        }
        return r;
    }

    std::string toC() const override {
        VoxCodegenSourceScope sourceScope(sourceFile, sourceText);
        vox_codegen_program_split() = 0;

        std::string result;
        //  PCH vox_runtime.h  include
        //    g++ 
        //    include  <iostream> / <string> / <vector> / <map>
        //   / <functional> / <tuple> / <cstdint> / <initializer_list> / <utility>
        //   
        result += "#include \"vox_runtime.h\"\n\n";

        // ----  ImportNode#include "xxx.h" ----
        std::string topIncludes;
        for (const auto& stmt : statements){
            if (stmt->isHeaderInclude()){
                topIncludes += stmt->headerIncludeLine() + "\n";
            }
        }
        if (!topIncludes.empty()){
            result += topIncludes + "\n";
        }

        // ----  ----
        for (const auto& stmt : statements){
            if (auto c = std::dynamic_pointer_cast<ClassNode>(stmt)){
                bool isExc = false;
                for (const auto& b : c->bases){
                    if (b == "Exception" || b == "vox::Exception") {
                        isExc = true; 
                        break;
                    }
                }
                if (isExc) {
                    //   vox::Exception
                    result += c->toC() + "\n";
                }
            }
        }

        // ----  ExternBlockNode ----
        for (const auto& stmt : statements){
            if (std::dynamic_pointer_cast<ExternBlockNode>(stmt)){
                result += stmt->toC() + "\n";
            }
        }

        //   class / enum 
        for (const auto& stmt : statements){
            if (auto cls = std::dynamic_pointer_cast<ClassNode>(stmt)){
                result += cls->forwardDecl() + "\n";
            }
            else if (auto en = std::dynamic_pointer_cast<EnumNode>(stmt)){
                result += en->forwardDecl() + "\n";
            }
        }

        //   tag is List<Alpha> 
        //      namespace X {} 
        {
            std::function<void(const AstNodePtr&, const std::string&)> emitTags =
                [&](const AstNodePtr& n, const std::string& prefix){
                    if (!n) return;

                    if (auto cls = std::dynamic_pointer_cast<ClassNode>(n)){
                        if (cls->isPrivate) return;
                        if (cls->isAppend || cls->isInterface) return;
                        if (!cls->templateParams.empty())      return;  // 

                        std::string fullName = prefix.empty()
                                             ? cls->name
                                             : (prefix + "::" + cls->name);
                        const char* kw = cls->isStruct ? "struct " : "class ";

                        // 1)  "a::b::C"  {"a","b","C"}
                        std::vector<std::string> segs;
                        {
                            std::size_t start = 0;
                            while (true){
                                auto p = fullName.find("::", start);
                                if (p == std::string::npos){
                                    segs.push_back(fullName.substr(start));
                                    break;
                                }
                                segs.push_back(fullName.substr(start, p - start));
                                start = p + 2;
                            }
                        }

                        // 2) 
                        //    namespace a { namespace b { class C; } }
                        for (std::size_t i = 0; i + 1 < segs.size(); ++i){
                            result += "namespace " + segs[i] + " { ";
                        }
                        result += std::string(kw) + segs.back() + "; ";
                        for (std::size_t i = 0; i + 1 < segs.size(); ++i){
                            result += "} ";
                        }
                        result += "\n";

                        // 3) 
                        result += "namespace vox { template <> struct VoxTagOf<"
                                + fullName + "> { static std::string get(){ return \""
                                + cls->name + "\"; } }; }\n";
                        return;
                    }

                    if (auto ns = std::dynamic_pointer_cast<NamespaceNode>(n)){
                        std::string np = prefix.empty()
                                       ? ns->name
                                       : (prefix + "::" + ns->name);
                        for (const auto& s : ns->statements) emitTags(s, np);
                    }
                };
            for (const auto& stmt : statements) emitTags(stmt, "");
            result += "\n";
        }

        //  namespace  class  namespace
        std::function<void(const std::shared_ptr<NamespaceNode>&, const std::string&)> emitNsForward =
            [&](const std::shared_ptr<NamespaceNode>& ns, const std::string& indent){
                std::string inner;
                std::set<std::string> seen;
                for (const auto& s : ns->statements){
                    if (auto cls = std::dynamic_pointer_cast<ClassNode>(s)){
                        if (cls->isPrivate) continue;
                        std::string decl = cls->forwardDecl();
                        if (!decl.empty() && seen.insert(cls->name).second){
                            inner += indent + "    " + decl + "\n";
                        }
                    }
                    else if (auto fn = std::dynamic_pointer_cast<FunctionDeclNode>(s)){
                        if (fn->isPrivate || fn->isExtern) continue;

                        //  "/"
                        auto isSimpleType = [](const std::string& t) {
                            if (t == "void" || t == "bool" || t == "char" ||
                                t == "int"  || t == "float" || t == "double" ||
                                t == "string" || t == "any" ||
                                t == "int8" || t == "int16" ||
                                t == "int32" || t == "int64" ||
                                t == "uint8" || t == "uint16" ||
                                t == "uint32" || t == "uint64")
                                return true;
                            if (t.compare(0, 5, "List<") == 0) return true;
                            if (t.compare(0, 5, "Dict<") == 0) return true;
                            if (t.compare(0, 10, "FinalList<") == 0) return true;
                            if (t.compare(0, 10, "FinalDict<") == 0) return true;
                            //   / 
                            if (!t.empty() && std::isupper(static_cast<unsigned char>(t[0]))) return true;
                            return false;
                        };
                        if (!isSimpleType(fn->returnType)) continue;
                        bool allSimple = true;
                        for (const auto& p : fn->params){
                            if (!isSimpleType(p.type)){ allSimple = false; break; }
                        }
                        if (!allSimple) continue;

                        std::string sig;
                        bool hasVariadic = false;
                        for (const auto& p : fn->params){
                            if (p.isVariadic){ hasVariadic = true; break; }
                        }
                        if (!fn->templateParams.empty() || hasVariadic){
                            sig += "template <";
                            bool firstTpl = true;
                            for (std::size_t i = 0; i < fn->templateParams.size(); ++i){
                                if (!firstTpl) sig += ", ";
                                firstTpl = false;
                                sig += "typename " + fn->templateParams[i];
                            }
                            if (hasVariadic){
                                if (!firstTpl) sig += ", ";
                                sig += "typename... __VoxVariadic";
                            }
                            sig += ">\n" + indent + "    ";
                        }
                        sig += mapTypeToC(fn->returnType) + " " + vox_safe_cpp_name(fn->name) + "(";
                        for (std::size_t i = 0; i < fn->params.size(); ++i){
                            if (i > 0) sig += ", ";
                            const Param& p = fn->params[i];
                            if (p.isVariadic){
                                sig += "__VoxVariadic...";
                            } else {
                                sig += vox_gen_param(p, false); //  
                            }
                        }
                        sig += ");";
                        if (seen.insert("fn:" + fn->name).second){
                            inner += indent + "    " + sig + "\n";
                        }
                    }
                    else if (auto en = std::dynamic_pointer_cast<EnumNode>(s)){
                        std::string decl = en->forwardDecl();
                        if (!decl.empty() && seen.insert(en->name).second){
                            inner += indent + "    " + decl + "\n";
                        }
                    }
                    else if (auto sub = std::dynamic_pointer_cast<NamespaceNode>(s)){
                        inner += indent + "    namespace " + sub->name + " {\n";
                        std::set<std::string> subSeen;
                        for (const auto& ss : sub->statements){
                            if (auto scls = std::dynamic_pointer_cast<ClassNode>(ss)){
                                std::string decl = scls->forwardDecl();
                                if (!decl.empty() && subSeen.insert(scls->name).second){
                                    inner += indent + "        " + decl + "\n";
                                }
                            }
                        }
                        inner += indent + "    }\n";
                    }
                }
                if (!inner.empty()){
                    result += indent + "namespace " + ns->name + " {\n" + inner + indent + "}\n";
                }
            };

            
        for (const auto& stmt : statements){
            if (auto ns = std::dynamic_pointer_cast<NamespaceNode>(stmt)){
                emitNsForward(ns, "");
            }
        }
        result += "\n";

        //  " const "
        std::set<std::string> classesWithConstField;
        for (const auto& stmt : statements){
            if (auto cls = std::dynamic_pointer_cast<ClassNode>(stmt)){
                for (const auto& f : cls->fields){
                    if (f.isConst && !f.isStatic){
                        classesWithConstField.insert(cls->name);
                        break;
                    }
                }
            }
        }

        // ----  namespace / enum  ----
        for (const auto& stmt : statements){
            if (!stmt->isTopLevelDefinition()) continue;
            if (std::dynamic_pointer_cast<ClassNode>(stmt)) continue;
            if (std::dynamic_pointer_cast<VariableDeclNode>(stmt)) continue;
            if (std::dynamic_pointer_cast<FunctionDeclNode>(stmt)) continue;

            result += stmt->toC();
            result += "\n\n";
        }

        //   #include namespace/tag
        //      Lib PCH ///main
        //     compileToExe  offset 
        vox_codegen_program_split() = result.size();

        //  
        //   C++ 
        for (const auto& stmt : statements){
            auto fn = std::dynamic_pointer_cast<FunctionDeclNode>(stmt);
            if (!fn || fn->isExtern || fn->isPrivate) continue;
            if (!fn->templateParams.empty()) continue;
            bool variadicFn = false;
            for (const auto& p : fn->params) if (p.isVariadic) variadicFn = true;
            if (variadicFn) continue;
            result += fn->toCDecl() + "\n";
        }

        // ----   extern  ----
        //    C++ 
        //   extern  C++ 
        //    /  / 
        std::set<std::string> earlyDeclaredGlobals;

        for (const auto& stmt : statements){
            auto var = std::dynamic_pointer_cast<VariableDeclNode>(stmt);
            if (!var || !var->isGlobal) continue;

            std::string baseType = mapTypeToC(var->typeName);
            if (var->typeName == "any"){
                baseType = "vox::Any";
            }
            if (var->isReactive){
                baseType = "vox::Reactive<" + baseType + ">";
            }

            // All global types are declared before class definitions so a
            // class method can reference a global declared later in source
            // (e.g. global List<Bullet> used by Bullet._del_). Class types
            // have forward declarations above this point.
            for (const auto& n : var->names){
                result += std::string(var->isConst ? "extern const " : "extern ")
                        + baseType + " vox_g_" + n + ";\n";
                earlyDeclaredGlobals.insert(n);
            }
        }
        result += "\n";

        // Global variable accessor helpers: prototypes first, then definitions,
        // so class methods and helper bodies can call each other regardless of
        // declaration order.
        {
            std::string accProtos, accDefs;
            for (const auto& stmt : statements) {
                auto var = std::dynamic_pointer_cast<VariableDeclNode>(stmt);
                if (!var || !var->isGlobal) continue;
                for (std::size_t i = 0; i < var->names.size(); ++i) {
                    if (i >= var->accessors.size() || !var->accessors[i]) continue;
                    const auto& sp = var->accessors[i];
                    const std::string cname = vox_safe_cpp_name(var->names[i]);
                    const std::string raw = "vox_g_" + cname;
                    const std::string ctype = mapTypeToC(var->typeName);
                    if (sp->readBody) {
                        accProtos += "inline " + ctype + " vox_acc_get_" + raw + "();\n";
                        accDefs += "inline " + ctype + " vox_acc_get_" + raw + "() {\n"
                                 + sp->readBody->toC() + "}\n";
                    }
                    if (sp->writeBody) {
                        accProtos += "inline void vox_acc_set_" + raw + "(" + ctype + " value);\n";
                        accDefs += "inline void vox_acc_set_" + raw + "(" + ctype + " value) {\n"
                                 + sp->writeBody->toC() + "}\n";
                    }
                }
            }
            if (!accProtos.empty()) result += accProtos + "\n" + accDefs + "\n";
        }

        // ----   ----
        //    / 
        //   
        //    =  + 
        //   
        std::vector<std::shared_ptr<ClassNode>> classDefs;
        std::vector<std::string> classText;
        std::map<std::string, int> classPos;

        for (const auto& stmt : statements){
            auto cls = std::dynamic_pointer_cast<ClassNode>(stmt);
            if (!cls) continue;

            //  
            bool isExc = false;
            for (const auto& b : cls->bases){
                if (b == "Exception" || b == "vox::Exception"){ isExc = true; break; }
            }
            if (isExc) continue;

            //  CanAppend  + Append 
            //    classPos["AppendClass"]  Append 
            //    Append 
            //    `AppendClass_setName`  incomplete type
            if (!classPos.count(cls->name)){
                classPos[cls->name] = static_cast<int>(classDefs.size());
            }
            classDefs.push_back(cls);
            classText.push_back(cls->toC());
        }

        //  C++ vox_g_xxx 
        std::map<std::string, std::string> globalVarClassName;
        for (const auto& stmt : statements){
            auto var = std::dynamic_pointer_cast<VariableDeclNode>(stmt);
            if (!var || !var->isGlobal) continue;

            std::string t = var->typeName;
            auto cut = t.find_first_of("<?[ ");
            if (cut != std::string::npos) t = t.substr(0, cut);
            auto p = t.rfind("::");
            if (p != std::string::npos) t = t.substr(p + 2);
            auto d = t.rfind('.');
            if (d != std::string::npos) t = t.substr(d + 1);

            for (const auto& n : var->names){
                globalVarClassName["vox_g_" + n] = t;
            }
        }

        const std::size_t classCount = classDefs.size();
        std::vector<std::set<int>> classDeps(classCount);

        for (std::size_t i = 0; i < classCount; ++i){
            std::set<std::string> ids;
            std::string cur;

            //  "" / 
            //    FrameGuard("", , "", ...)
            //    E:\...\Flappy Bird\...  Bird
            //   
            const std::string& text = classText[i];
            for (std::size_t k = 0; k < text.size(); ++k){
                char ch = text[k];

                if (ch == '"' || ch == '\''){
                    if (!cur.empty()){ ids.insert(cur); cur.clear(); }
                    char quote = ch;
                    ++k;
                    while (k < text.size()){
                        if (text[k] == '\\'){ k += 2; continue; }
                        if (text[k] == quote) break;
                        ++k;
                    }
                    continue;
                }

                unsigned char uc = static_cast<unsigned char>(ch);
                if (std::isalnum(uc) || ch == '_'){
                    cur += ch;
                } else if (!cur.empty()){
                    ids.insert(cur);
                    cur.clear();
                }
            }
            if (!cur.empty()) ids.insert(cur);

            for (const auto& id : ids){
                auto cit = classPos.find(id);
                if (cit != classPos.end() && cit->second != static_cast<int>(i)){
                    classDeps[i].insert(cit->second);
                }
                auto git = globalVarClassName.find(id);
                if (git != globalVarClassName.end()){
                    auto gt = classPos.find(git->second);
                    if (gt != classPos.end() && gt->second != static_cast<int>(i)){
                        classDeps[i].insert(gt->second);
                    }
                }
            }
        }

        // A dependency cycle between classes (e.g. BulletManager <->
        // Bullet) cannot be solved by reordering inline class definitions.
        // For classes on a cycle, emit method declarations in the class and
        // move method bodies out-of-line after all class definitions.
        std::vector<std::vector<bool>> voxReach(classCount,
                                                std::vector<bool>(classCount, false));
        for (std::size_t i = 0; i < classCount; ++i)
            for (int dep : classDeps[i]) voxReach[i][dep] = true;
        for (std::size_t k = 0; k < classCount; ++k)
            for (std::size_t i = 0; i < classCount; ++i)
                if (voxReach[i][k])
                    for (std::size_t j = 0; j < classCount; ++j)
                        if (voxReach[k][j]) voxReach[i][j] = true;
        std::vector<bool> voxDeferredClasses(classCount, false);
        for (std::size_t i = 0; i < classCount; ++i) {
            for (int dep : classDeps[i]) {
                if (voxReach[dep][i]) { voxDeferredClasses[i] = true; break; }
            }
        }
        for (std::size_t i = 0; i < classCount; ++i) {
            if (!voxDeferredClasses[i]) continue;
            VoxExternalMethodsScope scope(true);
            classText[i] = classDefs[i]->toC();
        }

        std::vector<int> classIndeg(classCount, 0);
        std::vector<std::vector<int>> classDependents(classCount);
        for (std::size_t i = 0; i < classCount; ++i){
            for (int dep : classDeps[i]){
                classDependents[dep].push_back(static_cast<int>(i));
                classIndeg[i]++;
            }
        }

        std::vector<int> classOrder;
        classOrder.reserve(classCount);
        std::vector<bool> classPlaced(classCount, false);

        for (std::size_t k = 0; k < classCount; ++k){
            int pick = -1;
            // 
            for (std::size_t i = 0; i < classCount; ++i){
                if (!classPlaced[i] && classIndeg[i] == 0){ pick = static_cast<int>(i); break; }
            }
            // 
            if (pick < 0){
                for (std::size_t i = 0; i < classCount; ++i){
                    if (!classPlaced[i]){ pick = static_cast<int>(i); break; }
                }
            }
            classPlaced[pick] = true;
            classOrder.push_back(pick);

            for (int j : classDependents[pick]){
                if (!classPlaced[j] && classIndeg[j] > 0) classIndeg[j]--;
            }
        }

        for (int idx : classOrder){
            result += classText[idx];
            result += "\n\n";
        }
        for (std::size_t i = 0; i < classCount; ++i) {
            if (!voxDeferredClasses[i]) continue;
            result += classDefs[i]->toCImpl();
            result += "\n\n";
        }

        //   extern   
        //   optional / List / Reactive 
        for (const auto& stmt : statements){
            if (auto var = std::dynamic_pointer_cast<VariableDeclNode>(stmt)){
                if (var->isGlobal){
                    std::string rawType = mapTypeToC(var->typeName);
                    std::string baseType = rawType;

                    //   Reactive
                    if (var->isReactive) {
                        baseType = "vox::Reactive<" + rawType + ">";
                    }

                    //  any  vox::Any
                    if (var->typeName == "any"){
                        baseType = "vox::Any";
                    } else {
                        baseType = mapTypeToC(var->typeName);
                    }
                    //   Reactive
                    if (var->isReactive) {
                        baseType = "vox::Reactive<" + baseType + ">";
                    }
                    for (const auto& n : var->names){
                        if (earlyDeclaredGlobals.count(n)) continue;   //  
                        if (var->isConst){
                            result += "extern const " + baseType + " vox_g_" + n + ";\n";
                        } else {
                            result += "extern " + baseType + " vox_g_" + n + ";\n";
                        }
                    }
                }
            }
        }
        result += "\n";

        // ----   ----
        std::set<std::string> enumNames;
        for (const auto& stmt : statements){
            if (auto en = std::dynamic_pointer_cast<EnumNode>(stmt)){
                enumNames.insert(en->name);
            }
        }

        // ---- "" ----
        auto isBuiltinCType = [&](const std::string& t){
            std::string tShort = t;
            auto sp = tShort.rfind("::");
            if (sp != std::string::npos) tShort = tShort.substr(sp + 2);
            return t == "int" || t == "int8_t" || t == "int16_t" || t == "int32_t" || t == "int64_t"
                || t == "uint8_t" || t == "uint16_t" || t == "uint32_t" || t == "uint64_t"
                || t == "bool" || t == "char" || t == "float" || t == "double"
                || t == "void"
                || t.compare(0, 5, "vox::") == 0
                || t.compare(0, 14, "std::function<") == 0   //  
                || enumNames.count(t) > 0
                || vox_enum_type_names().count(tShort) > 0;  //   NoInit 
        };

        for (const auto& stmt : statements){
            if (auto var = std::dynamic_pointer_cast<VariableDeclNode>(stmt)){
                if (var->isGlobal){
                    //   main 
                    result += globalStorageToC(*var, classesWithConstField, "inline ");
                }
            }
        }
        result += "\n";

        // ----  ----
        for (const auto& stmt : statements){
            if (auto fn = std::dynamic_pointer_cast<FunctionDeclNode>(stmt)){
                if (fn->isExtern) continue;

                bool hasVariadic = false;
                for (const auto& p : fn->params){
                    if (p.isVariadic){ hasVariadic = true; break; }
                }

                //   + variadic
                if (!fn->templateParams.empty() || hasVariadic){
                    result += "template <";
                    bool first = true;
                    for (const auto& p : fn->templateParams){
                        if (!first) result += ", ";
                        first = false;
                        result += "typename " + p;
                    }
                    if (hasVariadic){
                        if (!first) result += ", ";
                        result += "typename... __VoxVariadic";
                    }
                    result += ">\n";
                }
                result += mapTypeToC(fn->returnType) + " " + vox_safe_cpp_name(fn->name) + "(";
                for (std::size_t i = 0; i < fn->params.size(); ++i){
                    if (i > 0) result += ", ";
                    const Param& p = fn->params[i];
                    if (p.isVariadic){
                        result += "__VoxVariadic...";
                    } else {
                        result += vox_gen_param(p, false); //  
                    }
                }
                result += ");\n";
            }
        }
        result += "\n";

        if (vox_codegen_hot_stmt_wanted()) {
            result += "#include \"vox_hot_stmt_meta.hpp\"\n";
            result += "#include \"vox_hot_helpers.hpp\"\n\n";
        }

        // ----  ----
        for (const auto& stmt : statements){
            if (auto fn = std::dynamic_pointer_cast<FunctionDeclNode>(stmt)){
                std::string code = fn->toC();
                if (code.empty()) continue;    //   / extern  / 
                result += code;
                result += "\n\n";
            }
        }

        result += "// VOX_GEN_MARK_8\n";
        // ---- main ----
        result += "int main(int argc, char** argv) {\n";
        result += "    vox::vox_init_console();\n";
        result += "    vox_set_main_source(\""
                + escapeCString(sourceFile) + "\");\n";
        result += "    vox_cli_init(argc, argv);\n";   // 
        result += "    vox::vox_point_check_install();\n"; // optional --point-check native crash reporting
        //  main  FrameGuard
        VoxCodegenFunctionScope mainBodyScope("");
        VoxHotCodegenFunctionScope hotMainScope(
            vox_codegen_hot_stmt_wanted(), "main", "main");
        int hotMainSeq = 0;
        auto emitMainStatement = [&](const AstNodePtr& node, const std::string& text) {
            std::string path = vox_codegen_hot_stmt_block_path() + "/s" + std::to_string(hotMainSeq++);
            bool safe = vox_codegen_hot_stmt_active() &&
                        vox_codegen_hot_stmt_disable_depth() == 0 && node != nullptr &&
                        vox_codegen_hot_statement_safe(text);
            if (safe) {
                std::string call = vox_hot_register_stmt_unit(text, path);
                if (!call.empty()) {
                    result += "        " + call + "\n";
                    return;
                }
            }
            result += text;
        };
        result += "    try {\n";
        for (const auto& stmt : statements){
            if (auto ns = std::dynamic_pointer_cast<NamespaceNode>(stmt)){
                if (ns->isPlaceholder) continue;
                result += "        " + ns->name + "::__vox_init_ns_" + ns->name + "();\n";
            }
        }
        {
            bool hasWindowModule = false;
            for (const auto& stmt : statements){
                if (auto ns = std::dynamic_pointer_cast<NamespaceNode>(stmt)){
                    if (ns->name == "vox_mod_Code_window") { hasWindowModule = true; break; }
                }
            }
            if (hasWindowModule)
                result += "        ::vox_window_reset_quit_state();\n";
        }
        for (const auto& stmt : statements){
            if (stmt->isHeaderInclude()) continue;

            // ""
            if (std::dynamic_pointer_cast<FunctionDeclNode>(stmt)) continue;
            if (std::dynamic_pointer_cast<ClassNode>(stmt)) continue;
            if (std::dynamic_pointer_cast<NamespaceNode>(stmt)) continue;
            if (std::dynamic_pointer_cast<ExternBlockNode>(stmt)) continue;
            if (std::dynamic_pointer_cast<ImportNode>(stmt)) continue;
            if (std::dynamic_pointer_cast<SemicolonNode>(stmt)) continue;
            if (std::dynamic_pointer_cast<EndNode>(stmt)) continue;
            if (std::dynamic_pointer_cast<EnumNode>(stmt)) continue;
            if (std::dynamic_pointer_cast<SignalDeclNode>(stmt)) continue;   // 

            //  main ""
            if (auto var = std::dynamic_pointer_cast<VariableDeclNode>(stmt)){
                if (var->isGlobal){
                    if (var->isConst) continue;   //  const 

                    //   main  FrameGuard
                    //    `int x = risky();` /
                    auto emitGlobalInit = [&](const std::string& cppName,
                                              const std::string* valueC){
                        std::string stmtCode = cppName;
                        if (valueC) stmtCode += " = " + *valueC;
                        stmtCode += ";";
                        std::string emitted = "        "
                                + vox_codegen_wrap_statement(stmtCode, var->line)
                                + "\n";
                        emitMainStatement(stmt, emitted);
                    };

                    //  any main 
                    //   const any  isConst 
                    if (var->typeName == "any"){
                        for (std::size_t i = 0; i < var->names.size(); ++i){
                            std::string cppName = "vox_g_" + var->names[i];
                            std::string valueC;
                            const std::string* pValue = nullptr;
                            if (i < var->values.size() && var->values[i]){
                                valueC = var->values[i]->toC();
                                pValue = &valueC;
                            }
                            emitGlobalInit(cppName, pValue);
                        }
                        continue;
                    }
                    //  " const "
                    std::string baseType = mapTypeToC(var->typeName);
                    if (!isBuiltinCType(baseType)){
                        std::string clsName = var->typeName;
                        auto pos = clsName.rfind("::");
                        if (pos != std::string::npos) clsName = clsName.substr(pos + 2);

                        if (classesWithConstField.count(clsName) > 0){
                            continue;   // 
                        }
                        //  main 
                    }
                    // builtin main 
                    for (std::size_t i = 0; i < var->names.size(); ++i){
                        std::string cppName = "vox_g_" + var->names[i];   // 
                        std::string valueC;
                        const std::string* pValue = nullptr;
                        if (i < var->values.size() && var->values[i]){
                            valueC = var->values[i]->toC();
                            if (!var->isReactive && vox_is_shared_owned(var->typeName)) {
                                valueC = "vox::vox_adapt_new_value<" + baseType + ">(" + valueC + ")";
                            }
                            pValue = &valueC;
                        }
                        emitGlobalInit(cppName, pValue);
                    }
                    continue;
                }
            }

            std::string code = stmt->toC();
            if (code.empty()) continue;

            //   int main  "return;"  "return 0;"
            //   " token " return;  "returned;" 
            {
                std::size_t p = 0;
                while ((p = code.find("return;", p)) != std::string::npos){
                    bool leftOK = (p == 0)
                        || !(std::isalnum(static_cast<unsigned char>(code[p - 1]))
                            || code[p - 1] == '_');
                    if (leftOK){
                        code.replace(p, 7, "return 0;");
                        p += 9;
                    } else {
                        p += 7;
                    }
                }
            }

            //   FrameGuard  
            int ln = 0;
            if (auto a = std::dynamic_pointer_cast<AssignmentNode>(stmt))    ln = a->line;
            else if (auto v = std::dynamic_pointer_cast<VariableDeclNode>(stmt)) ln = v->line;
            else if (auto e = std::dynamic_pointer_cast<ExpressionStatementNode>(stmt)){
                if (e->expr){
                    if (auto c = std::dynamic_pointer_cast<CallNode>(e->expr)) ln = c->line;
                }
            }
            else if (auto r = std::dynamic_pointer_cast<ReturnNode>(stmt))   ln = r->line;
            else if (auto b = std::dynamic_pointer_cast<BreakNode>(stmt))    ln = b->line;
            else if (auto cc = std::dynamic_pointer_cast<ContinueNode>(stmt))ln = cc->line;

            // ExpressionStatementNode / AssignmentNode / ReturnNode  FrameGuard
            bool alreadyHasGuard = (code.find("FrameGuard") != std::string::npos);

            if (auto es = std::dynamic_pointer_cast<ExpressionStatementNode>(stmt)){
                if (es->hasTrace) {
                    alreadyHasGuard = true;
                }
            }

            if (auto as = std::dynamic_pointer_cast<AssignmentNode>(stmt)){
                if (as->hasTrace) {
                    alreadyHasGuard = true;
                }
            }

            if (ln > 0 && !sourceText.empty() && !alreadyHasGuard){
                // ...
                std::string srcLine;
                {
                    std::size_t start = 0;
                    int cl = 1;
                    while (cl < ln){
                        auto pos = sourceText.find('\n', start);
                        if (pos == std::string::npos){ start = sourceText.size(); break; }
                        start = pos + 1;
                        ++cl;
                    }
                    auto end = sourceText.find('\n', start);
                    if (end == std::string::npos) end = sourceText.size();
                    while (end > start && sourceText[end - 1] == '\r') end--;
                    srcLine = sourceText.substr(start, end - start);
                }
                int colStart = 0;
                while (colStart < (int)srcLine.size() && srcLine[colStart] == ' ') colStart++;
                int colLen = (int)srcLine.size() - colStart;

                std::string emitted = "        { vox::FrameGuard _vfg(\""
                    + escapeCString(sourceFile) + "\", "
                    + std::to_string(ln) + ", \""
                    + escapeCString(srcLine) + "\", "
                    + std::to_string(colStart) + ", "
                    + std::to_string(colLen) + ", -1, 0, "
                    + vox_codegen_function_literal() + "); "
                    + code + " }\n";
                emitMainStatement(stmt, emitted);
            } else {
                emitMainStatement(stmt, "        " + code + "\n");
            }
        }
        result += "    } catch (const vox::Exception& e) {\n";
        result += "        std::cout << e.exception() << std::endl;\n";
        result += "        return 1;\n";
        result += "    } catch (const std::exception& e) {\n";      // 
        result += "        std::cerr << \"std::exception: \" << e.what() << std::endl;\n";
        result += "        return 2;\n";
        result += "    }\n";
        result += "    return 0;\n";
        result += "}\n";

        return result;
    }
};

#endif
