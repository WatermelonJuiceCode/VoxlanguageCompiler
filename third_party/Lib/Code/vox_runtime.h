#ifndef VOX_RUNTIME_H
#define VOX_RUNTIME_H

#ifdef _WIN32
    #ifndef SDL_MAIN_HANDLED
    #define SDL_MAIN_HANDLED
    #endif
#endif

#ifdef _WIN32
    // ★ 用 __asm__ 重命名，绕开 windows.h 的宏污染和声明冲突
    //   C++ 里叫 vox_GetModuleFileNameA，汇编层符号是 GetModuleFileNameA
    //   __stdcall 让 32 位下自动修饰为 GetModuleFileNameA@12（匹配 libkernel32.a）
    //   64 位下 __stdcall 被忽略，符号直接是 GetModuleFileNameA
    extern "C" unsigned long __stdcall vox_GetModuleFileNameA(
        void* hModule, char* lpFilename, unsigned long nSize)
        __asm__("GetModuleFileNameA");
#endif

#include <cstdint>
#include <string>
#include <vector>
#include <map>
#include <initializer_list>
#include <utility>
#include <type_traits>
#include <optional>
#include <unordered_map>
#include <future>
#include <mutex>
#include <chrono>
#include <functional>
#include <tuple>
#include <filesystem>
#include <fstream>

#include <coroutine>
#include <thread>
#include <memory>
#include <iostream>

// ---- Windows 控制台 UTF-8 初始化（不依赖 windows.h，避免宏污染） ----
#ifdef _WIN32
extern "C" __declspec(dllimport) int __stdcall SetConsoleOutputCP(unsigned int);
extern "C" __declspec(dllimport) int __stdcall SetConsoleCP(unsigned int);
extern "C" __declspec(dllimport) void* __stdcall GetStdHandle(unsigned long);
extern "C" __declspec(dllimport) int   __stdcall SetConsoleMode(void*, unsigned long);
extern "C" __declspec(dllimport) int __stdcall GetConsoleMode(void*, unsigned long*);
#endif

#ifdef _WIN32
#else
#include <unistd.h>   // readlink
#endif

// ============================================================
// vox::  ——  Vox 语言运行时
// ============================================================

namespace vox {
// 用于"只分配、不构造"的全局变量声明
struct NoInit {};

// ★ Vox 字符串内部是 UTF-8。Windows 的 std::filesystem::path 默认按
//   本地 ANSI 代码页解释窄字符串，遇到中文路径会抛
//   "Cannot convert character sequence: Illegal byte sequence"。
//   统一从 UTF-8 构造路径，非 Windows 平台直接使用原始字符串。
inline std::filesystem::path vox_fs_path(const std::string& s) {
#if defined(_WIN32)
    return std::filesystem::path(
        reinterpret_cast<const char8_t*>(s.c_str()));
#else
    return std::filesystem::path(s);
#endif
}

// ★ 反过来：把 filesystem::path 转回 UTF-8 的 std::string。
//   Windows 的 path::string() 返回本地 ANSI，中文会乱码/抛异常。
inline std::string vox_path_to_utf8(const std::filesystem::path& p) {
#if defined(_WIN32)
    auto u8 = p.u8string();
    return std::string(u8.begin(), u8.end());
#else
    return p.string();
#endif
}

// 颜色开关（由 vox_init_console 检测）
inline bool& vox_color_enabled() {
    static bool v = false;
    return v;
}

// ---------- 调用栈 ----------
struct Frame {
    std::string file;
    int line = 0;
    std::string sourceLine;
    int col1Start = 0, col1Len = 0;
    int col2Start = -1, col2Len = 0;   // -1 表示无第二 span
    std::string funcName;
};

inline std::vector<Frame>& vox_frames() {
    static thread_local std::vector<Frame> s;
    return s;
}

struct FrameGuard {
    FrameGuard(std::string file, int line, std::string code,
               int c1, int l1, int c2, int l2, const char* func){
        vox_frames().push_back({std::move(file), line, std::move(code),
                                 c1, l1, c2, l2, func ? func : ""});
    }
    ~FrameGuard(){
        if (!vox_frames().empty()){
            vox_frames().pop_back();
        }
    }
    FrameGuard(const FrameGuard&) = delete;
    FrameGuard& operator=(const FrameGuard&) = delete;
};

// ★ optional 解引用（空时返回 T{}，不抛异常）
namespace vox_detail {
    template<typename T> struct is_vox_optional_impl : std::false_type {};
    template<typename T> struct is_vox_optional_impl<std::optional<T>> : std::true_type {};
}

template<typename T>
inline T vox_opt_get(const std::optional<T>& o) {
    return o.has_value() ? *o : T{};
}

// ★ 非 optional 普通对象，非 const 版本 → 返回非 const 引用。
//   让 vox_opt_get(x).add(...) / .setXxx(...) 这种 mutation 调用能通过，
//   否则会得到 const T&，非 const 成员函数无法调用（'discards qualifiers'）。
template<typename T,
         typename = std::enable_if_t<
             !vox_detail::is_vox_optional_impl<
                 std::remove_cv_t<std::remove_reference_t<T>>>::value>>
inline T& vox_opt_get(T& v) {
    return v; 
}

// ★ 非 optional 普通对象，const 版本 → 返回 const 引用。
//   临时对象 / const lvalue 只能命中这里（rvalue 不能绑定 T&）。
template<typename T,
         typename = std::enable_if_t<
             !vox_detail::is_vox_optional_impl<
                 std::remove_cv_t<std::remove_reference_t<T>>>::value>>
inline const T& vox_opt_get(const T& v) {
    return v; 
}

// ============================================================
// ★ 异常类定义（Exception）
// ============================================================
class Exception {
public:
    std::string _type, _text, _path, _exceptionCode;
    int _line;
    std::vector<Frame> _trace;
    std::map<std::string, std::string> _locals;

    Exception() : _line(0) {}

    Exception(NoInit) : _line(0) {}

    // ★ 单参便捷构造：运行时内部抛错用（throw vox::Exception("null-access: ...")）
    explicit Exception(std::string m)
        : _type("Exception"), _text(std::move(m)), _line(0) {
        _trace = vox_frames();
        if (!_trace.empty()) {
            const auto& top = _trace.back();
            _path           = top.file;
            _line           = top.line;
            _exceptionCode  = top.sourceLine;
        }
    }

    Exception(std::string t, std::string m)
        : _type(std::move(t)), _text(std::move(m)), _line(0) {
        // ★★★ 核心：自动抓取调用栈，让底层越界也能显示文件和行号 ★★★
        _trace = vox_frames();
        if (!_trace.empty()) {
            const auto& top = _trace.back();
            _path = top.file;
            _line = top.line;
            _exceptionCode = top.sourceLine;
        }
    }
        
    Exception(std::string t, std::string m, std::string p, std::string c, int l)
        : _type(std::move(t)), _text(std::move(m)),
          _path(std::move(p)), _exceptionCode(std::move(c)), _line(l) {
        // 这个是从 Vox 显式 raise 来的，带有完整的 p,c,l，同样抓取一下上下文
        _trace = vox_frames();
    }

    Exception(std::string t, std::string m, std::string p,
              std::string srcLine, int line,
              int c1, int l1, int c2, int l2,
              std::map<std::string, std::string> locals,
              std::string funcName)
        : _type(std::move(t)), _text(std::move(m)),
          _path(std::move(p)),
          _line(line), _locals(std::move(locals))
    {
        _trace = vox_frames();
        Frame f;
        f.file = _path;
        f.line = _line;
        f.sourceLine = srcLine;
        f.col1Start = c1; f.col1Len = l1;
        f.col2Start = c2; f.col2Len = l2;
        f.funcName = std::move(funcName);
        _trace.push_back(std::move(f));

        _exceptionCode = std::move(srcLine);
    }

    // 满足底层多态检查
    virtual bool vox_is_type(const std::string& t) const { return t == "Exception"; } 

    virtual ~Exception() = default;

    bool hasTrace() const { return !_trace.empty(); }

    std::string traceback() const {
        bool color = vox_color_enabled();
        const char* RESET  = color ? "\033[0m"    : "";
        const char* HEADER = color ? "\033[1;31m" : "";
        const char* FILE_C = color ? "\033[1;33m" : "";
        const char* FUNC_C = color ? "\033[1;36m" : "";
        const char* UNDER  = color ? "\033[1;31m" : "";
        const char* LOCALS = color ? "\033[2m"    : "";

        std::string r;
        r += HEADER; r += "Traceback:"; r += RESET; r += "\n";

        for (std::size_t fi = 0; fi < _trace.size(); ++fi) {
            const Frame& fr = _trace[fi];

            r += "  ";
            r += FILE_C;
            r += "File <" + fr.file + "> line " + std::to_string(fr.line);
            r += RESET;

            if (!fr.funcName.empty()) {
                r += ", in ";
                r += FUNC_C;
                r += fr.funcName;
                if (fr.funcName != "<top-level>") {
                    r += "()";
                }
                r += RESET;
            }
            r += "\n";

            int first = 0;
            while (first < (int)fr.sourceLine.size() &&
                   (fr.sourceLine[first] == ' ' || fr.sourceLine[first] == '\t')){
                first++;
            }
            std::string src = fr.sourceLine.substr(first);

            r += "    " + src + "\n";

            std::string ul(src.size(), ' ');

            if (fr.col2Start >= 0) {
                int e1 = 5;
                for (int i = 0; i < e1 && i < (int)ul.size(); i++) ul[i] = '^';
                int p = e1;
                if (p < (int)ul.size() && ul[p] == ' ') p++;
                for (int i = p; i < (int)ul.size(); i++) ul[i] = '~';
            } else {
                int start = fr.col1Start;

                // sourceLine 去掉了行首缩进，列号也要同步调整。
                if (first > 0 && start >= first) {
                    start -= first;
                }

                if (start < 0) {
                    start = 0;
                }

                if (start >= (int)ul.size()) {
                    start = ul.empty() ? 0 : (int)ul.size() - 1;
                }

                int length = fr.col1Len > 0 ? fr.col1Len : 1;
                int end = start + length;

                if (end > (int)ul.size()) {
                    end = (int)ul.size();
                }

                for (int i = start; i < end; ++i) {
                    ul[i] = '^';
                }
            }

            r += "    ";
            r += UNDER; r += ul; r += RESET; r += "\n";

            if (fi == _trace.size() - 1 && !_locals.empty()) {
                for (std::map<std::string, std::string>::const_iterator it = _locals.begin();
                     it != _locals.end(); ++it) {
                    r += "    ";
                    r += LOCALS;
                    r += it->first + " = " + it->second;
                    r += RESET;
                    r += "\n";
                }
            }
        }

        r += HEADER; r += _type; r += RESET;
        r += ": " + _text;
        return r;
    }

    // ★ exception() 直接复用 traceback()
    std::string exception() const {
        return traceback();
    }

    const std::string& message() const { return _text; }
    const std::string& type()    const { return _type; }
    const std::string& path()    const { return _path; }
    const std::string& code()    const { return _exceptionCode; }
    int                line()    const { return _line; }
};

// ---------- 内置异常类 ----------
#define VOX_DEFINE_EXCEPTION(name) \
    class name : public Exception { \
    public: \
        name() : Exception() {} \
        name(std::string t, std::string m) \
            : Exception(std::move(t), std::move(m)) {} \
        name(std::string t, std::string m, std::string p, std::string c, int l) \
            : Exception(std::move(t), std::move(m), std::move(p), std::move(c), l) {} \
        name(std::string t, std::string m, std::string p, std::string sl, \
             int l, int c1, int l1, int c2, int l2, \
             std::map<std::string, std::string> loc, \
             std::string fn) \
            : Exception(std::move(t), std::move(m), std::move(p), std::move(sl), \
                        l, c1, l1, c2, l2, std::move(loc), std::move(fn)) {} \
    };

VOX_DEFINE_EXCEPTION(NameException)
VOX_DEFINE_EXCEPTION(IndexException)
VOX_DEFINE_EXCEPTION(IndexOutException)
VOX_DEFINE_EXCEPTION(TypeException)
VOX_DEFINE_EXCEPTION(SyntaxException)
VOX_DEFINE_EXCEPTION(ZeroDivisionException)
VOX_DEFINE_EXCEPTION(ValueException)
VOX_DEFINE_EXCEPTION(ArgumentException)
VOX_DEFINE_EXCEPTION(FileNotFoundException)
VOX_DEFINE_EXCEPTION(PermissionException)
VOX_DEFINE_EXCEPTION(IOException)
VOX_DEFINE_EXCEPTION(MemoryException)
#undef VOX_DEFINE_EXCEPTION

inline void vox_set_color(bool on) { vox_color_enabled() = on; }


inline void vox_init_console() {
#ifdef _WIN32
    SetConsoleOutputCP(65001);
    SetConsoleCP(65001);
    void* hOut = GetStdHandle((unsigned long)-11);
    if (hOut && hOut != (void*)-1) {
        unsigned long mode = 0;
        if (GetConsoleMode(hOut, &mode) &&
            SetConsoleMode(hOut, mode | 0x0004)) {
            vox_set_color(true);
        } else {
            vox_set_color(false);
        }
    }
#endif
}

template<typename... Args>
class Signal {
public:
    std::vector<std::function<void(Args...)>> _handlers;

    Signal() = default;
    Signal(NoInit) {}                          // ★ ClassNode 的 NoInit 构造用

    Signal(const Signal&) = default;
    Signal& operator=(const Signal&) = default;

    template<typename F>
    void connect(F&& fn) {
        _handlers.emplace_back(std::forward<F>(fn));
    }

    void emit(Args... args) {
        // ★ 快照迭代：允许 handler 在 emit 过程中修改 _handlers
        auto snapshot = _handlers;
        for (auto& h : snapshot) {
            if (h) h(args...);
        }
    }

    // ★ 让 e(10) 也能直接触发（CallNode 生成 e(10) 而非 e.emit(10)）
    void operator()(Args... args) {
        emit(args...);
    }

    void disconnectAll() { _handlers.clear(); }
    bool empty() const   { return _handlers.empty(); }
};

// ---------- 前置声明 ----------
class String;
class Any;
template <class U> std::string vox_tag_of_type();
template<typename T> T vox_from_any(const Any&);
template<typename T> class List;
template<typename T> class FinalList;
template<typename K, typename V> class Dict;
template<typename K, typename V> class FinalDict;

// ---------- vox_str：把任意值转成 vox::String ----------
template<typename T> String vox_str(const T& v);
inline String vox_str(const String& s);
inline String vox_str(const char* s);
inline String vox_str(char c);
inline String vox_str(bool b);
template<typename T> String vox_str(const std::optional<T>& opt);

// ★ 核心修复：提前声明容器和 tuple 的打印函数
//   让 List 打印时能找到元素的正确字符串化函数，而不是落入兜底打印地址
template<typename T> String vox_str(const List<T>& list);
template<typename T> String vox_str(const FinalList<T>& list);
template<typename K, typename V> String vox_str(const Dict<K, V>& dict);
template<typename K, typename V> String vox_str(const FinalDict<K, V>& dict);
template<typename... Args> String vox_str(const std::tuple<Args...>& t);

// ---------- UTF-8 字符长度 ----------
inline int vox_utf8_char_len(char b){
    unsigned char c = static_cast<unsigned char>(b);
    if ((c & 0x80) == 0)     return 1;   // 0xxxxxxx
    if ((c & 0xE0) == 0xC0)  return 2;   // 110xxxxx
    if ((c & 0xF0) == 0xE0)  return 3;   // 1110xxxx
    if ((c & 0xF8) == 0xF0)  return 4;   // 11110xxx
    return 1;                            // 无效字节，按 1 处理
}

// ---------- UTF-8 字符级工具 ----------
inline int vox_utf8_count(const std::string& s) {
    int n = 0;
    for (size_t i = 0; i < s.size();) {
        i += vox_utf8_char_len(s[i]);
        n++;
    }
    return n;
}

inline size_t vox_utf8_offset(const std::string& s, int n) {
    size_t i = 0;
    while (i < s.size() && n > 0) {
        i += vox_utf8_char_len(s[i]);
        n--;
    }
    return i;
}

// ============================================================
// Python 3 slice.indices() 语义：归一化成 [s, e) + st
// 返回 false 表示 step == 0（调用方负责报错）
// 注意：钳制，绝不抛 —— 和 List::check_index 的行为完全相反
// ============================================================
inline bool vox_slice_indices(int n,
                              std::optional<int> start,
                              std::optional<int> end,
                              std::optional<int> step,
                              int& s, int& e, int& st)
{
    st = step.value_or(1);
    if (st == 0) return false;

    if (st > 0) {
        s = start.value_or(0);
        if (s < 0) s += n;
        if (s < 0) s = 0;
        if (s > n) s = n;

        e = end.value_or(n);
        if (e < 0) e += n;
        if (e < 0) e = 0;
        if (e > n) e = n;
    } else {
        s = start.value_or(n - 1);
        if (s < 0) s += n;
        if (s < 0) s = -1;
        if (s > n - 1) s = n - 1;

        e = end.value_or(-1);
        if (e < 0) e += n;
        if (e < -1) e = -1;
        if (e > n - 1) e = n - 1;
    }
    return true;
}

// ============================================================
// String  ——  Vox 的字符串类型
// ============================================================
class String {
public:
    std::string _data;

    String() = default;
    String(const char* s) : _data(s) {}
    String(const std::string& s) : _data(s) {}
    String(std::string&& s) : _data(std::move(s)) {}
    String(char c) : _data(1, c) {}
    String(bool b) : _data(b ? "true" : "false") {}
    String(int count, char c) : _data(count > 0 ? count : 0, c) {}
    String(int v) : _data(std::to_string(v)) {}
    String(int64_t v) : _data(std::to_string(v)) {}
    String(unsigned int v) : _data(std::to_string(v)) {}

    // ---- 与 C++ 标准库的桥接 ----
    const std::string& raw() const { return _data; }
    operator const std::string&() const { return _data; }

    // ---- Vox 接口 ----
    int  size()  const { return (int)_data.size(); }
    bool empty() const { return _data.empty(); }
    String substr(int start, int len) const {
        if (start < 0) start = 0;
        if (start >= (int)_data.size()) return String();
        return String(_data.substr(start, len));
    }
    String substr(int start) const {
        if (start < 0) start = 0;
        if (start >= (int)_data.size()) return String();
        return String(_data.substr(start));
    }

    // ---- 查找 ----
    int find(const String& needle) const {
        auto p = _data.find(needle._data);
        return p == std::string::npos ? -1 : (int)p;
    }
    int find(const char* needle) const {
        auto p = _data.find(needle);
        return p == std::string::npos ? -1 : (int)p;
    }
    int find(char c) const {
        auto p = _data.find(c);
        return p == std::string::npos ? -1 : (int)p;
    }

    double  toDouble() const {
        try { return std::stod(_data); }
        catch (const std::invalid_argument&) {
            throw TypeException("TypeException", "cannot convert '" + _data + "' to double");
        } catch (const std::out_of_range&) {
            throw TypeException("TypeException", "double out of range: '" + _data + "'");
        }
    }
    int64_t toInt64()  const {
        try { return std::stoll(_data); }
        catch (const std::invalid_argument&) {
            throw TypeException("TypeException", "cannot convert '" + _data + "' to int64");
        } catch (const std::out_of_range&) {
            throw TypeException("TypeException", "int64 out of range: '" + _data + "'");
        }
    }
    int     toInt()    const {
        try { return std::stoi(_data); }
        catch (const std::invalid_argument&) {
            throw TypeException("TypeException", "cannot convert '" + _data + "' to int");
        } catch (const std::out_of_range&) {
            throw TypeException("TypeException", "int out of range: '" + _data + "'");
        }
    }

    int64_t hash() const {
        return static_cast<int64_t>(std::hash<std::string>{}(_data));
    }

    // ---- 运算符 ----
    String  operator+(const String& other) const { return String(_data + other._data); }
    String  operator+(const char* other)   const { return String(_data + other); }
    String operator+(char c) const { return String(_data + std::string(1, c)); }
    // ★ std::optional 支持
    template<typename T>
    String operator+(const std::optional<T>& other) const {
        return String(_data + vox_str(other)._data);
    }
    String& operator+=(const String& other) { _data += other._data; return *this; }
    String& operator+=(const char* other)   { _data += other;        return *this; }
    String& operator+=(char c)              { _data += c;            return *this; }

    bool operator==(const String& o) const { return _data == o._data; }
    bool operator!=(const String& o) const { return _data != o._data; }
    bool operator==(const char* o)   const { return _data == o; }
    bool operator!=(const char* o)   const { return _data != o; }

    // ---- 排序运算符（Dict 的 key 需要） ----
    bool operator< (const String& o) const { return _data <  o._data; }
    bool operator> (const String& o) const { return _data >  o._data; }
    bool operator<=(const String& o) const { return _data <= o._data; }
    bool operator>=(const String& o) const { return _data >= o._data; }
    bool operator< (const char* o)   const { return _data <  std::string(o); }
    bool operator> (const char* o)   const { return _data >  std::string(o); }
    bool operator<=(const char* o)   const { return _data <= std::string(o); }
    bool operator>=(const char* o)   const { return _data >= std::string(o); }

    char&       operator[](int i)       { return _data[i]; }
    const char& operator[](int i) const { return _data[i]; }

    // ★ 防止 s == '-' 产生歧义
    bool operator==(char c) const { return _data.size() == 1 && _data[0] == c; }
    bool operator!=(char c) const { return !(*this == c); }

    // ============================================================
    // 字符串操作
    // ============================================================

    // ---- 大小写（仅 ASCII，非 ASCII 字节原样保留） ----
    String toUpper() const {
        std::string r = _data;
        for (auto& c : r) {
            if (c >= 'a' && c <= 'z') c -= 32;
        }
        return String(r);
    }
    String toLower() const {
        std::string r = _data;
        for (auto& c : r) {
            if (c >= 'A' && c <= 'Z') c += 32;
        }
        return String(r);
    }

    // ---- 修剪空白 ----
    String trimStart() const {
        size_t i = 0;
        while (i < _data.size() && std::isspace((unsigned char)_data[i])) i++;
        return String(_data.substr(i));
    }
    String trimEnd() const {
        size_t j = _data.size();
        while (j > 0 && std::isspace((unsigned char)_data[j - 1])) j--;
        return String(_data.substr(0, j));
    }
    String trim() const {
        size_t i = 0, j = _data.size();
        while (i < j && std::isspace((unsigned char)_data[i])) i++;
        while (j > i && std::isspace((unsigned char)_data[j - 1])) j--;
        return String(_data.substr(i, j - i));
    }

    // ---- 前缀 / 后缀 / 包含 ----
    bool startsWith(const String& p) const {
        return _data.size() >= p._data.size()
            && _data.compare(0, p._data.size(), p._data) == 0;
    }
    bool endsWith(const String& p) const {
        return _data.size() >= p._data.size()
            && _data.compare(_data.size() - p._data.size(),
                             p._data.size(), p._data) == 0;
    }
    bool contains(const String& p) const {
        return _data.find(p._data) != std::string::npos;
    }

    // ---- 查找 ----
    int indexOf(const String& p) const {
        auto r = _data.find(p._data);
        return r == std::string::npos ? -1 : (int)r;
    }
    int lastIndexOf(const String& p) const {
        auto r = _data.rfind(p._data);
        return r == std::string::npos ? -1 : (int)r;
    }

    // ---- 重复 / 反转 ----
    String repeat(int n) const {
        if (n <= 0) return String();
        std::string r;
        r.reserve(_data.size() * n);
        for (int i = 0; i < n; i++) r += _data;
        return String(r);
    }
    String reverse() const {
        // 字符级反转（保证 UTF-8 不乱码）
        std::vector<std::string> chars;
        for (size_t i = 0; i < _data.size();) {
            int len = vox_utf8_char_len(_data[i]);
            chars.push_back(_data.substr(i, len));
            i += len;
        }
        std::string r;
        for (auto it = chars.rbegin(); it != chars.rend(); ++it) r += *it;
        return String(r);
    }

    // ---- 替换 ----
    String replace(const String& oldStr, const String& newStr) const {
        if (oldStr._data.empty()) return *this;
        std::string r;
        size_t last = 0, pos = 0;
        while ((pos = _data.find(oldStr._data, last)) != std::string::npos) {
            r += _data.substr(last, pos - last);
            r += newStr._data;
            last = pos + oldStr._data.size();
        }
        r += _data.substr(last);
        return String(r);
    }

    // ---- 字符级 ----
    int charCount() const { return vox_utf8_count(_data); }
    String charAt(int i) const {
        if (i < 0) return String();
        size_t b = vox_utf8_offset(_data, i);
        if (b >= _data.size()) return String();
        int len = vox_utf8_char_len(_data[b]);
        return String(_data.substr(b, len));
    }

    // ---- 填充 ----
    String padLeft(int totalChars, char fill = ' ') const {
        int cur = charCount();
        if (cur >= totalChars) return *this;
        std::string r(totalChars - cur, fill);
        r += _data;
        return String(r);
    }
    String padRight(int totalChars, char fill = ' ') const {
        int cur = charCount();
        if (cur >= totalChars) return *this;
        std::string r = _data;
        r.append(totalChars - cur, fill);
        return String(r);
    }

    // ============================================================
    // ① 插入 / 删除
    // ============================================================
    String insert(int pos, const String& s) const {
        if (pos < 0) pos = 0;
        if (pos > (int)_data.size()) pos = _data.size();
        std::string r = _data;
        r.insert(pos, s._data);
        return String(r);
    }

    String erase(int start, int len) const {
        if (start < 0) start = 0;
        if (start >= (int)_data.size()) return *this;
        std::string r = _data;
        if (len < 0) r.erase(start);
        else r.erase(start, len);
        return String(r);
    }

    // ============================================================
    // ② codeAt（返回 Unicode 码点）
    // ============================================================
    int codeAt(int index) const {
        if (index < 0) return -1;
        size_t i = vox_utf8_offset(_data, index);
        if (i >= _data.size()) return -1;

        unsigned char c = (unsigned char)_data[i];
        if (c < 0x80) return (int)c;
        if ((c >> 5) == 0x6 && i + 1 < _data.size()) {
            return ((c & 0x1F) << 6) | ((unsigned char)_data[i + 1] & 0x3F);
        }
        if ((c >> 4) == 0xE && i + 2 < _data.size()) {
            return ((c & 0x0F) << 12)
                 | (((unsigned char)_data[i + 1] & 0x3F) << 6)
                 | ((unsigned char)_data[i + 2] & 0x3F);
        }
        if ((c >> 3) == 0x1E && i + 3 < _data.size()) {
            return ((c & 0x07) << 18)
                 | (((unsigned char)_data[i + 1] & 0x3F) << 12)
                 | (((unsigned char)_data[i + 2] & 0x3F) << 6)
                 | ((unsigned char)_data[i + 3] & 0x3F);
        }
        return (int)c;
    }

    // ============================================================
    // ③ format（{} 占位，支持 {{ / }} 转义）
    // ============================================================
    String format() const {
        // 无参数的 format：保持 {} 原样
        std::string r;
        size_t i = 0;
        while (i < _data.size()) {
            if (_data[i] == '{' && i + 1 < _data.size() && _data[i + 1] == '{') {
                r += '{'; i += 2;
            } else if (_data[i] == '}' && i + 1 < _data.size() && _data[i + 1] == '}') {
                r += '}'; i += 2;
            } else {
                r += _data[i++];
            }
        }
        return String(r);
    }

    template<typename... Args>
    String format(const Args&... args) const {
        std::vector<String> argList = { vox_str(args)... };
        std::string r;
        size_t argIdx = 0;
        size_t i = 0;
        while (i < _data.size()) {
            if (_data[i] == '{' && i + 1 < _data.size() && _data[i + 1] == '}') {
                if (argIdx < argList.size()) {
                    r += argList[argIdx++]._data;
                } else {
                    r += "{}";   // 参数不足，保留占位
                }
                i += 2;
            } else if (_data[i] == '{' && i + 1 < _data.size() && _data[i + 1] == '{') {
                r += '{'; i += 2;
            } else if (_data[i] == '}' && i + 1 < _data.size() && _data[i + 1] == '}') {
                r += '}'; i += 2;
            } else {
                r += _data[i++];
            }
        }
        return String(r);
    }

    // ★ 按【码点】切片，和 reverse() / charAt() / charCount() 一致
    String slice(std::optional<int> start = std::nullopt,
                 std::optional<int> end   = std::nullopt,
                 std::optional<int> step  = std::nullopt) const
    {
        const int n = charCount();
        int s, e, st;
        if (!vox_slice_indices(n, start, end, step, s, e, st)) {
            throw ValueException("ValueException", "slice step cannot be zero");
        }

        // 每个码点的字节起点，末尾补一个 size
        std::vector<std::size_t> off;
        off.reserve(n + 1);
        for (std::size_t b = 0; b < _data.size(); ) {
            off.push_back(b);
            b += vox_utf8_char_len(_data[b]);
        }
        off.push_back(_data.size());

        std::string r;
        if (st > 0) { for (int i = s; i < e; i += st) r.append(_data, off[i], off[i + 1] - off[i]); }
        else        { for (int i = s; i > e; i += st) r.append(_data, off[i], off[i + 1] - off[i]); }
        return String(r);
    }
    
    char _char_() const { 
        return _data.empty() ? '\0' : _data[0]; 
    }

    // ★ 支持隐式转换为 char（方便处理 char c = s.charAt(i)）
    operator char() const { 
        return _char_(); 
    }

    // ---- split（声明，实现在 List 之后） ----
    List<String> split(const String& sep) const;

    // ---- foreach 迭代 ----
    auto begin()       { return _data.begin(); }
    auto end()         { return _data.end(); }
    auto begin() const { return _data.begin(); }
    auto end()   const { return _data.end(); }

    // ---- 迭代协议（UTF-8 字符级） ----
    struct _Iterator {
        const char* _ptr;
        const char* _end;

        bool _done_() const { return _ptr >= _end; }

        void _next_() {
            _ptr += vox_utf8_char_len(*_ptr);
        }

        String _current_() const {
            int len = vox_utf8_char_len(*_ptr);
            return String(std::string(_ptr, len));
        }
    };
    _Iterator _begin_() const {
        _Iterator it;
        it._ptr = _data.data();
        it._end = _data.data() + _data.size();
        return it;
    }
};
inline String operator+(const char* lhs, const String& rhs){
    return String(std::string(lhs) + rhs._data);
}
inline String operator+(char lhs, const String& rhs) { return String(std::string(1, lhs) + rhs._data); }
inline String vox_str(const std::string& s) { return String(s); }
// ---------- std::optional 支持 ----------
template<typename T>
String vox_str(const std::optional<T>& opt) {
    if (opt.has_value()) return vox_str(*opt);
    return String("null");
}

// optional 在左边
template<typename T>
inline String operator+(const std::optional<T>& lhs, const String& rhs) {
    return vox_str(lhs) + rhs;
}

template<typename T>
inline String operator+(const std::optional<T>& lhs, const char* rhs) {
    return vox_str(lhs) + rhs;
}

// ★ List<T> 的类型名
template <typename T>
inline vox::String vox_typeof(const vox::List<T>&) {
    return "List";
}

// ★ FinalList<T>
template <typename T>
inline vox::String vox_typeof(const vox::FinalList<T>&) {
    return "FinalList";
}

// ★ Dict<K, V>
template <typename K, typename V>
inline vox::String vox_typeof(const vox::Dict<K, V>&) {
    return "Dict";
}

// ★ FinalDict<K, V>
template <typename K, typename V>
inline vox::String vox_typeof(const vox::FinalDict<K, V>&) {
    return "FinalDict";
}

// ============================================================
// typeof / is —— 类型检测
// ============================================================

// ---- 1. SFINAE 检测器（必须先于使用者定义） ----

// 用户类有成员方法 vox_type_name()？
template<typename T, typename = void>
struct VoxHasTypeName : std::false_type {};

template<typename T>
struct VoxHasTypeName<T, std::void_t<decltype(std::declval<const T&>().vox_type_name())>>
    : std::true_type {};

// 用户类有成员方法 vox_is_type(String)？
template<typename T, typename = void>
struct VoxHasIsType : std::false_type {};

template<typename T>
struct VoxHasIsType<T, std::void_t<decltype(std::declval<const T&>().vox_is_type(String()))>>
    : std::true_type {};

// 枚举有自由函数 vox_type_name_of(T)？
template<typename T, typename = void>
struct VoxHasFreeTypeName : std::false_type {};

template<typename T>
struct VoxHasFreeTypeName<T, std::void_t<decltype(vox_type_name_of(std::declval<const T&>()))>>
    : std::true_type {};

// 检测是否有 toString() 成员方法
template<typename T, typename = void>
struct VoxHasToStringMethod : std::false_type {};

template<typename T>
struct VoxHasToStringMethod<T, std::void_t<decltype(std::declval<const T&>().toString())>>
    : std::true_type {};



// ---- 类的"魔法方法"检测 ----
template<typename T, typename = void>
struct VoxHasStringMagic : std::false_type {};
template<typename T>
struct VoxHasStringMagic<T, std::void_t<decltype(std::declval<T&>()._string_())>>
    : std::true_type {};

template<typename T, typename = void>
struct VoxHasIntMagic : std::false_type {};
template<typename T>
struct VoxHasIntMagic<T, std::void_t<decltype(std::declval<T&>()._int_())>>
    : std::true_type {};

template<typename T, typename = void>
struct VoxHasBoolMagic : std::false_type {};
template<typename T>
struct VoxHasBoolMagic<T, std::void_t<decltype(std::declval<T&>()._bool_())>>
    : std::true_type {};

template<typename T, typename = void>
struct VoxHasCharMagic : std::false_type {};
template<typename T>
struct VoxHasCharMagic<T, std::void_t<decltype(std::declval<T&>()._char_())>>
    : std::true_type {};

template<typename T, typename = void>
struct VoxHasFloatMagic : std::false_type {};
template<typename T>
struct VoxHasFloatMagic<T, std::void_t<decltype(std::declval<T&>()._float_())>>
    : std::true_type {};

template<typename T, typename = void>
struct VoxHasDoubleMagic : std::false_type {};
template<typename T>
struct VoxHasDoubleMagic<T, std::void_t<decltype(std::declval<T&>()._double_())>>
    : std::true_type {};


// ★ 检测是否有 empty()（String / List / Dict 用）
template<typename T, typename = void>
struct VoxHasEmpty : std::false_type {};

template<typename T>
struct VoxHasEmpty<T, std::void_t<decltype(std::declval<const T&>().empty())>>
    : std::true_type {};

// ★ 检测 T 是否支持 static_cast<bool>（即有没有 operator bool 或到 bool 的隐式转换）
template<typename T, typename = void>
struct VoxHasBoolConversion : std::false_type {};

template<typename T>
struct VoxHasBoolConversion<
    T,
    std::void_t<decltype(static_cast<bool>(std::declval<const T&>()))>
> : std::true_type {};

// ★ 检测 weak_ptr
template <typename T>
struct VoxIsWeakPtr : std::false_type {};
template <typename T>
struct VoxIsWeakPtr<std::weak_ptr<T>> : std::true_type {};

// ★ 检测 shared_ptr
template <typename T>
struct VoxIsSharedPtr : std::false_type {};
template <typename T>
struct VoxIsSharedPtr<std::shared_ptr<T>> : std::true_type {};

// ★ 是不是 std::optional<T>？
template<typename T>
struct VoxIsOptional : std::false_type {};

template<typename T>
struct VoxIsOptional<std::optional<T>> : std::true_type {};

// ★ 是不是 std::tuple<T...>？
template<typename T>
struct VoxIsTuple : std::false_type {};

template<typename... Args>
struct VoxIsTuple<std::tuple<Args...>> : std::true_type {};

// 检测是否有自由函数 vox_to_string(T)（枚举用）
template<typename T, typename = void>
struct VoxHasFreeToString : std::false_type {};

template<typename T>
struct VoxHasFreeToString<T, std::void_t<decltype(vox_to_string(std::declval<const T&>()))>>
    : std::true_type {};


// 用户类有成员方法 _hash_()？
template<typename T, typename = void>
struct VoxHasHashMagic : std::false_type {};
template<typename T>
struct VoxHasHashMagic<T, std::void_t<decltype(std::declval<T&>()._hash_())>>
    : std::true_type {};


// ---- 2. vox_typeof ----
template<typename T>
inline String vox_typeof(const T& v){
    using U = std::remove_cv_t<std::remove_reference_t<T>>;

    if constexpr (VoxIsTuple<U>::value) {
        return String("tuple");
    } else if constexpr (VoxIsOptional<U>::value) {
        using Inner = typename U::value_type;
        return vox_typeof(Inner{}) + "?";
    }
    else if constexpr (std::is_same_v<U, String>)                  return String("string");
    else if constexpr (std::is_same_v<U, const char*>)        return String("string");
    else if constexpr (std::is_same_v<U, char*>)              return String("string");
    else if constexpr (std::is_same_v<U, bool>)               return String("bool");
    else if constexpr (std::is_same_v<U, char>)               return String("char");
    else if constexpr (std::is_same_v<U, signed char>)        return String("int8");
    else if constexpr (std::is_same_v<U, short>)              return String("int16");
    else if constexpr (std::is_same_v<U, int>)                return String("int");
    else if constexpr (std::is_same_v<U, long long>)          return String("int64");
    else if constexpr (std::is_same_v<U, unsigned char>)      return String("uint8");
    else if constexpr (std::is_same_v<U, unsigned short>)     return String("uint16");
    else if constexpr (std::is_same_v<U, unsigned int>)       return String("uint32");
    else if constexpr (std::is_same_v<U, unsigned long long>) return String("uint64");
    else if constexpr (std::is_same_v<U, float>)              return String("float");
    else if constexpr (std::is_same_v<U, double>)             return String("double");
    else if constexpr (std::is_same_v<U, std::nullptr_t>)     return String("null");
    

    // 用户类（有成员方法）
    else if constexpr (VoxHasTypeName<U>::value)              return v.vox_type_name();

    // 枚举（有自由函数）
    else if constexpr (VoxHasFreeTypeName<U>::value)          return vox_type_name_of(v);

    // 其它
    else return String("unknown");
}

// ---- 3. vox_is_type ----
template<typename T>
inline bool vox_is_type(const T& v, const String& target){
    using U = std::remove_cv_t<std::remove_reference_t<T>>;

    if constexpr (VoxHasIsType<U>::value){
        return v.vox_is_type(target);         // 用户类：支持继承链
    } else if constexpr (VoxHasTypeName<U>::value){
        return v.vox_type_name() == target;   // 用户类：精确匹配
    } else {
        return vox_typeof(v) == target;       // 内置类型 + 枚举
    }
}

// ★ 用 ?: 的公共类型 + decay，兼容字符串字面量 / 各种隐式转换
template<typename T, typename U>
inline auto vox_coalesce(const std::optional<T>& opt, const U& fallback) {
    using R = std::decay_t<decltype(
        true ? std::declval<const T&>() : std::declval<const U&>())>;
    return opt.has_value() ? R(*opt) : R(fallback);
}

// 支持 optional 和 optional 合并
template<typename T, typename U>
inline auto vox_coalesce(const std::optional<T>& opt, const std::optional<U>& fallback) {
    return opt.has_value() ? opt : fallback;
}

// 普通类型直接返回左边（防止误用）
template<typename T, typename U>
inline auto vox_coalesce(const T& left, const U& fallback) {
    return left;
}

// ============================================================
// Dict backend 选择：有 _hash_ 走 unordered_map，否则 map
// ============================================================

template<typename K>
struct VoxHasher {
    size_t operator()(const K& k) const {
        return static_cast<size_t>(const_cast<K&>(k)._hash_());
    }
};

template<typename K, typename V, bool UseHash>
struct VoxDictStorageImpl {
    using type = std::map<K, V>;
};

template<typename K, typename V>
struct VoxDictStorageImpl<K, V, true> {
    using type = std::unordered_map<K, V, VoxHasher<K>>;
};

template<typename K, typename V>
using VoxDictStorage = typename VoxDictStorageImpl<K, V, VoxHasHashMagic<K>::value>::type;

// ============================================================
// List<T>  ——  Vox 的动态数组
// ============================================================
// ★ 检测类型 T 是否含有 element_type（即是不是 shared_ptr）
template <typename T, typename = void>
struct vox_element_type { using type = void; };
template <typename T>
struct vox_element_type<T, std::void_t<typename T::element_type>> { using type = typename T::element_type; };

template<typename T>
class List {
public:
    std::vector<T> _data;

    List() = default;
    List(std::initializer_list<T> il) : _data(il) {}

    void add(const T& v) { _data.push_back(v); }
    void add(T&& v)      { _data.push_back(std::move(v)); }

    // ★ 智能指针的多态自动装箱
    template <typename U>
    auto add(U&& v) -> std::enable_if_t<
        !std::is_same_v<std::decay_t<U>, T> &&
        std::is_base_of_v<typename vox_element_type<T>::type, std::decay_t<U>>
    >
    {
        // 自动构造 shared_ptr 并 push_back
        _data.push_back(std::make_shared<std::decay_t<U>>(std::forward<U>(v)));
    }

    // 按索引删除
    void remove(int i)   { 
        if (i < 0) i += (int)_data.size(); // 顺便支持一下负索引
        if (i >= 0 && i < (int)_data.size()) {
            _data.erase(_data.begin() + i); 
        }
    }
    
    // 按值删除（★ 修复：当 T 为 int 时禁用此重载，避免与按索引删除产生歧义）
    template <typename U = T>
    std::enable_if_t<!std::is_same_v<U, int>, void>
    remove(const U& v) {
        for (auto it = _data.begin(); it != _data.end(); ++it)
            if (*it == v) { _data.erase(it); return; }
    }
    void insert(int i, const T& v) { _data.insert(_data.begin() + i, v); }
    void clear() { _data.clear(); }

    int indexOf(const T& v) const {
        for (std::size_t i = 0; i < _data.size(); ++i)
            if (_data[i] == v) return (int)i;
        return -1;
    }
    bool contains(const T& v) const {
        for (const auto& x : _data) if (x == v) return true;
        return false;
    }

    // ★ 辅助函数：处理负索引和越界检查
    int check_index(int i) const {
        int n = (int)_data.size();
        int idx = (i < 0) ? (n + i) : i;
        if (idx < 0 || idx >= n) {
            throw IndexOutException("IndexOutException", 
                "list index out of range: " + std::to_string(i));
        }
        return idx;
    }

    List<T> slice(std::optional<int> start = std::nullopt,
                  std::optional<int> end   = std::nullopt,
                  std::optional<int> step  = std::nullopt) const
    {
        const int n = (int)_data.size();
        int s, e, st;
        if (!vox_slice_indices(n, start, end, step, s, e, st)) {
            throw ValueException("ValueException", "slice step cannot be zero");
        }

        List<T> out;
        if (st > 0) { for (int i = s; i < e; i += st) out._data.push_back(_data[i]); }
        else        { for (int i = s; i > e; i += st) out._data.push_back(_data[i]); }
        return out;
    }

    T&       operator[](int i)       { return _data[check_index(i)]; }
    const T& operator[](int i) const { return _data[check_index(i)]; }
    T&       at(int i)               { return _data[check_index(i)]; }
    const T& at(int i) const         { return _data[check_index(i)]; }

    int  size()  const { return (int)_data.size(); }
    bool empty() const { return _data.empty(); }

    auto begin()       { return _data.begin(); }
    auto end()         { return _data.end(); }
    auto begin() const { return _data.begin(); }
    auto end()   const { return _data.end(); }

    // ============================================================
    // ④ join（用分隔符连接所有元素）
    // ============================================================
    String join(const String& sep) const {
        std::string r;
        for (size_t i = 0; i < _data.size(); ++i) {
            if (i > 0) r += sep._data;
            r += vox_str(_data[i])._data;
        }
        return String(r);
    }

    // ---- 迭代协议 ----
    struct _Iterator {
        T* _ptr;
        T* _end;
        bool _done_() const { return _ptr >= _end; }
        void _next_() { ++_ptr; }
        T& _current_() { return *_ptr; }
        const T& _current_() const { return *_ptr; }
    };
    _Iterator _begin_() {
        _Iterator it;
        it._ptr = _data.data();
        it._end = _data.data() + _data.size();
        return it;
    }

    String toString() const {
        String r = "[";
        for (int i = 0; i < size(); ++i) {
            if (i > 0) r += ", ";
            r += vox_str((*this)[i]);
        }
        r += "]";
        return r;
    }

    // ★ 泛型转换构造：允许 List<Any> 从 List<int> 隐式转换
    template<typename U, typename = std::enable_if_t<!std::is_same_v<T, U>>>
    List(const List<U>& other) {
        for (int i = 0; i < other.size(); ++i) {
            if constexpr (std::is_same_v<U, Any>) {
                _data.push_back(vox_from_any<T>(other[i]));
            } else if constexpr (std::is_same_v<T, Any>) {
                _data.push_back(Any(other[i]));
            } else {
                _data.push_back(T(other[i]));
            }
        }
    }
};

// ★ 普通类型：完美转发（左值依然是左值，右值（临时对象）依然是右值）
template <typename T>
decltype(auto) vox_deref(T&& val) { 
    return std::forward<T>(val); 
}

// ★ 智能指针左值：返回内部对象的引用
template <typename T>
T& vox_deref(std::shared_ptr<T>& val) { 
    return *val; 
}

// ★ 智能指针右值（临时对象）：返回内部对象的引用（允许非 const 调用）
template <typename T>
T& vox_deref(std::shared_ptr<T>&& val) { 
    return *val; 
}

// ============================================================
// FinalList<T>  ——  只读 List
// ============================================================
template<typename T>
class FinalList : private List<T> {
public:
    using List<T>::List;
    FinalList(const List<T>& other) {
        for (int i = 0; i < other.size(); ++i) {
            this->add(other[i]);
        }
    }
    using List<T>::add;
    using List<T>::indexOf;
    using List<T>::contains;
    using List<T>::size;
    using List<T>::empty;
    using List<T>::_Iterator;
    using List<T>::_begin_;
    using List<T>::join;

    // ★ 最终列表：元素只能读，不能通过 [] / at() 改写。
    //   add 仍然保留给构造期和标准库内部使用（例如先收集再返回 FinalList）。
    const T& operator[](int i) const { return this->List<T>::operator[](i); }
    const T& at(int i) const       { return this->List<T>::at(i); }
    auto begin() const { return this->List<T>::begin(); }
    auto end()   const { return this->List<T>::end(); }

    template<typename U, typename = std::enable_if_t<!std::is_same_v<T, U>>>
    FinalList(const FinalList<U>& other) {
        for (int i = 0; i < other.size(); ++i) {
            if constexpr (std::is_same_v<U, Any>) {
                this->add(vox_from_any<T>(other[i]));
            } else if constexpr (std::is_same_v<T, Any>) {
                this->add(Any(other[i]));
            } else {
                this->add(T(other[i]));
            }
        }
    }

    FinalList<T> slice(std::optional<int> start = std::nullopt,
                       std::optional<int> end   = std::nullopt,
                       std::optional<int> step  = std::nullopt) const
    {
        return FinalList<T>(this->List<T>::slice(start, end, step));
    }
};

// ============================================================
// Dict<K,V>  ——  Vox 的字典
// ============================================================
template<typename K, typename V>
class Dict {
public:
    VoxDictStorage<K, V> _data;   // ★ 自动选择

    Dict() = default;
    Dict(std::initializer_list<std::pair<const K, V>> il) : _data(il) {}

    void add(const K& k, const V& v) { _data[k] = v; }

    // ★ 智能指针的多态自动装箱（与 List 保持一致）
    template <typename U>
    auto add(const K& k, U&& v) -> std::enable_if_t<
        !std::is_same_v<std::decay_t<U>, V> &&
        std::is_base_of_v<typename vox_element_type<V>::type, std::decay_t<U>>
    >
    {
        _data[k] = std::make_shared<std::decay_t<U>>(std::forward<U>(v));
    }
    void remove(const K& k) { _data.erase(k); }
    void clear() { _data.clear(); }

    int indexOf(const K& k) const {
        int i = 0;
        for (auto it = _data.begin(); it != _data.end(); ++it, ++i)
            if (it->first == k) return i;
        return -1;
    }
    bool contains(const K& k) const { return _data.count(k) > 0; }

    V& operator[](const K& k) { 
        auto it = _data.find(k);
        if (it == _data.end()) {
            throw IndexException("IndexException", "key not found in dict");
        }
        return it->second; 
    }
    const V& operator[](const K& k) const { 
        auto it = _data.find(k);
        if (it == _data.end()) {
            throw IndexException("IndexException", "key not found in dict");
        }
        return it->second; 
    }
    V& at(const K& k) { 
        auto it = _data.find(k);
        if (it == _data.end()) {
            throw IndexException("IndexException", "key not found in dict");
        }
        return it->second; 
    }
    const V& at(const K& k) const { 
        auto it = _data.find(k);
        if (it == _data.end()) {
            throw IndexException("IndexException", "key not found in dict");
        }
        return it->second; 
    }
    V get(const K& k, const V& def) const {
        auto it = _data.find(k);
        return it == _data.end() ? def : it->second;
    }

    int  size()  const { return (int)_data.size(); }
    bool empty() const { return _data.empty(); }

    List<K> keys() const {
        List<K> result;
        for (const auto& p : _data) result.add(p.first);
        return result;
    }
    List<V> values() const {
        List<V> result;
        for (const auto& p : _data) result.add(p.second);
        return result;
    }

    auto begin()       { return _data.begin(); }
    auto end()         { return _data.end(); }
    auto begin() const { return _data.begin(); }
    auto end()   const { return _data.end(); }

    // ---- 迭代协议（遍历 key） ----
    struct _Iterator {
        typename std::map<K, V>::iterator _it;
        typename std::map<K, V>::iterator _end;
        bool _done_() const { return _it == _end; }
        void _next_() { ++_it; }
        K _current_() const { return _it->first; }
    };
    _Iterator _begin_() {
        _Iterator it;
        it._it = _data.begin();
        it._end = _data.end();
        return it;
    }

    String toString() const {
        String r = "{";
        bool first = true;
        for (auto it = _data.begin(); it != _data.end(); ++it) {
            if (!first) r += ", ";
            first = false;
            r += vox_str(it->first) + ": " + vox_str(it->second);
        }
        r += "}";
        return r;
    }
};

// ============================================================
// FinalDict<K,V>  ——  只读 Dict
// ============================================================
template<typename K, typename V>
class FinalDict : private Dict<K, V> {
public:
    using Dict<K, V>::Dict;
    using Dict<K, V>::add;
    using Dict<K, V>::indexOf;
    using Dict<K, V>::contains;
    using Dict<K, V>::get;
    using Dict<K, V>::size;
    using Dict<K, V>::empty;
    using Dict<K, V>::keys;
    using Dict<K, V>::values;
    using Dict<K, V>::_Iterator;
    using Dict<K, V>::_begin_;

    // ★ 最终字典：值只能读，不能通过 [] / at() 改写。
    //   add 保留给构造期和标准库内部使用。
    const V& operator[](const K& k) const { return this->Dict<K, V>::operator[](k); }
    const V& at(const K& k) const         { return this->Dict<K, V>::at(k); }
    auto begin() const { return this->Dict<K, V>::begin(); }
    auto end()   const { return this->Dict<K, V>::end(); }
};

// ---------- String::split 实现 ----------
// ============================================================
// Set<T>  ——  hash-backed set (vector fallback for non-hashable T)
// ============================================================
inline List<String> String::split(const String& sep) const {
    List<String> result;

    if (sep._data.empty()) {
        for (size_t i = 0; i < _data.size();) {
            int len = vox_utf8_char_len(_data[i]);
            result.add(String(_data.substr(i, len)));
            i += len;
        }
        return result;
    }

    if (sep._data == " ") {
        size_t i = 0;

        while (i < _data.size()) {
            while (i < _data.size() &&
                   std::isspace(static_cast<unsigned char>(_data[i]))) {
                ++i;
            }

            if (i >= _data.size()) {
                break;
            }

            size_t start = i;
            while (i < _data.size() &&
                   !std::isspace(static_cast<unsigned char>(_data[i]))) {
                ++i;
            }

            result.add(String(_data.substr(start, i - start)));
        }

        return result;
    }

    size_t last = 0;
    size_t pos = 0;

    while ((pos = _data.find(sep._data, last)) != std::string::npos) {
        result.add(String(_data.substr(last, pos - last)));
        last = pos + sep._data.size();
    }

    result.add(String(_data.substr(last)));
    return result;
}

// ★ 字面量列表构造辅助：允许 `["a", "b"].join(",")` 之类
template<typename T = String>
inline List<T> vox_list(std::initializer_list<T> il) {
    return List<T>(il);
}

// ---- 真值（单模板 + if constexpr 分派） ----
template<typename T>
inline bool vox_truthy(const T& v) {
    using U = std::remove_cv_t<std::remove_reference_t<T>>;

    if constexpr (std::is_same_v<U, std::nullptr_t>) {
        return false;
    } else if constexpr (std::is_arithmetic_v<U>) {
        return v != 0;
    } else if constexpr (std::is_pointer_v<U>) {
        return v != nullptr;
    } else if constexpr (VoxIsWeakPtr<U>::value) {
        // ★ 核心：补全智能指针的真值判断
        return !v.expired();
    } else if constexpr (VoxIsSharedPtr<U>::value) {
        return v != nullptr;
    } else if constexpr (VoxHasEmpty<U>::value) {
        return !v.empty();                            // String / List / Dict
    } else if constexpr (VoxHasBoolMagic<U>::value) {
        return const_cast<U&>(v)._bool_();            // Vox 类的 _bool_
    } else if constexpr (VoxHasBoolConversion<U>::value) {
        return static_cast<bool>(v);                  // ★ std::function / shared_ptr / optional / 用户 C++ 类
    } else {
        return true;                                  // 其它对象默认非空
    }
}

// ★ with 语句的绑定对象：值类型直接返回引用，shared_ptr/unique_ptr 解引用
template<typename T>
decltype(auto) vox_with_object(T& v) {
    if constexpr (requires { v.operator->(); }) return *v;
    else return (v);
}

// ★ optional<T> 的 truthy：engaged 且值本身 truthy
template<typename T>
inline bool vox_truthy(const std::optional<T>& o) {
    return o.has_value() && vox_truthy(*o);
}

// ============================================================
// _index_ / _call_ / _neg_ / _not_ —— SFINAE 分派
// ============================================================

// ---------- 索引（★ 返回引用，必须 decltype(auto)） ----------
template<typename T, typename I>
auto vox_index_impl(int, T&& obj, I&& idx)
    -> decltype(const_cast<std::remove_reference_t<T>&>(obj)._index_(std::forward<I>(idx)))
{
    return const_cast<std::remove_reference_t<T>&>(obj)._index_(std::forward<I>(idx));
}

template<typename T, typename I>
auto vox_index_impl(long, T&& obj, I&& idx)
    -> decltype(std::forward<T>(obj)[std::forward<I>(idx)])
{
    return std::forward<T>(obj)[std::forward<I>(idx)];
}

// ★ 辅助函数：把 tuple 展开成指针数组
template<typename Tuple, std::size_t... Is>
auto vox_tuple_index_impl(Tuple&& tup, std::size_t idx, std::index_sequence<Is...>)
    -> decltype(std::get<0>(tup))
{
    using RefT = decltype(std::get<0>(tup));
    using BaseT = std::remove_reference_t<RefT>;
    BaseT* ptrs[] = { &std::get<Is>(tup)... };
    return *ptrs[idx];
}

// ★ 针对 std::tuple 的重载（支持任意类型的元组）
template<typename Tuple, typename I>
auto vox_index_impl(char, Tuple&& tup, I&& idx)
    -> decltype(std::get<0>(tup))
{
    using TupleT = std::remove_reference_t<Tuple>;
    constexpr std::size_t N = std::tuple_size<TupleT>::value;
    return vox_tuple_index_impl(std::forward<Tuple>(tup), (std::size_t)idx, std::make_index_sequence<N>{});
}

template<typename T, typename I>
decltype(auto) vox_index(T&& obj, I&& idx) {         // ★ 改为 decltype(auto)
    return vox_index_impl('0', std::forward<T>(obj), std::forward<I>(idx));
}
template<typename K, typename V, typename I>
inline V& vox_index_assign(Dict<K, V>& dict, I&& idx){
    return dict._data[static_cast<K>(std::forward<I>(idx))];
}

template<typename T, typename I>
decltype(auto) vox_index_assign(T&& obj, I&& idx){
    return std::forward<T>(obj)[std::forward<I>(idx)];
}


// ---------- 调用（支持左右值） ----------
template<typename F, typename... Args>
auto vox_invoke_impl(int, F&& fn, Args&&... args)
    -> decltype(std::forward<F>(fn)._call_(std::forward<Args>(args)...))
{
    return std::forward<F>(fn)._call_(std::forward<Args>(args)...);
}

template<typename F, typename... Args>
auto vox_invoke_impl(long, F&& fn, Args&&... args)
    -> decltype(std::forward<F>(fn)(std::forward<Args>(args)...))
{
    return std::forward<F>(fn)(std::forward<Args>(args)...);
}

template<typename F, typename... Args>
auto vox_invoke(F&& fn, Args&&... args) {
    return vox_invoke_impl(0, std::forward<F>(fn), std::forward<Args>(args)...);
}

// ---------- 调用（函数对象） ----------
template<typename T, typename... Args>
auto vox_invoke_impl(int, T& fn, Args&&... args)
    -> decltype(fn._call_(std::forward<Args>(args)...)) {
    return fn._call_(std::forward<Args>(args)...);
}
template<typename T, typename... Args>
auto vox_invoke_impl(long, T& fn, Args&&... args)
    -> decltype(fn(std::forward<Args>(args)...)) {
    return fn(std::forward<Args>(args)...);
}
template<typename T, typename... Args>
auto vox_invoke(T& fn, Args&&... args) {
    return vox_invoke_impl(0, fn, std::forward<Args>(args)...);
}

// ---------- 一元负号 ----------
template<typename T>
auto vox_neg_impl(int, const T& v) -> decltype(const_cast<T&>(v)._neg_()) {
    return const_cast<T&>(v)._neg_();
}
template<typename T>
auto vox_neg_impl(long, const T& v) -> decltype(-v) {
    return -v;
}
template<typename T>
auto vox_neg(const T& v) {
    return vox_neg_impl(0, v);
}

// ---------- 逻辑非 ----------
template<typename T>
auto vox_not_impl(int, const T& v) -> decltype(const_cast<T&>(v)._not_()) {
    return const_cast<T&>(v)._not_();
}
template<typename T>
bool vox_not_impl(long, const T& v) {
    return !vox_truthy(v);
}
template<typename T>
auto vox_not(const T& v) {
    return vox_not_impl(0, v);
}

// ---- cast 系列 ----
template<typename T>
int vox_cast_int(const T& v){
    using U = std::remove_cv_t<std::remove_reference_t<T>>;
    if constexpr (VoxHasIntMagic<U>::value) {
        return const_cast<U&>(v)._int_();          // ★ 去 const 调
    } else if constexpr (std::is_same_v<U, String>) {
        return v.toInt();                          // ★ 转换失败抛 TypeException
    } else if constexpr (std::is_same_v<U, const char*> || std::is_same_v<U, char*>) {
        return String(v).toInt();
    } else if constexpr (std::is_arithmetic_v<U> || std::is_enum_v<U>) {
        return static_cast<int>(v);
    } else {
        return 0;
    }
}


template<typename T>
bool vox_cast_bool(const T& v){
    using U = std::remove_cv_t<std::remove_reference_t<T>>;
    if constexpr (VoxHasBoolMagic<U>::value) {
        return const_cast<U&>(v)._bool_();
    } else if constexpr (std::is_arithmetic_v<U> || std::is_enum_v<U>) {
        return static_cast<bool>(v);
    } else {
        return false;
    }
}

template<typename T>
char vox_cast_char(const T& v){
    using U = std::remove_cv_t<std::remove_reference_t<T>>;
    if constexpr (VoxHasCharMagic<U>::value) {
        return const_cast<U&>(v)._char_();
    } else if constexpr (std::is_arithmetic_v<U> || std::is_enum_v<U>) {
        return static_cast<char>(v);
    } else {
        return '\0';
    }
}

template<typename T>
float vox_cast_float(const T& v){
    using U = std::remove_cv_t<std::remove_reference_t<T>>;
    if constexpr (VoxHasFloatMagic<U>::value) {
        return const_cast<U&>(v)._float_();
    } else if constexpr (std::is_same_v<U, String>) {
        return static_cast<float>(v.toDouble());
    } else if constexpr (std::is_same_v<U, const char*> || std::is_same_v<U, char*>) {
        return static_cast<float>(String(v).toDouble());
    } else if constexpr (std::is_arithmetic_v<U> || std::is_enum_v<U>) {
        return static_cast<float>(v);
    } else {
        return 0.0f;
    }
}

template<typename T>
double vox_cast_double(const T& v){
    using U = std::remove_cv_t<std::remove_reference_t<T>>;
    if constexpr (VoxHasDoubleMagic<U>::value) {
        return const_cast<U&>(v)._double_();
    } else if constexpr (std::is_same_v<U, String>) {
        return v.toDouble();
    } else if constexpr (std::is_same_v<U, const char*> || std::is_same_v<U, char*>) {
        return String(v).toDouble();
    } else if constexpr (std::is_arithmetic_v<U> || std::is_enum_v<U>) {
        return static_cast<double>(v);
    } else {
        return 0.0;
    }
}

// ============================================================
// vox_str  ——  内置类型重载
// ============================================================
inline String vox_str(const String& s) { return s; }
inline String vox_str(const char* s)   { return String(s); }
inline String vox_str(char c)          { return String(c); }
inline String vox_str(bool b)          { return String(b); }
inline String vox_str(std::nullptr_t)  { return String("null"); }

inline String vox_str(double d){
    std::string s = std::to_string(d);   // "1.500000"
    auto pos = s.find('.');
    if (pos != std::string::npos){
        auto last = s.find_last_not_of('0');
        if (last != std::string::npos && last > pos){
            s.erase(last + 1);
        } else if (last == pos){
            s.erase(pos);
        }
    }
    return String(s);
}
inline String vox_str(float f){
    return vox_str(static_cast<double>(f));
}

// ---- 智能指针的 vox_str 和 vox_typeof ----
template<typename T>
inline String vox_str(const std::shared_ptr<T>& v) {
    if (!v) return String("null");
    return vox_str(*v); // 解引用后继续尝试
}

template<typename T>
inline String vox_typeof(const std::shared_ptr<T>& v) {
    if (!v) return String("null");
    return vox_typeof(*v);
}

// ★ 整数类型：非模板重载，避免模板实例化失败
inline String vox_str(int v)                { return String(std::to_string(v)); }
inline String vox_str(long v)               { return String(std::to_string(v)); }
inline String vox_str(long long v)          { return String(std::to_string(v)); }
inline String vox_str(unsigned int v)       { return String(std::to_string(v)); }
inline String vox_str(unsigned long v)      { return String(std::to_string(v)); }
inline String vox_str(unsigned long long v) { return String(std::to_string(v)); }

// ============================================================
// vox_str  ——  通用模板（★ 必须在容器重载之前定义！）
// ============================================================
template<typename T>
String vox_str(const T& v) {
    using U = std::remove_cv_t<std::remove_reference_t<T>>;

    if constexpr (VoxHasStringMagic<U>::value) {
        return const_cast<U&>(v)._string_();
    } else if constexpr (VoxHasToStringMethod<U>::value) {
        return v.toString();
    } else if constexpr (VoxHasFreeToString<U>::value) {
        return vox_to_string(v);
    } else if constexpr (std::is_arithmetic_v<U>) {
        return String(std::to_string(v));
    } else {
        // ★ 终极兜底：未知类型打印 "类型名 + 内存地址"
        String typeName = vox_typeof(v);
        
        // 获取对象地址
        char addrBuf[32];
        snprintf(addrBuf, sizeof(addrBuf), "%p", (const void*)&v);
        
        if (typeName == "unknown" || typeName == "null") {
            return String("<object at " + std::string(addrBuf) + ">");
        }
        return String("<" + typeName + " object at " + std::string(addrBuf) + ">");
    }
}

// ============================================================
// vox_str  ——  容器类型
// ============================================================
// ★ List<T> / FinalList<T> 的 vox_str
template<typename T>
inline String vox_str(const List<T>& list){
    String r = "[";
    for (int i = 0; i < list.size(); ++i){
        if (i > 0) r += ", ";
        r += vox_str(list[i]);
    }
    r += "]";
    return r;
}

template<typename T>
inline String vox_str(const FinalList<T>& list){
    String r = "[";
    for (int i = 0; i < list.size(); ++i){
        if (i > 0) r += ", ";
        r += vox_str(list[i]);
    }
    r += "]";
    return r;
}

// ★ Dict<K, V> / FinalDict<K, V> 的 vox_str
template<typename K, typename V>
inline String vox_str(const Dict<K, V>& dict){
    String r = "{";
    bool first = true;
    for (auto it = dict._data.begin(); it != dict._data.end(); ++it){
        if (!first) r += ", ";
        first = false;
        r += vox_str(it->first) + ": " + vox_str(it->second);
    }
    r += "}";
    return r;
}

template<typename K, typename V>
inline String vox_str(const FinalDict<K, V>& dict){
    String r = "{";
    bool first = true;
    for (auto it = dict._data.begin(); it != dict._data.end(); ++it){
        if (!first) r += ", ";
        first = false;
        r += vox_str(it->first) + ": " + vox_str(it->second);
    }
    r += "}";
    return r;
}

// ★ 字符串转义（用于打印）
inline std::string vox_escape_for_print(const std::string& s) {
    std::string r;
    for (char c : s) {
        if (c == '"') r += "\\\"";
        else r += c;
    }
    return r;
}

// ★ 判断元素类型，直接输出（不加引号，与 List 保持一致）
template<typename T>
inline std::string vox_tuple_elem_str(const T& v) {
    return vox_str(v).raw();
}

// ★ std::tuple 的递归展开逻辑（使用 [] 包裹，与 List 保持视觉一致）
template<typename Tuple, std::size_t... Is>
inline std::string vox_tuple_to_str(const Tuple& t, std::index_sequence<Is...>) {
    std::string r = "[";
    ((r += (Is == 0 ? "" : ", ") + vox_tuple_elem_str(std::get<Is>(t))), ...);
    r += "]";
    return r;
}

// ★ 为 std::tuple 特化 vox_str
template<typename... Args>
inline String vox_str(const std::tuple<Args...>& t) {
    return String(vox_tuple_to_str(t, std::index_sequence_for<Args...>{}));
}

// ★ 获取 tuple 元素个数
template<typename... Args>
inline int vox_tuple_size(const std::tuple<Args...>&) {
    return sizeof...(Args);
}

// ★ 将 std::tuple 转换为任意指定的 ListType (如 vox::List<int>)
template<typename ListType, typename TupleType>
inline ListType vox_cast_tuple_to_list(const TupleType& t) {
    ListType res;
    std::apply([&](auto&&... args) { (res.add(args), ...); }, t);
    return res;
}

// ============================================================
// String + 任意有 _string_() 的类型
// ============================================================
template<typename T, typename = std::enable_if_t<VoxHasStringMagic<T>::value>>
inline String operator+(const String& lhs, const T& rhs) {
    return String(lhs._data + const_cast<T&>(rhs)._string_()._data);
}

template<typename T, typename = std::enable_if_t<VoxHasStringMagic<T>::value>>
inline String operator+(const T& lhs, const String& rhs) {
    return String(const_cast<T&>(lhs)._string_()._data + rhs._data);
}

template<typename T, typename = std::enable_if_t<VoxHasStringMagic<T>::value>>
inline String operator+(const T& lhs, const char* rhs) {
    return String(const_cast<T&>(lhs)._string_()._data + std::string(rhs));
}

// ============================================================
// vox::Any —— 类型擦除的动态值（Python dynamic / C# dynamic）
// ============================================================

enum class AnyNumKind : uint8_t {
    None,    // 非数值
    Int,     // 整数类型（bool/char/int64/uint64 等）
    Float,   // float / double
};

// 检测 U 是否支持 ==
template<typename U, typename = void>
struct VoxHasEquals : std::false_type {};
template<typename U>
struct VoxHasEquals<U, std::void_t<decltype(
    std::declval<const U&>() == std::declval<const U&>())>>
    : std::true_type {};

// ★ 检测 std::function<R(Args...)>
template<typename T>
struct IsStdFunction : std::false_type {};

template<typename R, typename... Args>
struct IsStdFunction<std::function<R(Args...)>> : std::true_type {};

// ★ 检测是否有 operator()
template<typename T, typename = void>
struct VoxHasOperatorCall : std::false_type {};

template<typename T>
struct VoxHasOperatorCall<T, std::void_t<decltype(&T::operator())>>
    : std::true_type {};

// ★ 提取 lambda / 函数对象的签名（返回类型 + 参数类型 tuple）
template<typename T>
struct VoxFunctionTraits : VoxFunctionTraits<decltype(&T::operator())> {};

template<typename R, typename C, typename... Args>
struct VoxFunctionTraits<R(C::*)(Args...) const> {
    using return_type = R;
    using args_tuple = std::tuple<Args...>;
};

template<typename R, typename C, typename... Args>
struct VoxFunctionTraits<R(C::*)(Args...)> {
    using return_type = R;
    using args_tuple = std::tuple<Args...>;
};

template<typename> struct VoxIsList : std::false_type {};
template<typename T> struct VoxIsList<List<T>> : std::true_type {};

class Any {
public:
    std::shared_ptr<void> _ptr;
    const std::type_info* _type = nullptr;

    // ★ 数值缓存（用于算术运算）
    AnyNumKind _numKind  = AnyNumKind::None;
    double     _numValue = 0;

    String (*_to_str)   (const void*) = nullptr;
    String (*_type_name)(const void*) = nullptr;
    String (*_tag_full) (const void*) = nullptr;
    bool   (*_to_bool)  (const void*) = nullptr;
    bool   (*_equals)   (const void*, const void*) = nullptr;

    // ★ 类型擦除的函数调用器：存 vector<Any> 参数
    std::function<Any(const std::vector<Any>&)> _caller;

    template<typename... Args>
    Any _call_(Args&&... args) const {
        if (!_caller) return Any{};
        std::vector<Any> vec = { Any(std::forward<Args>(args))... };
        return _caller(vec);
    }

    Any() = default;
    Any(std::nullptr_t) {}

    // C 字符串特化：自动转成 vox::String
    Any(const char* s)  : Any(String(s)) {}
    Any(char* s)        : Any(String(s)) {}

        template<typename T,
             typename = std::enable_if_t<
                 !std::is_same_v<std::decay_t<T>, Any> &&
                 !std::is_same_v<std::decay_t<T>, std::nullptr_t> &&
                 !std::is_same_v<std::decay_t<T>, const char*> &&
                 !std::is_same_v<std::decay_t<T>, char*>>>
    Any(T&& v)
        : _ptr(std::make_shared<std::decay_t<T>>(std::forward<T>(v))),
          _type(&typeid(std::decay_t<T>))
    {
        using U = std::decay_t<T>;

        // ★ 数值缓存
        if constexpr (std::is_arithmetic_v<U>) {
            if constexpr (std::is_same_v<U, bool>) {
                _numKind = AnyNumKind::Int;
                _numValue = v ? 1.0 : 0.0;
            } else if constexpr (std::is_integral_v<U>) {
                _numKind = AnyNumKind::Int;
                _numValue = (double)(long long)v;
            } else {
                _numKind = AnyNumKind::Float;
                _numValue = (double)v;
            }
        }

        _to_str = [](const void* p) -> String {
            return vox_str(*static_cast<const U*>(p));
        };
        if constexpr (std::is_default_constructible_v<U>) {
            _type_name = [](const void*) -> String {
                return vox_typeof(U{});
            };
        } else {
            // ★ lambda / 不可默认构造的闭包
            _type_name = [](const void*) -> String {
                return String("lambda");
            };
        }
        _tag_full = [](const void*) -> String {
            return String(vox_tag_of_type<U>().c_str());
        };
        _to_bool = [](const void* p) -> bool {
            return vox_truthy(*static_cast<const U*>(p));
        };
        if constexpr (VoxHasEquals<U>::value) {
            _equals = [](const void* a, const void* b) -> bool {
                return *static_cast<const U*>(a) == *static_cast<const U*>(b);
            };
        }
        // ★ 检测是否 callable：lambda / std::function
        U* rawPtr = static_cast<U*>(_ptr.get());
        if constexpr (std::is_invocable_r_v<Any, U>) {
            _caller = [rawPtr](const std::vector<Any>& args) -> Any {
                if (args.empty()) return (*rawPtr)();
                return Any{};
            };
        } else if constexpr (std::is_invocable_r_v<Any, U, Any>) {
            _caller = [rawPtr](const std::vector<Any>& args) -> Any {
                if (args.size() == 1) return (*rawPtr)(args[0]);
                return Any{};
            };
        } else if constexpr (std::is_invocable_r_v<Any, U, Any, Any>) {
            _caller = [rawPtr](const std::vector<Any>& args) -> Any {
                if (args.size() == 2) return (*rawPtr)(args[0], args[1]);
                return Any{};
            };
        } else if constexpr (std::is_invocable_r_v<Any, U, Any, Any, Any>) {
            _caller = [rawPtr](const std::vector<Any>& args) -> Any {
                if (args.size() == 3) return (*rawPtr)(args[0], args[1], args[2]);
                return Any{};
            };
        }
        // ★ std::function<R(Args...)> 专用：自动拆箱 Any → 具体参数
        if constexpr (IsStdFunction<U>::value) {
            _caller = makeCallerFromStdFn<U>(_ptr.get());
        }
        // ★ 通用 lambda / 函数对象：从 operator() 提取签名，自动拆箱
        if constexpr (VoxHasOperatorCall<U>::value) {
            using Traits = VoxFunctionTraits<U>;
            using R = typename Traits::return_type;
            using ArgsTuple = typename Traits::args_tuple;
            _caller = makeLambdaCaller<R>(static_cast<const U*>(_ptr.get()),
                                          (ArgsTuple*)nullptr);
        }

        // ★ 检测是否是 C 函数指针，比如 void(*)()、int(*)(int)
        if constexpr (std::is_pointer_v<U> && std::is_function_v<std::remove_pointer_t<U>>) {
            _caller = makeCallerForFnPtr(*static_cast<U*>(_ptr.get()));
        }
    }

    // ---- 判定 ----
    bool isNull() const { return _ptr == nullptr; }
    bool truthy() const { return _ptr ? _to_bool(_ptr.get()) : false; }
    String toString() const {
        return _ptr ? _to_str(_ptr.get()) : String("null");
    }
    String typeName() const {
        return _ptr ? _type_name(_ptr.get()) : String("null");
    }

    // ---- 类型检测 ----
    template<typename T>
    bool is() const {
        return _type && *_type == typeid(std::decay_t<T>);
    }

    // ---- 拆箱（失败返回 nullptr，不抛异常） ----
    template<typename T>
    T* try_cast() const {
        using U = std::decay_t<T>;
        if (!_ptr || !_type || *_type != typeid(U)) return nullptr;
        return static_cast<U*>(_ptr.get());
    }

    // ============================================================
    // ★ std::function 支持：把 Any 参数拆箱成具体类型再调用
    // ============================================================

    // Any → 具体类型 T（拆箱，失败返回 T{}）
    template<typename T>
    static T castAnyTo(const Any& a) {
        using U = std::remove_cv_t<std::remove_reference_t<T>>;
        if constexpr (std::is_same_v<U, Any>) return a;
        else if constexpr (std::is_same_v<U, String>) return a.toString();
        else if constexpr (std::is_same_v<U, std::string>) return a.toString().raw();
        else if constexpr (std::is_same_v<U, int>) {
            if (auto p = a.try_cast<int>()) return *p;
            if (auto p = a.try_cast<long long>()) return (int)*p;
            if (auto p = a.try_cast<double>()) return (int)*p;
            if (auto p = a.try_cast<float>()) return (int)*p;
            if (auto p = a.try_cast<bool>()) return *p ? 1 : 0;
            return 0;
        }
        else if constexpr (std::is_same_v<U, long long>) {
            if (auto p = a.try_cast<long long>()) return *p;
            if (auto p = a.try_cast<int>()) return (long long)*p;
            if (auto p = a.try_cast<double>()) return (long long)*p;
            return 0;
        }
        else if constexpr (std::is_same_v<U, double>) {
            if (auto p = a.try_cast<double>()) return *p;
            if (auto p = a.try_cast<float>()) return (double)*p;
            if (auto p = a.try_cast<int>()) return (double)*p;
            if (auto p = a.try_cast<long long>()) return (double)*p;
            return 0.0;
        }
        else if constexpr (std::is_same_v<U, float>) {
            if (auto p = a.try_cast<float>()) return *p;
            if (auto p = a.try_cast<double>()) return (float)*p;
            return 0.0f;
        }
        else if constexpr (std::is_same_v<U, bool>) {
            if (auto p = a.try_cast<bool>()) return *p;
            if (auto p = a.try_cast<int>()) return *p != 0;
            return false;
        }
        else if constexpr (std::is_same_v<U, char>) {
            if (auto p = a.try_cast<char>()) return *p;
            if (auto p = a.try_cast<int>()) return (char)*p;
            return '\0';
        }
        else if constexpr (std::is_same_v<U, unsigned int> || std::is_same_v<U, unsigned long long>) {
            if (auto p = a.try_cast<unsigned int>()) return *p;
            if (auto p = a.try_cast<unsigned long long>()) return *p;
            if (auto p = a.try_cast<long long>()) return (U)*p;
            if (auto p = a.try_cast<int>()) return (U)*p;
            if (auto p = a.try_cast<double>()) return (U)*p;
            return 0;
        }
        else if constexpr (std::is_same_v<U, unsigned short> || std::is_same_v<U, unsigned char>) {
            if (auto p = a.try_cast<unsigned short>()) return (U)*p;
            if (auto p = a.try_cast<unsigned char>()) return (U)*p;
            if (auto p = a.try_cast<int>()) return (U)*p;
            if (auto p = a.try_cast<long long>()) return (U)*p;
            return 0;
        }
        else if constexpr (VoxIsList<U>::value) {
            if (auto p = a.try_cast<List<Any>>()) return U(*p);
            return U{};
        }
        else {
            // 用户类型 / 未覆盖的类型：精确匹配
            if (auto p = a.try_cast<U>()) return *p;
            return U{};
        }
    }

    // 展开参数包：用 castAnyTo<Args> 拆每个 args[Is]
    template<typename R, typename F, typename... Args, std::size_t... Is>
    static Any invokeWithCast(F& fn, const std::vector<Any>& args,
                              std::index_sequence<Is...>) {
        if constexpr (std::is_void_v<R>) {
            fn(castAnyTo<Args>(args[Is])...);
            return Any{};
        } else {
            return Any(fn(castAnyTo<Args>(args[Is])...));
        }
    }

    // 从 std::function<R(Args...)> 生成 _caller
    template<typename R, typename... Args>
    static std::function<Any(const std::vector<Any>&)> makeCallerForStdFn(
        std::function<R(Args...)>* fnPtr)
    {
        return [fnPtr](const std::vector<Any>& args) -> Any {
            if (args.size() != sizeof...(Args)) return Any{};
            return invokeWithCast<R, std::function<R(Args...)>, Args...>(
                *fnPtr, args, std::index_sequence_for<Args...>{});
        };
    }

    // ============================================================
    // ★ 通用 lambda / 函数对象拆箱调用
    //   通过 VoxFunctionTraits 提取参数类型，castAnyTo<Arg>(args[i])
    // ============================================================

    template<typename R, typename... Args, typename U, std::size_t... Is>
    static Any invokeLambdaImpl(const U& fn, const std::vector<Any>& args,
                                std::index_sequence<Is...>) {
        if constexpr (std::is_void_v<R>) {
            fn(castAnyTo<Args>(args[Is])...);
            return Any{};
        } else {
            return Any(fn(castAnyTo<Args>(args[Is])...));
        }
    }

    template<typename R, typename U, typename... Args>
    static std::function<Any(const std::vector<Any>&)> makeLambdaCaller(
        const U* uPtr, std::tuple<Args...>*)
    {
        return [uPtr](const std::vector<Any>& args) -> Any {
            if (args.size() != sizeof...(Args)) return Any{};
            return invokeLambdaImpl<R, Args...>(*uPtr, args,
                                                std::index_sequence_for<Args...>{});
        };
    }

    // ★ 展开函数指针的调用
    template<typename R, typename... Args, std::size_t... Is>
    static Any invokeFnPtrImpl(R(*ptr)(Args...), const std::vector<Any>& args, std::index_sequence<Is...>) {
        if constexpr (std::is_void_v<R>) {
            ptr(castAnyTo<Args>(args[Is])...);
            return Any{};
        } else {
            return Any(ptr(castAnyTo<Args>(args[Is])...));
        }
    }

    template<typename R, typename... Args>
    static std::function<Any(const std::vector<Any>&)> makeCallerForFnPtr(R(*ptr)(Args...)) {
        return [ptr](const std::vector<Any>& args) -> Any {
            if (args.size() != sizeof...(Args)) return Any{};
            return invokeFnPtrImpl<R, Args...>(ptr, args, std::index_sequence_for<Args...>{});
        };
    }

    // 包装：从 void* 分派到具体 std::function 实例
    template<typename U>
    static std::function<Any(const std::vector<Any>&)> makeCallerFromStdFn(void* rawPtr) {
        return makeCallerForStdFn(static_cast<U*>(rawPtr));
    }

    // ---- 比较 ----
    bool operator==(const Any& o) const {
        if (isNull() && o.isNull()) return true;
        if (isNull() != o.isNull()) return false;
        if (_type != o._type)       return false;
        return _equals ? _equals(_ptr.get(), o._ptr.get()) : false;
    }

    // ============================================================
    // ★ 下标访问（当 Any 里装的是 List 或 String 时生效）
    // ============================================================
    // ★ 下标访问（支持 Any 作为 Key，适配字典）
    Any _index_(const Any& idx) const {
        // 1. 尝试当作 List 访问
        if (auto p = try_cast<List<Any>>()) {
            if (auto i = idx.try_cast<int>()) {
                if (*i >= 0 && *i < p->size()) return (*p)[*i];
            }
        }
        else if (auto p = try_cast<List<String>>()) {
            if (auto i = idx.try_cast<int>()) {
                if (*i >= 0 && *i < p->size()) return Any((*p)[*i]);
            }
        }
        else if (auto p = try_cast<List<int>>()) {
            if (auto i = idx.try_cast<int>()) {
                if (*i >= 0 && *i < p->size()) return Any((*p)[*i]);
            }
        }
        // 2. 尝试当作 Dict 访问
        else if (auto p = try_cast<Dict<Any, Any>>()) {
            if (p->contains(idx)) return p->at(idx);
        }
        else if (auto p = try_cast<Dict<String, Any>>()) {
            if (auto k = idx.try_cast<String>()) {
                if (p->contains(*k)) return p->at(*k);
            }
        }
        // 3. 尝试当作 String 访问
        else if (auto p = try_cast<String>()) {
            if (auto i = idx.try_cast<int>()) {
                if (*i >= 0 && *i < p->charCount()) return Any(p->charAt(*i));
            }
        }
        return Any{}; // 找不到返回 null
    }

    // ★ get 方法（字典查找，带默认值）
    // ★ 带默认值的 get（2 个参数）
    Any get(const Any& key, const Any& def) const {
        if (auto p = try_cast<Dict<Any, Any>>()) {
            if (p->contains(key)) return p->at(key);
            return def;
        }
        if (auto p = try_cast<FinalDict<Any, Any>>()) {
            if (p->contains(key)) return p->at(key);
            return def;
        }
        if (auto p = try_cast<Dict<String, Any>>()) {
            if (auto k = key.try_cast<String>()) {
                if (p->contains(*k)) return p->at(*k);
            }
            return def;
        }
        if (auto p = try_cast<FinalDict<String, Any>>()) {
            if (auto k = key.try_cast<String>()) {
                if (p->contains(*k)) return p->at(*k);
            }
            return def;
        }
        return def;
    }

    // ★ 无默认值的 get（1 个参数），在函数体内部使用 Any{} 是安全的
    Any get(const Any& key) const {
        return get(key, Any{});
    }

    // ============================================================
    // ★ List / Dict 的万能转发
    // ============================================================
    bool contains(const Any& key) const {
        if (auto p = try_cast<Dict<Any, Any>>()) {
            return p->contains(key);
        }
        if (auto p = try_cast<Dict<String, Any>>()) {
            if (auto k = key.try_cast<String>()) return p->contains(*k);
        }
        if (auto p = try_cast<List<Any>>()) {
            for (int i = 0; i < p->size(); ++i) { if ((*p)[i] == key) return true; }
        }
        // ★ 补上对 String 类型的支持
        if (auto p = try_cast<String>()) {
            if (auto k = key.try_cast<String>()) return p->contains(*k);
        }
        return false;
    }

    List<Any> keys() const {
        if (auto p = try_cast<Dict<Any, Any>>()) {
            List<Any> r; for (auto& k : p->keys()) r.add(k); return r;
        }
        if (auto p = try_cast<Dict<String, Any>>()) {
            List<Any> r; for (auto& k : p->keys()) r.add(Any(k)); return r;
        }
        return List<Any>();
    }

    List<Any> values() const {
        if (auto p = try_cast<Dict<Any, Any>>()) {
            List<Any> r; for (auto& v : p->values()) r.add(v); return r;
        }
        if (auto p = try_cast<Dict<String, Any>>()) {
            List<Any> r; for (auto& v : p->values()) r.add(v); return r;
        }
        return List<Any>();
    }

    void add(const Any& v) {
        // 动态添加，仅对 List<Any> 生效
        if (auto p = try_cast<List<Any>>()) { p->add(v); }
    }

    void add(const Any& k, const Any& v) {
        // 动态添加，仅对 Dict<Any, Any> 生效
        if (auto p = try_cast<Dict<Any, Any>>()) { p->add(k, v); }
    }

    // ============================================================
    // ★ String 方法分派（运行时类型检查）
    //   Any 装着 String 时正常分派；否则返回默认值或抛异常
    // ============================================================
    
    // ============================================================
    // ① 插入 / 删除 / codeAt / format / join（Any 的 String/List 派发）
    // ============================================================
    String insert(int pos, const String& s) const {
        if (auto p = try_cast<String>()) return p->insert(pos, s);
        return String("");
    }
    String erase(int start, int len) const {
        if (auto p = try_cast<String>()) return p->erase(start, len);
        return String("");
    }
    int codeAt(int index) const {
        if (auto p = try_cast<String>()) return p->codeAt(index);
        return -1;
    }

    template<typename... Args>
    String format(const Args&... args) const {
        if (auto p = try_cast<String>()) return p->format(args...);
        return String("");
    }

    String join(const String& sep) const {
        // Any 里可能装着 List<T>，尝试常见 T
        if (auto p = try_cast<List<String>>())          return p->join(sep);
        if (auto p = try_cast<List<const char*>>())     return p->join(sep);
        if (auto p = try_cast<List<int>>())             return p->join(sep);
        if (auto p = try_cast<List<int64_t>>())         return p->join(sep);
        if (auto p = try_cast<List<Any>>()) {
            String r;
            for (int i = 0; i < p->size(); ++i) {
                if (i > 0) r += sep;
                r += (*p)[i].toString();
            }
            return r;
        }
        if (auto p = try_cast<FinalList<String>>())     return p->join(sep);
        if (auto p = try_cast<FinalList<Any>>()) {
            String r;
            for (int i = 0; i < p->size(); ++i) {
                if (i > 0) r += sep;
                r += (*p)[i].toString();
            }
            return r;
        }
        return String("");
    }
    String toUpper()    const {
        if (auto p = try_cast<String>()) return p->toUpper();
        return String("");
    }
    String toLower()    const {
        if (auto p = try_cast<String>()) return p->toLower();
        return String("");
    }
    String trim()       const {
        if (auto p = try_cast<String>()) return p->trim();
        return String("");
    }
    String trimStart()  const {
        if (auto p = try_cast<String>()) return p->trimStart();
        return String("");
    }
    String trimEnd()    const {
        if (auto p = try_cast<String>()) return p->trimEnd();
        return String("");
    }
    bool startsWith(const String& p) const {
        if (auto s = try_cast<String>()) return s->startsWith(p);
        return false;
    }
    bool endsWith(const String& p) const {
        if (auto s = try_cast<String>()) return s->endsWith(p);
        return false;
    }
    int indexOf(const String& p) const {
        if (auto s = try_cast<String>()) return s->indexOf(p);
        return -1;
    }
    int lastIndexOf(const String& p) const {
        if (auto s = try_cast<String>()) return s->lastIndexOf(p);
        return -1;
    }
    String replace(const String& o, const String& n) const {
        if (auto s = try_cast<String>()) return s->replace(o, n);
        return String("");
    }
    List<String> split(const String& sep) const {
        if (auto s = try_cast<String>()) return s->split(sep);
        return List<String>();
    }
    int charCount() const {
        if (auto s = try_cast<String>()) return s->charCount();
        return 0;
    }
    String charAt(int i) const {
        if (auto s = try_cast<String>()) return s->charAt(i);
        return String("");
    }
    String padLeft(int n, char c = ' ') const {
        if (auto s = try_cast<String>()) return s->padLeft(n, c);
        return String("");
    }
    String padRight(int n, char c = ' ') const {
        if (auto s = try_cast<String>()) return s->padRight(n, c);
        return String("");
    }
    String repeat(int n) const {
        if (auto s = try_cast<String>()) return s->repeat(n);
        return String("");
    }
    String reverse() const {
        if (auto s = try_cast<String>()) return s->reverse();
        return String("");
    }
    String substr(int start, int len) const {
        if (auto s = try_cast<String>()) return s->substr(start, len);
        return String("");
    }
    String substr(int start) const {
        if (auto s = try_cast<String>()) return s->substr(start);
        return String("");
    }
    int find(const String& needle) const {
        if (auto s = try_cast<String>()) return s->find(needle);
        return -1;
    }
    int size() const {
        if (auto p = try_cast<String>())              return p->size();
        if (auto p = try_cast<List<Any>>())           return p->size();
        if (auto p = try_cast<FinalList<Any>>())      return p->size();
        if (auto p = try_cast<List<String>>())        return p->size();
        if (auto p = try_cast<FinalList<String>>())   return p->size();
        if (auto p = try_cast<List<int>>())           return p->size();
        if (auto p = try_cast<List<double>>())        return p->size();
        if (auto p = try_cast<Dict<Any, Any>>())      return p->size(); // ★ 必须有这行
        if (auto p = try_cast<Dict<String, Any>>())   return p->size(); // ★ 必须有这行
        return 0;
    }
    bool empty() const {
        if (auto s = try_cast<String>()) return s->empty();
        return true;
    }

    // ---- 算术 ----
    Any arith(const Any& o, char op) const {
        // 字符串拼接优先
        if (op == '+' && (is<String>() || o.is<String>())) {
            return Any(toString() + o.toString());
        }
        if (_numKind == AnyNumKind::None || o._numKind == AnyNumKind::None) return Any{};

        double a = _numValue;
        double b = o._numValue;
        bool useFloat = (_numKind == AnyNumKind::Float || o._numKind == AnyNumKind::Float);

        long long ri = 0;
        double    rf = 0;

        switch (op) {
            case '+': if (useFloat) rf = a + b; else ri = (long long)a + (long long)b; break;
            case '-': if (useFloat) rf = a - b; else ri = (long long)a - (long long)b; break;
            case '*': if (useFloat) rf = a * b; else ri = (long long)a * (long long)b; break;
            case '/':
                if (b == 0) return Any{};
                if (useFloat) rf = a / b;
                else          ri = (long long)a / (long long)b;
                break;
            case '%':
                if (b == 0) return Any{};
                if (useFloat) return Any{};
                ri = (long long)a % (long long)b;
                break;
            default: return Any{};
        }
        if (useFloat) return Any(rf);
        return Any(ri);
    }

    Any add(const Any& o) const { return arith(o, '+'); }
    Any sub(const Any& o) const { return arith(o, '-'); }
    Any mul(const Any& o) const { return arith(o, '*'); }
    Any div(const Any& o) const { return arith(o, '/'); }
    Any mod(const Any& o) const { return arith(o, '%'); }

    Any neg() const {
        if (_numKind == AnyNumKind::None) return Any{};
        if (_numKind == AnyNumKind::Float) return Any(-_numValue);
        return Any(-(long long)_numValue);
    }

    bool operator!=(const Any& o) const { return !(*this == o); }

    // ★ 用于 std::map<Any, Any>（Dict 的 K 是 Any 时）
    bool operator<(const Any& o) const {
        // 按类型名 + 字符串值排序，够用即可
        if (_type != o._type) {
            String tn1 = typeName();
            String tn2 = o.typeName();
            if (tn1 != tn2) return tn1 < tn2;
            return reinterpret_cast<uintptr_t>(_type)
                 < reinterpret_cast<uintptr_t>(o._type);
        }
        // 同类型 → 按 toString 比较
        return toString() < o.toString();
    }
};

// ★ 实现 Any 的拆箱模板
template<typename T>
inline T vox_from_any(const Any& a) {
    return Any::castAnyTo<T>(a);
}

// ============================================================
// 容器的相等比较运算符重载（必须在 Any 定义之后，才能调用 Any 的 ==）
// ============================================================

template<typename T, typename U>
inline bool operator==(const List<T>& a, const List<U>& b) {
    if (a.size() != b.size()) return false;
    for (int i = 0; i < a.size(); ++i) {
        if (!(Any(a[i]) == Any(b[i]))) return false;
    }
    return true;
}

template<typename T, typename U>
inline bool operator!=(const List<T>& a, const List<U>& b) {
    return !(a == b);
}

template<typename T, typename U>
inline bool operator==(const FinalList<T>& a, const FinalList<U>& b) {
    if (a.size() != b.size()) return false;
    for (int i = 0; i < a.size(); ++i) {
        if (!(Any(a[i]) == Any(b[i]))) return false;
    }
    return true;
}

template<typename T, typename U>
inline bool operator!=(const FinalList<T>& a, const FinalList<U>& b) {
    return !(a == b);
}

template<typename T, typename U>
inline bool operator==(const List<T>& a, const FinalList<U>& b) {
    return b == a;
}

template<typename T, typename U>
inline bool operator!=(const List<T>& a, const FinalList<U>& b) {
    return b != a;
}

template<typename T, typename U>
inline bool operator==(const FinalList<T>& a, const List<U>& b) {
    return a == b;
}

template<typename T, typename U>
inline bool operator!=(const FinalList<T>& a, const List<U>& b) {
    return a != b;
}

// ---- 特化到运行时接口 ----
inline String vox_str(const Any& a)     { return a.toString(); }
inline String vox_typeof(const Any& a)  { return a.typeName(); }
inline bool   vox_truthy(const Any& a)  { return a.truthy(); }
inline bool   vox_is_null(const Any& a) { return a.isNull(); }

// ---- 从 Any 拆箱（优先于模板匹配） ----
inline int vox_cast_int(const Any& a) {
    if (auto p = a.try_cast<int>())        return *p;
    if (auto p = a.try_cast<long long>())  return (int)*p;
    if (auto p = a.try_cast<double>())     return (int)*p;
    if (auto p = a.try_cast<float>())      return (int)*p;
    if (auto p = a.try_cast<bool>())       return *p ? 1 : 0;
    if (auto p = a.try_cast<String>())     return p->toInt();
    return 0;
}

// ★★★ 把这个插在这里 ★★★
inline int64_t vox_cast_int64(const Any& a) {
    if (auto p = a.try_cast<int64_t>())    return *p;
    if (auto p = a.try_cast<long long>())  return *p;
    if (auto p = a.try_cast<int>())        return *p;
    if (auto p = a.try_cast<double>())     return (int64_t)*p;
    if (auto p = a.try_cast<float>())      return (int64_t)*p;
    if (auto p = a.try_cast<bool>())       return *p ? 1 : 0;
    if (auto p = a.try_cast<String>())     return p->toInt64();
    return 0;
}

// ★ 以及对应的泛型模板（也放这里）
template<typename T>
inline int64_t vox_cast_int64(const T& v) {
    using U = std::remove_cv_t<std::remove_reference_t<T>>;
    if constexpr (VoxHasIntMagic<U>::value) {
        return const_cast<U&>(v)._int_();
    } else if constexpr (std::is_same_v<U, String>) {
        return v.toInt64();
    } else if constexpr (std::is_same_v<U, const char*> || std::is_same_v<U, char*>) {
        return String(v).toInt64();
    } else if constexpr (std::is_arithmetic_v<U> || std::is_enum_v<U>) {
        return static_cast<int64_t>(v);
    } else {
        return 0;
    }
}

inline bool vox_cast_bool(const Any& a) {
    if (auto p = a.try_cast<bool>())       return *p;
    if (auto p = a.try_cast<int>())        return *p != 0;
    if (auto p = a.try_cast<long long>())  return *p != 0;
    if (auto p = a.try_cast<double>())     return *p != 0.0;
    if (auto p = a.try_cast<float>())      return *p != 0.0f;
    if (auto p = a.try_cast<String>())     return !p->empty();
    return false;
}

inline char vox_cast_char(const Any& a) {
    if (auto p = a.try_cast<char>())       return *p;
    if (auto p = a.try_cast<int>())        return (char)*p;
    if (auto p = a.try_cast<String>())     return p->size() > 0 ? (*p)[0] : '\0';
    return '\0';
}

inline float vox_cast_float(const Any& a) {
    if (auto p = a.try_cast<float>())      return *p;
    if (auto p = a.try_cast<double>())     return (float)*p;
    if (auto p = a.try_cast<int>())        return (float)*p;
    if (auto p = a.try_cast<long long>())  return (float)*p;
    if (auto p = a.try_cast<String>())     return (float)p->toDouble();
    return 0.0f;
}

inline double vox_cast_double(const Any& a) {
    if (auto p = a.try_cast<double>())     return *p;
    if (auto p = a.try_cast<float>())      return (double)*p;
    if (auto p = a.try_cast<int>())        return (double)*p;
    if (auto p = a.try_cast<long long>())  return (double)*p;
    if (auto p = a.try_cast<String>())     return p->toDouble();
    return 0.0;
}

// ★ 检测 T 是否可判不等
template <class T, class = void> struct vox_has_ne : std::false_type {};
template <class T>
struct vox_has_ne<T, std::void_t<decltype(
    std::declval<const T&>() != std::declval<const T&>())>> : std::true_type {};

// ============================================================
// ★ Reactive<T> —— 响应式变量
// ============================================================
template <typename T>
class Reactive {
    T _value;
    struct Listener {
        int id;
        std::function<void(const T&)> fn;
    };
    std::vector<Listener> _listeners;
    int _nextListenerId = 1;
public:
    Reactive(T initial = T{}) : _value(initial) {}

    // 拦截赋值
    Reactive& operator=(const T& newValue) {
        if constexpr (vox_has_ne<T>::value) {
            if (_value == newValue) return *this;     // 值没变 → 不触发
        } else {
            // 用户类没定义 != ：无法判等，保守地每次都通知
        }
        _value = newValue;
        // 快照一份，允许回调里 removeChange / clearChange 而不让迭代器失效
        auto snapshot = _listeners;
        for (auto& listener : snapshot) {
            listener.fn(_value);
        }
        return *this;
    }

    operator T() const { return _value; }

    // 泛型监听器注册；返回一个可用于 removeChange 的句柄。
    template <typename F>
    int onChange(F&& cb) {
        std::function<void(const T&)> wrapper = [cb = std::forward<F>(cb)](const T& val) {
            if constexpr (std::is_invocable_v<F, Any>) {
                cb(Any(val)); 
            } else {
                cb(val);      
            }
        };
        int id = _nextListenerId++;
        _listeners.push_back({id, std::move(wrapper)});
        return id;
    }

    // 按句柄移除一个监听器；句柄不存在时什么也不做。
    void removeChange(int id) {
        for (auto it = _listeners.begin(); it != _listeners.end(); ++it) {
            if (it->id == id) {
                _listeners.erase(it);
                return;
            }
        }
    }

    // onChange 的别名
    void offChange(int id) { removeChange(id); }

    // 移除全部监听器
    void clearChange() { _listeners.clear(); }
};

// ---- Any 算术自由函数（生成代码调用这些） ----
inline Any vox_any_add(const Any& a, const Any& b) {
    if (a.isNull()) return b;
    if (b.isNull()) return a;
    return a.add(b);
}
inline Any vox_any_sub(const Any& a, const Any& b) {
    if (a.isNull() || b.isNull()) return Any{};
    return a.sub(b);
}
inline Any vox_any_mul(const Any& a, const Any& b) {
    if (a.isNull() || b.isNull()) return Any{};
    return a.mul(b);
}
inline Any vox_any_div(const Any& a, const Any& b) {
    if (a.isNull() || b.isNull()) return Any{};
    return a.div(b);
}
inline Any vox_any_mod(const Any& a, const Any& b) {
    if (a.isNull() || b.isNull()) return Any{};
    return a.mod(b);
}
inline Any vox_any_neg(const Any& a) {
    if (a.isNull()) return Any{};
    return a.neg();
}


// 与普通类型混合：隐式装箱
template<typename T, typename = std::enable_if_t<!std::is_same_v<std::decay_t<T>, Any>>>
inline Any vox_any_add(const Any& a, const T& b) { return vox_any_add(a, Any(b)); }
template<typename T, typename = std::enable_if_t<!std::is_same_v<std::decay_t<T>, Any>>>
inline Any vox_any_add(const T& a, const Any& b) { return vox_any_add(Any(a), b); }

template<typename T, typename = std::enable_if_t<!std::is_same_v<std::decay_t<T>, Any>>>
inline Any vox_any_sub(const Any& a, const T& b) { return vox_any_sub(a, Any(b)); }
template<typename T, typename = std::enable_if_t<!std::is_same_v<std::decay_t<T>, Any>>>
inline Any vox_any_sub(const T& a, const Any& b) { return vox_any_sub(Any(a), b); }

template<typename T, typename = std::enable_if_t<!std::is_same_v<std::decay_t<T>, Any>>>
inline Any vox_any_mul(const Any& a, const T& b) { return vox_any_mul(a, Any(b)); }
template<typename T, typename = std::enable_if_t<!std::is_same_v<std::decay_t<T>, Any>>>
inline Any vox_any_mul(const T& a, const Any& b) { return vox_any_mul(Any(a), b); }

template<typename T, typename = std::enable_if_t<!std::is_same_v<std::decay_t<T>, Any>>>
inline Any vox_any_div(const Any& a, const T& b) { return vox_any_div(a, Any(b)); }
template<typename T, typename = std::enable_if_t<!std::is_same_v<std::decay_t<T>, Any>>>
inline Any vox_any_div(const T& a, const Any& b) { return vox_any_div(Any(a), b); }

template<typename T, typename = std::enable_if_t<!std::is_same_v<std::decay_t<T>, Any>>>
inline Any vox_any_mod(const Any& a, const T& b) { return vox_any_mod(a, Any(b)); }
template<typename T, typename = std::enable_if_t<!std::is_same_v<std::decay_t<T>, Any>>>
inline Any vox_any_mod(const T& a, const Any& b) { return vox_any_mod(Any(a), b); }

// ============================================================
// 真值判断 / null 判断
// ============================================================

// ---- null 判断 ----
template<typename T>
inline bool vox_is_null(const T& v) {
    using U = std::remove_cv_t<std::remove_reference_t<T>>;

    if constexpr (std::is_same_v<U, std::nullptr_t>) {
        return true;
    } else if constexpr (std::is_pointer_v<U>) {
        return v == nullptr;
    } 
    // ★ 核心：补全智能指针的空判断
    else if constexpr (VoxIsWeakPtr<U>::value) {
        return v.expired();
    } else if constexpr (VoxIsSharedPtr<U>::value) {
        return v == nullptr;
    } else if constexpr (VoxIsOptional<U>::value) {     // ★
        return !v.has_value();
    } else {
        return false;
    }
}

// ---- 除零检查 ----
template<typename T, typename U>
inline auto vox_div(T a, U b) {
    using T_ = std::remove_cv_t<std::remove_reference_t<T>>;
    using U_ = std::remove_cv_t<std::remove_reference_t<U>>;

    if constexpr (std::is_arithmetic_v<T_> && std::is_arithmetic_v<U_>) {
        using R = std::common_type_t<T_, U_>;
        R ra = static_cast<R>(a);
        R rb = static_cast<R>(b);
        if (rb == 0) {
            throw ZeroDivisionException("ZeroDivisionException", "division by zero");
        }
        return ra / rb;
    } else {
        return a / b;   // 用户类走 operator/
    }
}

// 浮点特化：不做除零检查（IEEE 754 允许 inf/nan）
inline double vox_div(double a, double b) { return a / b; }
inline float  vox_div(float a, float b)   { return a / b; }

template<typename T, typename U>
inline auto vox_mod(T a, U b) {
    using T_ = std::remove_cv_t<std::remove_reference_t<T>>;
    using U_ = std::remove_cv_t<std::remove_reference_t<U>>;

    if constexpr (std::is_arithmetic_v<T_> && std::is_arithmetic_v<U_>) {
        using R = std::common_type_t<T_, U_>;
        R ra = static_cast<R>(a);
        R rb = static_cast<R>(b);
        if (rb == 0) {
            throw ZeroDivisionException("ZeroDivisionException", "modulo by zero");
        }
        return ra % rb;
    } else {
        return a % b;   // 用户类走 operator%
    }
}

// ============================================================
// ★ in 运算符支持
// ============================================================

// 1. 字符串包含："a" in "abc"
inline bool vox_in(const String& needle, const String& haystack) {
    return haystack.contains(needle);
}
inline bool vox_in(const char* needle, const String& haystack) {
    return haystack.contains(String(needle));
}

// 2. 列表包含：T in List<T>
template<typename T>
bool vox_in(const T& item, const List<T>& list) {
    return list.contains(item);
}

// 3. 字典包含 Key：K in Dict<K,V>
template<typename K, typename V>
bool vox_in(const K& key, const Dict<K, V>& dict) {
    return dict.contains(key);
}

// 4. 万能兜底：支持用户自定义类，或者 any 等具备 contains 方法的容器
template<typename T, typename C>
auto vox_in(const T& item, const C& container) -> decltype(container.contains(item)) {
    return container.contains(item);
}

} // namespace vox

using vox::Exception;
using vox::NameException;
using vox::IndexException;
using vox::IndexOutException;
using vox::TypeException;
using vox::SyntaxException;
using vox::ZeroDivisionException;
using vox::ValueException;
using vox::ArgumentException;
using vox::FileNotFoundException;
using vox::PermissionException;
using vox::IOException;
using vox::MemoryException;

// ============================================================
// ★ 可执行文件 / 源文件路径（全局命名空间：extern 声明会生成到顶层）
// ============================================================

#ifdef _WIN32
#else
#include <unistd.h>
#endif

inline vox::String vox_exe_path() {
#ifdef _WIN32
    char buf[4096];
    unsigned long n = vox_GetModuleFileNameA(nullptr, buf, sizeof(buf));
    if (n > 0 && n < sizeof(buf)) {
        return vox::String(std::string(buf, n));
    }
    return vox::String("");
#elif defined(__APPLE__)
    #include <mach-o/dyld.h>
    uint32_t size = 0;
    _NSGetExecutablePath(nullptr, &size);
    if (size == 0) return vox::String("");
    std::vector<char> buf(size + 1);
    if (_NSGetExecutablePath(buf.data(), &size) != 0) return vox::String("");
    char resolved[4096];
    if (realpath(buf.data(), resolved)) {
        return vox::String(std::string(resolved));
    }
    return vox::String(std::string(buf.data()));
#else
    char buf[4096];
    ssize_t n = readlink("/proc/self/exe", buf, sizeof(buf) - 1);
    if (n > 0) {
        buf[n] = '\0';
        return vox::String(std::string(buf, n));
    }
    return vox::String("");
#endif
}

inline vox::String vox_exe_dir() {
    std::string p = vox_exe_path().raw();
    auto pos = p.find_last_of("/\\");
    if (pos == std::string::npos) return vox::String(".");
    return vox::String(p.substr(0, pos));
}

inline vox::String vox_exe_name() {
    std::string p = vox_exe_path().raw();
    auto pos = p.find_last_of("/\\");
    if (pos == std::string::npos) return vox::String(p);
    return vox::String(p.substr(pos + 1));
}

// ============================================================
// ★ 源文件路径（编译时注入）
// ============================================================
inline std::string& vox_main_source_path() {
    static std::string s;
    return s;
}

inline void vox_set_main_source(const std::string& p) {
    vox_main_source_path() = p;
}

inline vox::String vox_source_path() {
    return vox::String(vox_main_source_path());
}

inline vox::String vox_source_dir() {
    std::string p = vox_main_source_path();
    auto pos = p.find_last_of("/\\");
    return vox::String(pos == std::string::npos ? "." : p.substr(0, pos));
}

inline vox::String vox_source_name() {
    std::string p = vox_main_source_path();
    auto pos = p.find_last_of("/\\");
    return vox::String(pos == std::string::npos ? p : p.substr(pos + 1));
}

// ============================================================
// ★ 单文件资源打包读取（Standalone Bundle 支持）
// ============================================================
inline bool vox_get_bundled_resource(const std::string& relPath, std::vector<char>& outData) {
    // 直接复用文件里已有的跨平台 exe 路径获取函数
    std::string exePath = vox_exe_path().raw();
    if (exePath.empty()) return false;

    std::ifstream f(exePath, std::ios::binary);
    if (!f) return false;

    f.seekg(0, std::ios::end);
    uint64_t fileSize = f.tellg();
    if (fileSize < 16) return false;

    // 1. 读取尾部 8 字节魔数
    f.seekg(fileSize - 8);
    char magic[8];
    f.read(magic, 8);
    if (std::string(magic, 8) != std::string("VOXPACK\0", 8)) return false;

    // 2. 读取 JSON 索引长度
    f.seekg(fileSize - 16);
    uint64_t jsonSize = 0;
    f.read(reinterpret_cast<char*>(&jsonSize), 8);

    // 3. 读取 JSON 索引
    f.seekg(fileSize - 16 - jsonSize);
    std::string json(jsonSize, '\0');
    f.read(&json[0], jsonSize);

    // 4. 简单粗暴的字符串匹配（规避引入 JSON 库）
    std::string searchKey = "\"" + relPath + "\": {\"offset\": ";
    size_t pos = json.find(searchKey);
    if (pos == std::string::npos) return false;
    
    pos += searchKey.length();
    uint64_t offset = std::stoull(json.substr(pos, json.find(",", pos) - pos));
    
    pos = json.find("size\": ", pos) + 6;
    uint64_t size = std::stoull(json.substr(pos, json.find("}", pos) - pos));

    // 5. 读取真正的资源数据
    f.seekg(offset);
    outData.resize(size);
    f.read(outData.data(), size);
    return true;
}

// ★ 提供给 Vox extern 调用的接口，参数和返回值必须与 Vox 生成的签名完全一致（按值传递）
inline bool vox_is_bundled_resource(vox::String relPath) {
    std::vector<char> dummy;
    return vox_get_bundled_resource(relPath.raw(), dummy);
}

inline vox::String vox_read_bundled_text(vox::String relPath) {
    std::vector<char> data;
    if (vox_get_bundled_resource(relPath.raw(), data)) {
        return vox::String(std::string(data.begin(), data.end()));
    }
    return vox::String("");
}

inline vox::List<int> vox_read_bundled_bytes(vox::String relPath) {
    std::vector<char> data;
    vox::List<int> res;
    if (vox_get_bundled_resource(relPath.raw(), data)) {
        for (char c : data) res.add((int)(unsigned char)c);
    }
    return res;
}

namespace vox {

// ============================================================
// Task —— C++20 协程 + 后台线程
// 放在 vox_from_any 定义之后，namespace vox 内部
// ============================================================

// 独立 State（不依赖 T，所有 Task<T> 共享同一种 State）
struct TaskState {
    std::mutex mtx;
    std::condition_variable cv;
    bool done = false;
    bool started = false;
    Any value;
    std::exception_ptr err;
    std::vector<std::function<void(Any)>> callbacks;
    std::function<Any()> fn;
    std::thread th;
};

inline void vox_task_start(std::shared_ptr<TaskState> s) {
    if (!s) return;
    bool needStart = false;
    {
        std::lock_guard<std::mutex> lk(s->mtx);
        if (s->started) return;
        s->started = true;
        needStart = (s->fn != nullptr);      // ★ 协程 task（fn 为 null）不启动线程
    }
    if (!needStart) return;                  // ★ 等协程自己 resume 时设 done

    auto st = s;
    st->th = std::thread([st]() {
        Any v;
        try { if (st->fn) v = st->fn(); }
        catch (...) {
            std::lock_guard<std::mutex> lk(st->mtx);
            st->err = std::current_exception();
            st->done = true;
            st->cv.notify_all();
            return;
        }
        std::vector<std::function<void(Any)>> cbs;
        {
            std::lock_guard<std::mutex> lk(st->mtx);
            st->value = std::move(v);
            st->done = true;
            cbs = std::move(st->callbacks);
            st->callbacks.clear();
        }
        st->cv.notify_all();
        for (auto& cb : cbs) { try { cb(st->value); } catch(...) {} }
    });
    st->th.detach();
}


template<typename T>
class Task {
    std::shared_ptr<TaskState> state_;
    template<typename U> friend class Task;

public:
    Task() : state_(std::make_shared<TaskState>()) {}
    explicit Task(std::shared_ptr<TaskState> s) : state_(std::move(s)) {}

    template<typename F>
    static Task run(F f) {
        auto s = std::make_shared<TaskState>();
        s->fn = [f]() -> Any {
            if constexpr (std::is_void_v<decltype(f())>) {
                f();
                return Any{};
            } else {
                return Any(f());
            }
        };
        return Task(s);
    }

    void start() { vox_task_start(state_); }

    T get() {
        vox_task_start(state_);
        std::unique_lock<std::mutex> lk(state_->mtx);
        state_->cv.wait(lk, [&]{ return state_->done; });
        if (state_->err) std::rethrow_exception(state_->err);
        return vox_from_any<T>(state_->value);   // ★ 这里
    }

    template<typename CB>
    Task& then(CB cb) {
        vox_task_start(state_);
        bool now = false;
        Any storedAny;
        {
            std::lock_guard<std::mutex> lk(state_->mtx);
            if (state_->done) {
                if (state_->err) return *this;
                storedAny = state_->value;
                now = true;
            } else {
                state_->callbacks.push_back([cb](Any a) {
                    try {
                        if constexpr (std::is_invocable_v<CB&, Any>) cb(a);
                        else                                         cb(vox_from_any<T>(a));
                    } catch(...) {}
                });
            }
        }
        if (now) {
            try {
                if constexpr (std::is_invocable_v<CB&, Any>) cb(storedAny);
                else                                         cb(vox_from_any<T>(storedAny));
            } catch(...) {}
        }
        return *this;
    }

    // C++20 协程
    struct promise_type {
        Any value;
        std::exception_ptr err;
        std::shared_ptr<TaskState> st;

        Task get_return_object() {
            auto s = std::make_shared<TaskState>();
            st = s;
            return Task{ s };
        }
        std::suspend_never initial_suspend() noexcept { return {}; }
        std::suspend_never final_suspend()   noexcept { return {}; }
        void return_value(T v) {
            value = Any(std::move(v));
            if (!st) return;
            std::vector<std::function<void(Any)>> cbs;
            {
                std::lock_guard<std::mutex> lk(st->mtx);
                st->value = value;
                st->done = true;
                cbs = std::move(st->callbacks);
                st->callbacks.clear();
            }
            st->cv.notify_all();
            for (auto& cb : cbs) { try { cb(st->value); } catch(...) {} }
        }

        void unhandled_exception() {
            err = std::current_exception();
            if (!st) return;
            std::vector<std::function<void(Any)>> cbs;
            {
                std::lock_guard<std::mutex> lk(st->mtx);
                st->err = err;
                st->done = true;
                cbs = std::move(st->callbacks);
                st->callbacks.clear();
            }
            st->cv.notify_all();
            for (auto& cb : cbs) { try { cb(Any{}); } catch(...) {} }
        }
    };

    bool await_ready() const noexcept { return state_ && state_->done; }
    void await_suspend(std::coroutine_handle<> h) {
        vox_task_start(state_);         // ★ 先启动（fn 非空则开线程；协程 task 则空操作）
        bool done = false;
        {
            std::lock_guard<std::mutex> lk(state_->mtx);
            done = state_->done;
            if (!done) state_->callbacks.push_back([h](Any){ h.resume(); });
        }
        if (done) h.resume();           // ★ 锁外 resume，避免死锁
    }
    T await_resume() {
        if (state_->err) std::rethrow_exception(state_->err);
        return vox_from_any<T>(state_->value);
    }

    template<typename U>
    Task(Task<U>&& other) : state_(std::move(other.state_)) {}
};


template<>
class Task<void> {
    std::shared_ptr<TaskState> state_;

public:
    Task() : state_(std::make_shared<TaskState>()) {}
    explicit Task(std::shared_ptr<TaskState> s) : state_(std::move(s)) {}

    template<typename F>
    static Task run(F f) {
        auto s = std::make_shared<TaskState>();
        s->fn = [f]() -> Any {
            if constexpr (std::is_void_v<decltype(f())>) {
                f();
                return Any{};
            } else {
                return Any(f());
            }
        };
        return Task(s);
    }

    void start() { vox_task_start(state_); }

    void get() {
        vox_task_start(state_);
        std::unique_lock<std::mutex> lk(state_->mtx);
        state_->cv.wait(lk, [&]{ return state_->done; });
        if (state_->err) std::rethrow_exception(state_->err);
    }

    template<typename CB>
    Task& then(CB cb) {
        vox_task_start(state_);
        bool now = false;
        {
            std::lock_guard<std::mutex> lk(state_->mtx);
            if (state_->done) {
                if (state_->err) return *this;
                now = true;
            } else {
                state_->callbacks.push_back([cb](Any) {
                    try { cb(); } catch(...) {}
                });
            }
        }
        if (now) { try { cb(); } catch(...) {} }
        return *this;
    }

    struct promise_type {
        std::exception_ptr err;
        std::shared_ptr<TaskState> st;

        Task get_return_object() {
            auto s = std::make_shared<TaskState>();
            st = s;
            return Task{ s };
        }
        std::suspend_never initial_suspend() noexcept { return {}; }
        std::suspend_never final_suspend()   noexcept { return {}; }
        void return_void() {
            if (!st) return;
            std::vector<std::function<void(Any)>> cbs;
            {
                std::lock_guard<std::mutex> lk(st->mtx);
                st->done = true;
                cbs = std::move(st->callbacks);
                st->callbacks.clear();
            }
            st->cv.notify_all();
            for (auto& cb : cbs) { try { cb(Any{}); } catch(...) {} }
        }

        void unhandled_exception() {
            err = std::current_exception();
            if (!st) return;
            std::vector<std::function<void(Any)>> cbs;
            {
                std::lock_guard<std::mutex> lk(st->mtx);
                st->err = err;
                st->done = true;
                cbs = std::move(st->callbacks);
                st->callbacks.clear();
            }
            st->cv.notify_all();
            for (auto& cb : cbs) { try { cb(Any{}); } catch(...) {} }
        }
    };

    bool await_ready() const noexcept { return state_ && state_->done; }
    void await_suspend(std::coroutine_handle<> h) {
        vox_task_start(state_);
        bool done = false;
        {
            std::lock_guard<std::mutex> lk(state_->mtx);
            done = state_->done;
            if (!done) state_->callbacks.push_back([h](Any){ h.resume(); });
        }
        if (done) h.resume();
    }
    void await_resume() {
        if (state_->err) std::rethrow_exception(state_->err);
    }

    template<typename U>
    Task(Task<U>&& other) : state_(std::move(other.state_)) {}
};

// ============================================================
// make_task —— vox_task_run 内部用的工厂
// 接收一个返回 Any 的可调用体，解包后交给 Task<T>::run
// ============================================================
template<typename T, typename F>
Task<T> make_task(F f) {
    if constexpr (std::is_void_v<T>) {
        return Task<void>::run([f]() { f(); });
    } else {
        return Task<T>::run([f]() -> T {
            return vox_from_any<T>(f());
        });
    }
}

} // namespace vox
template <typename T> 
using Task = vox::Task<T>;

// ============================================================
// 提供给 Vox 的 extern 函数
// ============================================================
template <typename T>
vox::Task<T> vox_task_run(vox::Any fn_any) {
    auto t = vox::make_task<T>([fn_any]() -> vox::Any {
        return fn_any._call_();
    });
    t.start();
    return t;
}

template <typename T>
T vox_task_get(vox::Task<T> h) {
    return h.get();
}

template <typename T>
bool vox_task_ready(vox::Task<T> h) {
    return h.ready();
}

template <typename T>
void vox_task_then(vox::Task<T> h, std::function<void(T)> cb) {
    h.then(cb);
}

namespace vox {
// ★ 取 optional 内部值的【左值引用】，供 `ref x` 传给 T& 形参使用。
//   语义与读不同：空的 optional 会就地 emplace() 一个默认值，
//   因为调用方（如 vin / 输入函数）是要往里写的。
template <class T>
inline T& vox_opt_get_ref(std::optional<T>& o) {
    if (!o) o.emplace();          // T 需可默认构造（String / 数值 / 类都能）
    return *o;
}
template <class T>
inline const T& vox_opt_get_ref(const std::optional<T>& o) {
    if (!o) throw ::vox::Exception(
        "null-access: cannot take a writable reference to an empty optional");
    return *o;
}
} // namespace vox


namespace vox {

// ==================== weak_ptr 支持（全文件唯一一份）====================
// 依赖：vox::Exception / vox::Reactive<T> / <memory> / <optional> / <type_traits>
//       所以必须放在 Exception 和 Reactive 都定义完之后（= 文件末尾）

template <class T>
inline std::shared_ptr<T> vox_weak_lock(const std::weak_ptr<T>& w) noexcept {
    return w.lock();
}

// ★ 兜底：只对「非 weak_ptr」生效。
//   必须排除 weak_ptr —— 否则 weak_ptr<Node>& 会被这条 T& 抢走：
//     · 绑 T&              → identity 转换
//     · 绑 const weak_ptr<T>& → 多一层 const，排名更差
//   结果返回 weak_ptr&，-> 直接爆 "base operand of '->' has non-pointer type"
template <class T,
          typename = std::enable_if_t<
              !VoxIsWeakPtr<std::remove_cv_t<std::remove_reference_t<T>>>::value>>
inline T& vox_weak_lock(T& v) noexcept { return v; }

template <class T>
inline T* vox_weak_deref(const std::weak_ptr<T>& w) {
    auto s = w.lock();
    if (!s) throw ::vox::Exception("Exception", "null-access: weak reference is expired");
    return s.get();
}

// ---- 赋值：全部用 <T, U> 双模板，才能支持 weak<Base> ← shared<Derived> ----
template <class T, class U>
inline void vox_weak_assign(std::weak_ptr<T>& w, const std::shared_ptr<U>& s) noexcept {
    static_assert(std::is_convertible_v<U*, T*>, "weak assign: incompatible types");
    w = s;
}
template <class T, class U>
inline void vox_weak_assign(std::weak_ptr<T>& w, const std::weak_ptr<U>& s) noexcept {
    static_assert(std::is_convertible_v<U*, T*>, "weak assign: incompatible types");
    w = s;
}
// 兼容 optional<shared_ptr<T>> 这条老路径
template <class T, class U>
inline void vox_weak_assign(std::weak_ptr<T>& w,
                            const std::optional<std::shared_ptr<U>>& s) noexcept {
    if (s.has_value()) w = *s; else w.reset();
}
template <class T>
inline void vox_weak_assign(std::weak_ptr<T>& w, std::nullptr_t) noexcept { w.reset(); }

// ★ Reactive<T> 必须放在最后：它内部要调用上面那几个，
//   普通查找只认"定义点之前"的声明
template <class T, class U>
inline void vox_weak_assign(std::weak_ptr<T>& w, const vox::Reactive<U>& r) {
    vox_weak_assign(w, static_cast<U>(r));     // Reactive<U>::operator U()
}
template<class T, class U>
inline void vox_weak_assign(std::weak_ptr<T>& w, const std::optional<vox::Reactive<U>>& r) noexcept {
    if (!r) {
        w.reset();
        return;
    }

    vox_weak_assign(w, *r);
}

template <class T>
inline bool vox_is_null(const std::weak_ptr<T>& w) noexcept { return w.expired(); }
template <class T>
inline bool vox_truthy(const std::weak_ptr<T>& w) noexcept { return !w.expired(); }

} // namespace vox



// ============================================================================
//  ★ 编译期类型标签：把 C++ 类型映射成 Vox 类型名字符串
//    只服务于 `is T<...>` 这种运行时判定，不动 vox_type_name_of / typeof
//    未知类型 → "?"，匹配时当通配符
// ============================================================================
namespace vox {

inline std::string vox_tag_trim(std::string s){
    while (!s.empty() && (s.front() == ' ' || s.front() == '\t')) s.erase(s.begin());
    while (!s.empty() && (s.back()  == ' ' || s.back()  == '\t')) s.pop_back();
    return s;
}

// ---- 标量：用 is_same / 宽度判断，避免 int32_t == int 的平台性重定义 ----
template <class U>
inline std::string vox_scalar_tag(){
    using T = std::remove_cv_t<std::remove_reference_t<U>>;
    if constexpr (std::is_same_v<T, bool>)              return "bool";
    else if constexpr (std::is_same_v<T, const char*> ||
                       std::is_same_v<T, char*>)        return "string";
    else if constexpr (std::is_same_v<T, String>)       return "string";
    else if constexpr (std::is_same_v<T, float>)        return "float";
    else if constexpr (std::is_same_v<T, double>)       return "double";
    else if constexpr (std::is_integral_v<T>){
        // ★ int 必须在宽度分支之前判，否则 x86 上 int 会被当成 int32
        if constexpr (std::is_same_v<T, int>)           return "int";
        else if constexpr (std::is_signed_v<T>){
            if constexpr (sizeof(T) == 1) return "int8";
            else if constexpr (sizeof(T) == 2) return "int16";
            else if constexpr (sizeof(T) == 4) return "int32";
            else                           return "int64";
        } else {
            if constexpr (sizeof(T) == 1) return "uint8";
            else if constexpr (sizeof(T) == 2) return "uint16";
            else if constexpr (sizeof(T) == 4) return "uint32";
            else                           return "uint64";
        }
    }
    else return "?";
}

// ---- 容器 / 元组：偏特化递归 ----
template <class T> struct VoxTagOf {
    static std::string get(){ return vox_scalar_tag<T>(); }
};
template <class T> struct VoxTagOf<List<T>> {
    static std::string get(){ return "List<" + VoxTagOf<T>::get() + ">"; }
};
template <class T> struct VoxTagOf<FinalList<T>> {
    static std::string get(){ return "FinalList<" + VoxTagOf<T>::get() + ">"; }
};
template <class K, class V> struct VoxTagOf<Dict<K, V>> {
    static std::string get(){
        return "Dict<" + VoxTagOf<K>::get() + ", " + VoxTagOf<V>::get() + ">";
    }
};
template <class K, class V> struct VoxTagOf<FinalDict<K, V>> {
    static std::string get(){
        return "FinalDict<" + VoxTagOf<K>::get() + ", " + VoxTagOf<V>::get() + ">";
    }
};
template <class... Ts> struct VoxTagOf<std::tuple<Ts...>> {
    static std::string get(){
        std::string r = "tuple<";
        bool first = true;
        ((r += (first ? "" : ", ") + VoxTagOf<Ts>::get(), first = false), ...);
        return r + ">";
    }
};

template <class T>
inline String vox_type_tag(){
    using U = std::remove_cv_t<std::remove_reference_t<T>>;
    return String(VoxTagOf<U>::get().c_str());
}

template <class T> struct VoxTagOf<std::shared_ptr<T>> {
    static std::string get(){ return VoxTagOf<T>::get(); }
};
template <class T> struct VoxTagOf<std::weak_ptr<T>> {
    static std::string get(){ return VoxTagOf<T>::get(); }
};
template <class T> struct VoxTagOf<std::optional<T>> {
    static std::string get(){ return VoxTagOf<T>::get(); }
};

// ---- "Dict<string, int>" → base="Dict", args={"string","int"} ----
inline void vox_tag_split(const std::string& s,
                          std::string& base, std::vector<std::string>& args){
    args.clear();
    auto lt = s.find('<');
    if (lt == std::string::npos){ base = s; return; }

    base = vox_tag_trim(s.substr(0, lt));
    std::size_t end = s.size();
    if (end > lt && s[end - 1] == '>') end--;

    int depth = 0;
    std::size_t start = lt + 1;
    for (std::size_t i = lt + 1; i < end; ++i){
        char c = s[i];
        if (c == '<')      depth++;
        else if (c == '>') depth--;
        else if (c == ',' && depth == 0){
            args.push_back(vox_tag_trim(s.substr(start, i - start)));
            start = i + 1;
        }
    }
    if (start < end) args.push_back(vox_tag_trim(s.substr(start, end - start)));
}

// ---- 递归匹配：base 必须相同，参数个数相同，逐个递归；"?" 是通配 ----
inline bool vox_tag_match(const std::string& a, const std::string& b){
    if (a == b) return true;
    if (a == "?" || b == "?") return true;

    std::string ab, bb;
    std::vector<std::string> aa, ba;
    vox_tag_split(a, ab, aa);
    vox_tag_split(b, bb, ba);

    if (ab != bb) return false;
    if (aa.size() != ba.size()) return false;
    for (std::size_t i = 0; i < aa.size(); ++i){
        if (!vox_tag_match(aa[i], ba[i])) return false;
    }
    return true;
}

// ---- `is` 的唯一入口 ----
template <class T>
inline bool vox_is_type_ex(const T& v, const String& want){
    const std::string w(want.raw());

    // 1) 不带泛型 → 完全走老逻辑（继承链 / 容器种类 / 标量）
    if (w.find('<') == std::string::npos){
        return vox_is_type(v, want);
    }

    // 2) 带泛型 → 编译期 tag 精确比
    const std::string full = vox_type_tag<T>().raw();
    if (full != "?"){
        return vox_tag_match(full, w);
    }

    // 3) 静态类型不可知（any / 模板参数 / 未登记类）
    //    ★ 明确降级：只比种类，跟旧行为一致（不是"忘了"，是唯一的合理选择）
    std::string kind = w.substr(0, w.find('<'));
    return vox_is_type(v, String(kind.c_str()));
}

} // namespace vox


namespace vox {

template <class U>
inline std::string vox_tag_of_type(){ return VoxTagOf<U>::get(); }

// ★ Any 专用重载（非模板精确匹配，优先于下面的泛型模板）
inline bool vox_is_type_ex(const Any& a, const String& want){
    const std::string w(want.raw());

    // 不带泛型：种类 / 继承链老逻辑
    if (w.find('<') == std::string::npos){
        return vox_is_type(a, want);
    }

    if (a.isNull()) return false;

    // 用装箱时记下的真实类型 tag
    const std::string full = a._tag_full
                           ? a._tag_full(a._ptr.get()).raw()
                           : std::string("?");

    if (full != "?"){
        return vox_tag_match(full, w);
    }

    // 真拿不到 → 只比种类
    std::string kind = w.substr(0, w.find('<'));
    return vox_is_type(a, String(kind.c_str()));
}

} // namespace vox


// ============================================================
// CLI 参数桥接（供 Vox 的 extern 声明使用，全局命名空间）
// ============================================================
void vox_cli_init(int argc, char** argv);

#endif