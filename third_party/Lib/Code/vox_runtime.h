#ifndef VOX_RUNTIME_H
#define VOX_RUNTIME_H

#ifdef _WIN32
    #ifndef SDL_MAIN_HANDLED
    #define SDL_MAIN_HANDLED
    #endif
#endif

#ifdef _WIN32
    // ??__asm__  windows.h ?
    //   C++  vox_GetModuleFileNameA?GetModuleFileNameA
    //   __stdcall ?32 ?GetModuleFileNameA@12?libkernel32.a?
    //   64  __stdcall ?GetModuleFileNameA
    extern "C" unsigned long __stdcall vox_GetModuleFileNameA(
        void* hModule, char* lpFilename, unsigned long nSize)
        __asm__("GetModuleFileNameA");
    extern "C" void* __stdcall vox_GetModuleHandleA(const char* name)
        __asm__("GetModuleHandleA");
    extern "C" void* __stdcall vox_GetProcAddress(void* module, const char* name)
        __asm__("GetProcAddress");
    extern "C" void __stdcall vox_ExitProcess(unsigned int code)
        __asm__("ExitProcess");
#endif

#include <cstdint>
#include <string>
#include <vector>
#include <map>
#include <initializer_list>
#include <utility>
#include <type_traits>
#include <optional>
#include <cstdlib>
#include <csignal>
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
#include <cmath>

// ---- Windows ?UTF-8 ?windows.h?----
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
// vox::  ? Vox ?
// ============================================================

namespace vox {
// "?
struct NoInit {};

// ?Vox  UTF-8indows ?std::filesystem::path ?
//    ANSI 
//   "Cannot convert character sequence: Illegal byte sequence"?
//   ?UTF-8 ?Windows ?
inline std::filesystem::path vox_fs_path(const std::string& s) {
#if defined(_WIN32)
    return std::filesystem::path(
        reinterpret_cast<const char8_t*>(s.c_str()));
#else
    return std::filesystem::path(s);
#endif
}

// ??filesystem::path  UTF-8 ?std::string?
//   Windows ?path::string()  ANSI/?
inline std::string vox_path_to_utf8(const std::filesystem::path& p) {
#if defined(_WIN32)
    auto u8 = p.u8string();
    return std::string(u8.begin(), u8.end());
#else
    return p.string();
#endif
}

// ?vox_init_console 
inline bool& vox_color_enabled() {
    static bool v = false;
    return v;
}

// ---------- ?----------
struct Frame {
    std::string file;
    int line = 0;
    std::string sourceLine;
    int col1Start = 0, col1Len = 0;
    int col2Start = -1, col2Len = 0;   // -1 ?span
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

// ?optional  T{}
namespace vox_detail {
    template<typename T> struct is_vox_optional_impl : std::false_type {};
    template<typename T> struct is_vox_optional_impl<std::optional<T>> : std::true_type {};
}

template<typename T>
inline T vox_opt_get(const std::optional<T>& o) {
    return o.has_value() ? *o : T{};
}

// ??optional 171?const  ?1?const 1?
//   ?vox_opt_get(x).add(...) / .setXxx(...)  mutation ?
//   ?const T& const ?discards qualifiers'?
template<typename T,
         typename = std::enable_if_t<
             !vox_detail::is_vox_optional_impl<
                 std::remove_cv_t<std::remove_reference_t<T>>>::value>>
inline T& vox_opt_get(T& v) {
    return v; 
}

// ??optional 17const  ? const 1?
//    / const lvalue value  T&?
template<typename T,
         typename = std::enable_if_t<
             !vox_detail::is_vox_optional_impl<
                 std::remove_cv_t<std::remove_reference_t<T>>>::value>>
inline const T& vox_opt_get(const T& v) {
    return v; 
}

// ============================================================
// ?Exception?
// ============================================================
class Exception {
public:
    std::string _type, _text, _path, _exceptionCode;
    int _line;
    std::vector<Frame> _trace;
    std::map<std::string, std::string> _locals;

    Exception() : _line(0) {}

    Exception(NoInit) : _line(0) {}

    // ?hrow vox::Exception("null-access: ...")?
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
        // ???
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
        //  Vox  raise  p,c,l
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

    // ?
    virtual bool vox_is_type(const std::string& t) const { return t == "Exception"; }
    virtual bool vox_reflect_has(const std::string&) const { return false; }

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

            //  tab  4  caret 
            std::string src;
            int visualStart = 0;
            int visualCol2 = 0;
            {
                int col1 = fr.col1Start;
                int col2 = fr.col2Start;
                for (int i = 0; i < (int)fr.sourceLine.size(); ++i){
                    char ch = fr.sourceLine[i];
                    int w = (ch == '\t') ? 4 : 1;
                    if (i < col1) visualStart += w;
                    if (col2 >= 0 && i < col2) visualCol2 += w;
                    if (ch == '\t') src += "    ";
                    else src += ch;
                }
            }

            r += "    " + src + "\n";

            std::string ul(src.size(), ' ');


            if (fr.col2Start >= 0) {
                int e1 = 5;
                for (int i = 0; i < e1 && i < (int)ul.size(); i++) ul[i] = '^';
                int p = e1;
                if (p < (int)ul.size() && ul[p] == ' ') p++;
                for (int i = p; i < (int)ul.size(); i++) ul[i] = '~';
            } else {
                int start = visualStart;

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

            // 
            if (fi + 1 < _trace.size()) {
                const Frame& nxt = _trace[fi + 1];
                if (!nxt.funcName.empty() &&
                    (nxt.file != fr.file || nxt.funcName != fr.funcName)) {
                    std::string nfile = nxt.file;
                    auto slash = nfile.find_last_of("/\\");
                    if (slash != std::string::npos) nfile = nfile.substr(slash + 1);
                    r += "    ";
                    r += LOCALS;
                    r += "-> " + nxt.funcName + "()  [" + nfile + ":" +
                         std::to_string(nxt.line) + "]";
                    r += RESET;
                    r += "\n";
                }
            }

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

    // ?exception()  traceback()
    std::string exception() const {
        return traceback();
    }

    const std::string& message() const { return _text; }
    const std::string& type()    const { return _type; }
    const std::string& path()    const { return _path; }
    const std::string& code()    const { return _exceptionCode; }
    int                line()    const { return _line; }
};

// ---------- ?----------
// ?runner ?runner ?LoadLibrary ?
// ?DllMain  1114?
inline void vox_dump_global_error(const std::string& text) {
    const char* p = std::getenv("VOX_GLOBAL_ERROR_LOG");
    if (!p || !*p) return;
    FILE* f = std::fopen(p, "wb");
    if (!f) return;
    std::fwrite(text.data(), 1, text.size(), f);
    std::fflush(f);
    std::fclose(f);
}

// DLL ?Vox  traceback
inline void vox_init_console();

template <typename F>
inline auto vox_global_init(F&& f, const char* file, int line, int col, int len, const char* src) -> decltype(f()) {
    try {
        return f();
    } catch (const vox::Exception& e) {
        //  main ?FrameGuard?
        // ?frame?Exception::exception() ?Vox ?
        vox::Exception ex = e;
        Frame f;
        f.file = file ? file : "?";
        f.line = line;
        f.sourceLine = src ? src : "";
        f.col1Start = col;
        f.col1Len = len > 0 ? len : ((src && *src) ? (int)std::string(src).size() : 1);
        f.funcName = "<global init>";
        ex._trace.push_back(f);
        //  runner  DllMain ?
        vox_dump_global_error(ex.exception() + "\n");
        std::abort();
    } catch (const std::exception& e) {
        std::cerr << "std::exception during global initialization: " << e.what() << std::endl;
        std::exit(2);
    } catch (...) {
        std::cerr << "unknown exception during global initialization" << std::endl;
        std::exit(3);
    }
}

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
VOX_DEFINE_EXCEPTION(NullReferenceException)
#undef VOX_DEFINE_EXCEPTION

// ?/ std::shared_ptr 1?
//    null ?traceback
//   ?NullReferenceException?catch?
template <class T>
inline T* vox_ptr_check(const std::shared_ptr<T>& p, const char* what){
    if (!p){
        throw NullReferenceException(
            "NullReferenceException",
            std::string("null reference: '") +
            ((what && *what) ? what : "?") +
            "' is null (did you forget 'new'?)");
    }
    return p.get();
}

// ---- optional --point-check native crash reporting ----
// Enabled only when VOX_POINT_CHECK_REPORT is set by `vox run --point-check`.
// Best-effort: only OS-delivered invalid accesses are caught; silent memory
// corruption and still-mapped dangling memory cannot be diagnosed.
inline void vox_point_check_write_report(const std::string& report) {
    const char* rawPath = std::getenv("VOX_POINT_CHECK_REPORT");
    if (!rawPath || !*rawPath) return;
    std::ofstream out(rawPath, std::ios::binary | std::ios::app);
    if (out) {
        out << report;
        if (report.empty() || report.back() != '\n') out << "\n";
        out.flush();
    }
}

#ifdef _WIN32
namespace vox_point_check_detail {
struct VoxNativeExceptionRecord {
    unsigned long ExceptionCode;
    unsigned long ExceptionFlags;
    void* ExceptionRecord;
    void* ExceptionAddress;
    unsigned long NumberParameters;
    std::uintptr_t ExceptionInformation[15];
};
struct VoxNativeExceptionPointers {
    VoxNativeExceptionRecord* ExceptionRecord;
    void* ContextRecord;
};
using VoxPointCheckAddVeh = void* (__stdcall *)(unsigned long, long (__stdcall *)(void*));

inline long __stdcall vox_point_check_vectored(void* info) {
    auto* ep = static_cast<VoxNativeExceptionPointers*>(info);
    if (!ep || !ep->ExceptionRecord) return 0;
    const auto& er = *ep->ExceptionRecord;
    const unsigned long code = er.ExceptionCode;
    if (code != 0xC0000005ul && code != 0xC0000006ul) return 0;

    unsigned long long access = 99;
    unsigned long long fault = 0;
    if (er.NumberParameters >= 2) {
        access = static_cast<unsigned long long>(er.ExceptionInformation[0]);
        fault = static_cast<unsigned long long>(er.ExceptionInformation[1]);
    }
    const char* kind = access == 0 ? "read" : (access == 1 ? "write" : (access == 8 ? "execute" : "unknown"));
    char msg[320];
    std::snprintf(msg, sizeof(msg),
        "suspected invalid pointer access (native %s, %s, fault address 0x%llx)",
        code == 0xC0000005ul ? "access violation" : "in-page error",
        kind, fault);
    try {
        Exception ex("PointCheckException", msg);
        vox_point_check_write_report(ex.traceback());
    } catch (...) {
    }
    vox_ExitProcess(code);
    return 0;
}

inline void vox_point_check_install_windows() {
    if (!std::getenv("VOX_POINT_CHECK_REPORT")) return;
    static bool installed = false;
    if (installed) return;
    installed = true;
    void* h = vox_GetModuleHandleA("kernel32.dll");
    if (!h) return;
    void* raw = vox_GetProcAddress(h, "AddVectoredExceptionHandler");
    if (!raw) return;
    auto add = reinterpret_cast<VoxPointCheckAddVeh>(raw);
    add(1, &vox_point_check_vectored);
}
}
#endif

inline void vox_point_check_install() {
#ifdef _WIN32
    vox_point_check_detail::vox_point_check_install_windows();
#else
    if (!std::getenv("VOX_POINT_CHECK_REPORT")) return;
    static bool installed = false;
    if (installed) return;
    installed = true;
    std::signal(SIGSEGV, [](int sig) {
        try {
            Exception ex("PointCheckException", "suspected invalid pointer access (native segmentation fault)");
            vox_point_check_write_report(ex.traceback());
        } catch (...) {
        }
        _exit(128 + sig);
    });
#ifdef SIGBUS
    std::signal(SIGBUS, [](int sig) {
        try {
            Exception ex("PointCheckException", "suspected invalid pointer access (native bus error)");
            vox_point_check_write_report(ex.traceback());
        } catch (...) {
        }
        _exit(128 + sig);
    });
#endif
#endif
}

// delete obj: run the guarded Vox destructor once, then release this reference.
template <class T>
inline void vox_delete_shared(std::shared_ptr<T>& p) {
    if (!p) return;
    p->_vox_destroy_();
    p.reset();
}

// FinalList<T> and const fields expose const shared_ptr<T>&; they cannot be
// reset through the reference, so delete only runs the guarded destructor.
template <class T>
inline void vox_delete_shared(const std::shared_ptr<T>& p) {
    if (!p) return;
    p->_vox_destroy_();
}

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
    struct Entry {
        int order = 0;
        std::function<void(Args...)> fn;
    };
    std::vector<Entry> _handlers;

    Signal() = default;
    Signal(NoInit) {}                          // ?ClassNode ?NoInit 

    Signal(const Signal&) = default;
    Signal& operator=(const Signal&) = default;

    template<typename F>
    void connect(F&& fn, int order = 0) {
        _handlers.push_back(Entry{order, std::function<void(Args...)>(std::forward<F>(fn))});
    }

    void emit(Args... args) {
        auto snapshot = _handlers;
        std::stable_sort(snapshot.begin(), snapshot.end(),
                         [](const Entry& a, const Entry& b) { return a.order < b.order; });
        for (auto& h : snapshot) {
            if (h.fn) h.fn(args...);
        }
    }

    // ??e(10) allNode  e(10)  e.emit(10)?
    void operator()(Args... args) {
        emit(args...);
    }

    void disconnectAll() { _handlers.clear(); }
    bool empty() const   { return _handlers.empty(); }
};

// ----------  ----------
class String;
class Any;
template <class U> std::string vox_tag_of_type();
template<typename T> T vox_from_any(const Any&);
template<typename T> class List;
template<typename T> class FinalList;
template<typename K, typename V> class Dict;
template<typename K, typename V> class FinalDict;
template<typename T> class Reactive;
template<typename T> class VoxPoint;
template<typename T> class Task;

// ---------- vox_str?vox::String ----------
template<typename T> String vox_str(const T& v);
inline String vox_str(const String& s);
inline String vox_str(const char* s);
inline String vox_str(char c);
inline String vox_str(bool b);
template<typename T> String vox_str(const std::optional<T>& opt);

// ? tuple ?
//   ?List 
template<typename T> String vox_str(const List<T>& list);
template<typename T> String vox_str(const FinalList<T>& list);
template<typename K, typename V> String vox_str(const Dict<K, V>& dict);
template<typename K, typename V> String vox_str(const FinalDict<K, V>& dict);
template<typename... Args> String vox_str(const std::tuple<Args...>& t);

// ---------- UTF-8  ----------
inline int vox_utf8_char_len(char b){
    unsigned char c = static_cast<unsigned char>(b);
    if ((c & 0x80) == 0)     return 1;   // 0xxxxxxx
    if ((c & 0xE0) == 0xC0)  return 2;   // 110xxxxx
    if ((c & 0xF0) == 0xE0)  return 3;   // 1110xxxx
    if ((c & 0xF8) == 0xF0)  return 4;   // 11110xxx
    return 1;                            //  1 
}

// ---------- UTF-8 ?----------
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

//  ???
inline int vox_utf8_count_upto(const std::string& s, size_t end) {
    int n = 0;
    for (size_t i = 0; i < end && i < s.size();) {
        i += vox_utf8_char_len(s[i]);
        n++;
    }
    return n;
}

// ============================================================
// Python 3 slice.indices()  [s, e) + st
//  false  step == 0?
// ???List::check_index ?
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
// String  ? Vox 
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

    // ---- ?C++  ----
    const std::string& raw() const { return _data; }
    operator const std::string&() const { return _data; }

    // ---- Vox  ----
    int  size()  const { return vox_utf8_count(_data); }
    int  byteSize() const { return (int)_data.size(); }
    int  byteAt(int i) const {
        if (i < 0 || i >= (int)_data.size()) return -1;
        return (int)(unsigned char)_data[(std::size_t)i];
    }
    bool empty() const { return _data.empty(); }
    String substr(int start, int len) const {
        int n = vox_utf8_count(_data);
        if (start < 0) start = 0;
        if (start >= n || len <= 0) return String();
        int end = start + len;
        if (end > n) end = n;
        std::size_t b = vox_utf8_offset(_data, start);
        std::size_t e = vox_utf8_offset(_data, end);
        return String(_data.substr(b, e - b));
    }
    String substr(int start) const {
        int n = vox_utf8_count(_data);
        if (start < 0) start = 0;
        if (start >= n) return String();
        std::size_t b = vox_utf8_offset(_data, start);
        return String(_data.substr(b));
    }
    // ---- /?----
    String byteSubstr(int start, int len) const {
        if (start < 0) start = 0;
        if (start >= (int)_data.size()) return String();
        if (len < 0) len = 0;
        return String(_data.substr((std::size_t)start, (std::size_t)len));
    }
    String byteSubstr(int start) const {
        if (start < 0) start = 0;
        if (start >= (int)_data.size()) return String();
        return String(_data.substr((std::size_t)start));
    }

    // ----  ----
    int _charIndex(std::size_t bytePos) const {
        if (bytePos == std::string::npos) return -1;
        return vox_utf8_count_upto(_data, bytePos);
    }
    int find(const String& needle) const {
        return _charIndex(_data.find(needle._data));
    }
    int find(const char* needle) const {
        return _charIndex(_data.find(needle));
    }
    int find(char c) const {
        return _charIndex(_data.find(c));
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

    // ---- ?----
    String  operator+(const String& other) const { return String(_data + other._data); }
    String  operator+(const char* other)   const { return String(_data + other); }
    String operator+(char c) const { return String(_data + std::string(1, c)); }
    // ?std::optional 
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

    // ---- Dict ?key  ----
    bool operator< (const String& o) const { return _data <  o._data; }
    bool operator> (const String& o) const { return _data >  o._data; }
    bool operator<=(const String& o) const { return _data <= o._data; }
    bool operator>=(const String& o) const { return _data >= o._data; }
    bool operator< (const char* o)   const { return _data <  std::string(o); }
    bool operator> (const char* o)   const { return _data >  std::string(o); }
    bool operator<=(const char* o)   const { return _data <= std::string(o); }
    bool operator>=(const char* o)   const { return _data >= std::string(o); }

    char&       operator[](int i)       { int n = (int)_data.size(); int k = i < 0 ? i + n : i; return _data[(std::size_t)k]; }
    const char& operator[](int i) const { int n = (int)_data.size(); int k = i < 0 ? i + n : i; return _data[(std::size_t)k]; }

    // ? s == '-' 
    bool operator==(char c) const { return _data.size() == 1 && _data[0] == c; }
    bool operator!=(char c) const { return !(*this == c); }
    int _cmpChar(char c) const {
        std::string o(1, c);
        if (_data < o) return -1;
        if (_data > o) return 1;
        return 0;
    }
    bool operator< (char c) const { return _cmpChar(c) <  0; }
    bool operator> (char c) const { return _cmpChar(c) >  0; }
    bool operator<=(char c) const { return _cmpChar(c) <= 0; }
    bool operator>=(char c) const { return _cmpChar(c) >= 0; }

    // ============================================================
    // ?
    // ============================================================

    // ---- ?ASCII ASCII ?----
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

    // ----  ----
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

    // ----  /  /  ----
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

    // ----  ----
    int indexOf(const String& p) const {
        return _charIndex(_data.find(p._data));
    }
    int lastIndexOf(const String& p) const {
        return _charIndex(_data.rfind(p._data));
    }

    // ----  /  ----
    String repeat(int n) const {
        if (n <= 0) return String();
        std::string r;
        r.reserve(_data.size() * n);
        for (int i = 0; i < n; i++) r += _data;
        return String(r);
    }
    String reverse() const {
        //  UTF-8 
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

    // ----  ----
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

    // ---- ?----
    int charCount() const { return vox_utf8_count(_data); }
    String charAt(int i) const {
        int n = charCount();
        if (i < 0) i += n;
        if (i < 0 || i >= n) return String();
        size_t b = vox_utf8_offset(_data, i);
        if (b >= _data.size()) return String();
        int len = vox_utf8_char_len(_data[b]);
        return String(_data.substr(b, len));
    }

    // ?s[i] StringTF-8 ?
    String _index_(int i) const { return charAt(i); }

    // ----  ----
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
    // ? / 
    // ============================================================
    String insert(int pos, const String& s) const {
        int n = vox_utf8_count(_data);
        if (pos < 0) pos = 0;
        if (pos > n) pos = n;
        std::size_t b = vox_utf8_offset(_data, pos);
        std::string r = _data;
        r.insert(b, s._data);
        return String(r);
    }

    String erase(int start, int len) const {
        int n = vox_utf8_count(_data);
        if (start < 0) start = 0;
        if (start >= n) return *this;
        if (len < 0) len = n - start;
        int end = start + len;
        if (end > n) end = n;
        std::size_t b = vox_utf8_offset(_data, start);
        std::size_t e = vox_utf8_offset(_data, end);
        std::string r = _data;
        r.erase(b, e - b);
        return String(r);
    }

    // ============================================================
    // ?codeAt?Unicode ?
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
    // ?format} ?{{ / }} ?
    // ============================================================
    String format() const {
        //  format?{} 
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
                    r += "{}";   // ?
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

    // ??reverse() / charAt() / charCount() ?
    String slice(std::optional<int> start = std::nullopt,
                 std::optional<int> end   = std::nullopt,
                 std::optional<int> step  = std::nullopt) const
    {
        const int n = charCount();
        int s, e, st;
        if (!vox_slice_indices(n, start, end, step, s, e, st)) {
            throw ValueException("ValueException", "slice step cannot be zero");
        }

        // ?size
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

    // ??char?char c = s.charAt(i)?
    operator char() const { 
        return _char_(); 
    }

    // ---- split?List ?----
    List<String> split(const String& sep) const;

    // ---- foreach  ----
    auto begin()       { return _data.begin(); }
    auto end()         { return _data.end(); }
    auto begin() const { return _data.begin(); }
    auto end()   const { return _data.end(); }

    // ---- UTF-8  ----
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
// ---------- std::optional  ----------
template<typename T>
String vox_str(const std::optional<T>& opt) {
    if (opt.has_value()) return vox_str(*opt);
    return String("null");
}

// optional ?
template<typename T>
inline String operator+(const std::optional<T>& lhs, const String& rhs) {
    return vox_str(lhs) + rhs;
}

template<typename T>
inline String operator+(const std::optional<T>& lhs, const char* rhs) {
    return vox_str(lhs) + rhs;
}

// ?List<T> 
template <typename T>
inline vox::String vox_typeof(const vox::List<T>&) {
    return "List";
}

// ?FinalList<T>
template <typename T>
inline vox::String vox_typeof(const vox::FinalList<T>&) {
    return "FinalList";
}

// ?Dict<K, V>
template <typename K, typename V>
inline vox::String vox_typeof(const vox::Dict<K, V>&) {
    return "Dict";
}

// ?FinalDict<K, V>
template <typename K, typename V>
inline vox::String vox_typeof(const vox::FinalDict<K, V>&) {
    return "FinalDict";
}

// ============================================================
// typeof / is ??
// ============================================================

// ---- 1. SFINAE 17 ----

//  vox_type_name()?
template<typename T, typename = void>
struct VoxHasTypeName : std::false_type {};

template<typename T>
struct VoxHasTypeName<T, std::void_t<decltype(std::declval<const T&>().vox_type_name())>>
    : std::true_type {};

//  vox_is_type(String)?
template<typename T, typename = void>
struct VoxHasIsType : std::false_type {};

template<typename T>
struct VoxHasIsType<T, std::void_t<decltype(std::declval<const T&>().vox_is_type(String()))>>
    : std::true_type {};

// ?vox_type_name_of(T)?
template<typename T, typename = void>
struct VoxHasFreeTypeName : std::false_type {};

template<typename T>
struct VoxHasFreeTypeName<T, std::void_t<decltype(vox_type_name_of(std::declval<const T&>()))>>
    : std::true_type {};

//  toString() 
template<typename T, typename = void>
struct VoxHasToStringMethod : std::false_type {};

template<typename T>
struct VoxHasToStringMethod<T, std::void_t<decltype(std::declval<const T&>().toString())>>
    : std::true_type {};



// ---- ""?----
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


// ? empty()tring / List / Dict 
template<typename T, typename = void>
struct VoxHasEmpty : std::false_type {};

template<typename T>
struct VoxHasEmpty<T, std::void_t<decltype(std::declval<const T&>().empty())>>
    : std::true_type {};

// ??T  static_cast<bool>?operator bool  bool 
template<typename T, typename = void>
struct VoxHasBoolConversion : std::false_type {};

template<typename T>
struct VoxHasBoolConversion<
    T,
    std::void_t<decltype(static_cast<bool>(std::declval<const T&>()))>
> : std::true_type {};

// ??weak_ptr
template <typename T>
struct VoxIsWeakPtr : std::false_type {};
template <typename T>
struct VoxIsWeakPtr<std::weak_ptr<T>> : std::true_type {};

// ??shared_ptr
template <typename T>
struct VoxIsSharedPtr : std::false_type {};
template <typename T>
struct VoxIsSharedPtr<std::shared_ptr<T>> : std::true_type {};

// ??std::optional<T>?
template<typename T>
struct VoxIsOptional : std::false_type {};

template<typename T>
struct VoxIsOptional<std::optional<T>> : std::true_type {};

// ??std::tuple<T...>?
template<typename T>
struct VoxIsTuple : std::false_type {};

template<typename... Args>
struct VoxIsTuple<std::tuple<Args...>> : std::true_type {};

//  vox_to_string(T)?
template<typename T, typename = void>
struct VoxHasFreeToString : std::false_type {};

template<typename T>
struct VoxHasFreeToString<T, std::void_t<decltype(vox_to_string(std::declval<const T&>()))>>
    : std::true_type {};


//  _hash_()?
template<typename T, typename = void>
struct VoxHasHashMagic : std::false_type {};
template<typename T>
struct VoxHasHashMagic<T, std::void_t<decltype(std::declval<T&>()._hash_())>>
    : std::true_type {};
// Shared-owned Vox classes use their pointee's _hash_ for Dict keys.
template<typename T>
struct VoxHasHashMagic<std::shared_ptr<T>, void> : VoxHasHashMagic<T> {};


// ---- Runtime class reflection support ----
// Generated Vox classes provide `bool vox_reflect_has(const vox::String&) const`.
template<typename T, typename = void>
struct VoxHasReflectHas : std::false_type {};
template<typename T>
struct VoxHasReflectHas<T, std::void_t<decltype(
    std::declval<const T&>().vox_reflect_has(std::declval<const std::string&>()))>>
    : std::true_type {};
template<typename T, typename = void>
struct VoxHasReflectOps : std::false_type {};
template<typename T>
struct VoxHasReflectOps<T, std::void_t<
    decltype(&T::vox_reflect_read),
    decltype(&T::vox_reflect_write),
    decltype(&T::vox_reflect_call)>>
    : std::true_type {};

// ---- 2. vox_typeof ----
// Built-in Vox value/container types are treated as deriving from the
// synthetic base type `VoxObject`. User classes also report VoxObject from
// their generated vox_is_type override. It is a type-test marker only:
// intrinsics such as int/string/List cannot be real C++ base classes, so the
// relationship is expressed through this trait. `any` is deliberately NOT a
// VoxObject (a boxed any is checked by what it holds, not by being any itself).
template<typename T> struct VoxIsVoxObject : std::integral_constant<bool, std::is_arithmetic_v<T>> {};
template<> struct VoxIsVoxObject<String> : std::true_type {};
template<> struct VoxIsVoxObject<std::string> : std::true_type {};
template<> struct VoxIsVoxObject<const char*> : std::true_type {};
template<> struct VoxIsVoxObject<char*> : std::true_type {};
template<typename T> struct VoxIsVoxObject<List<T>> : std::true_type {};
template<typename T> struct VoxIsVoxObject<FinalList<T>> : std::true_type {};
template<typename K, typename V> struct VoxIsVoxObject<Dict<K, V>> : std::true_type {};
template<typename K, typename V> struct VoxIsVoxObject<FinalDict<K, V>> : std::true_type {};
template<typename... Ts> struct VoxIsVoxObject<std::tuple<Ts...>> : std::true_type {};
template<typename T> struct VoxIsVoxObject<std::optional<T>> : VoxIsVoxObject<T> {};
template<typename T> struct VoxIsVoxObject<Reactive<T>> : std::true_type {};
template<typename T> struct VoxIsVoxObject<VoxPoint<T>> : std::true_type {};
template<typename T> struct VoxIsVoxObject<Task<T>> : std::true_type {};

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
    

    // 
    else if constexpr (VoxHasTypeName<U>::value)              return v.vox_type_name();

    // ?
    else if constexpr (VoxHasFreeTypeName<U>::value)          return vox_type_name_of(v);

    // 
    else return String("unknown");
}

// ---- 3. vox_is_type ----
template<typename T>
inline bool vox_is_type(const T& v, const String& target){
    using U = std::remove_cv_t<std::remove_reference_t<T>>;

    if (target == String("VoxObject")) {
        if constexpr (VoxIsVoxObject<U>::value) return true;
        else if constexpr (VoxHasIsType<U>::value) return v.vox_is_type(target);
        else return false;
    }

    if constexpr (VoxHasIsType<U>::value){
        return v.vox_is_type(target);         // ?
    } else if constexpr (VoxHasTypeName<U>::value){
        return v.vox_type_name() == target;   // 
    } else {
        return vox_typeof(v) == target;       //  + 
    }
}

// shared_ptr class objects are tested by their dynamic class type (virtual vox_is_type).
template<typename T>
inline bool vox_is_type(const std::shared_ptr<T>& v, const String& target){
    return v && vox_is_type(*v, target);
}

// ???: ?+ decay?/ 
template<typename T, typename U>
inline auto vox_coalesce(const std::optional<T>& opt, const U& fallback) {
    using R = std::decay_t<decltype(
        true ? std::declval<const T&>() : std::declval<const U&>())>;
    return opt.has_value() ? R(*opt) : R(fallback);
}

//  optional ?optional 
template<typename T, typename U>
inline auto vox_coalesce(const std::optional<T>& opt, const std::optional<U>& fallback) {
    return opt.has_value() ? opt : fallback;
}

// ?
template<typename T, typename U>
inline auto vox_coalesce(const T& left, const U& fallback) {
    return left;
}

// ============================================================
// Dict backend  _hash_ ?unordered_map?map
// ============================================================

template<typename K>
struct VoxHasher {
    size_t operator()(const K& k) const {
        return static_cast<size_t>(const_cast<K&>(k)._hash_());
    }
};
template<typename T>
struct VoxHasher<std::shared_ptr<T>> {
    size_t operator()(const std::shared_ptr<T>& k) const {
        if (!k) return 0;
        return static_cast<size_t>(const_cast<T&>(*k)._hash_());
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
// List<T>  ? Vox ?
// ============================================================
// ??T  element_type?shared_ptr?
template <typename T, typename = void>
struct vox_element_type { using type = void; };
template <typename T>
struct vox_element_type<T, std::void_t<typename T::element_type>> { using type = typename T::element_type; };

template<typename T> inline bool vox_truthy(const T& v);

template<typename T>
class List {
public:
    std::vector<T> _data;

    List() = default;
    List(std::initializer_list<T> il) : _data(il) {}

    void add(const T& v) { _data.push_back(v); }
    void add(T&& v)      { _data.push_back(std::move(v)); }

    // ??
    template <typename U>
    auto add(U&& v) -> std::enable_if_t<
        !std::is_same_v<std::decay_t<U>, T> &&
        std::is_base_of_v<typename vox_element_type<T>::type, std::decay_t<U>>
    >
    {
        // ?shared_ptr ?push_back
        _data.push_back(std::make_shared<std::decay_t<U>>(std::forward<U>(v)));
    }

    // ?
    void remove(int i)   { 
        if (i < 0) i += (int)_data.size(); // 
        if (i >= 0 && i < (int)_data.size()) {
            _data.erase(_data.begin() + i); 
        }
    }
    
    // 1? T ?int 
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

    // ??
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

    // ---- common sequence helpers ----
    void extend(const List<T>& other) {
        if (&other == this) {
            List<T> copy(other);
            _data.insert(_data.end(), copy._data.begin(), copy._data.end());
            return;
        }
        _data.insert(_data.end(), other._data.begin(), other._data.end());
    }

    template <typename Fn>
    bool any(Fn&& fn) const {
        for (const auto& item : _data)
            if (vox_truthy(fn(item))) return true;
        return false;
    }
    bool any() const {
        for (const auto& item : _data)
            if (vox_truthy(item)) return true;
        return false;
    }

    template <typename Fn>
    bool all(Fn&& fn) const {
        for (const auto& item : _data)
            if (!vox_truthy(fn(item))) return false;
        return true;
    }
    bool all() const {
        for (const auto& item : _data)
            if (!vox_truthy(item)) return false;
        return true;
    }

    template <typename Fn>
    void each(Fn&& fn) {
        for (std::size_t i = 0; i < _data.size(); ++i) {
            if constexpr (std::is_invocable_v<Fn&, std::size_t, T&>)
                fn(i, _data[i]);
            else
                fn(_data[i]);
        }
    }

    template <typename Fn>
    auto map(Fn&& fn) const
        -> List<std::decay_t<std::invoke_result_t<Fn&, const T&>>> {
        using R = std::decay_t<std::invoke_result_t<Fn&, const T&>>;
        List<R> out;
        out._data.reserve(_data.size());
        for (const auto& item : _data) out.add(fn(item));
        return out;
    }

    void swap(int i, int j) {
        int a = check_index(i);
        int b = check_index(j);
        if (a != b) std::swap(_data[a], _data[b]);
    }
    void swap(List<T>& other) {
        _data.swap(other._data);
    }

    T pop(int index = -1) {
        if (_data.empty()) {
            throw IndexOutException("IndexOutException", "pop from empty list");
        }
        int idx = check_index(index);
        T value = std::move(_data[idx]);
        _data.erase(_data.begin() + idx);
        return value;
    }

    auto begin()       { return _data.begin(); }
    auto end()         { return _data.end(); }
    auto begin() const { return _data.begin(); }
    auto end()   const { return _data.end(); }

    // ============================================================
    // ?join
    // ============================================================
    String join(const String& sep) const {
        std::string r;
        for (size_t i = 0; i < _data.size(); ++i) {
            if (i > 0) r += sep._data;
            r += vox_str(_data[i])._data;
        }
        return String(r);
    }

    // ----  ----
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

    String _string_() const { return toString(); }

    // ? List<Any> ?List<int> 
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

// ?
template <typename T>
decltype(auto) vox_deref(T&& val) { 
    return std::forward<T>(val); 
}

// ??
template <typename T>
T& vox_deref(std::shared_ptr<T>& val) { 
    return *val; 
}

// ??const ?
template <typename T>
T& vox_deref(std::shared_ptr<T>&& val) { 
    return *val; 
}

// Implicit constructor conversion for shared-owned Vox classes:
// `Class x = value;` uses make_shared<Class>(value), while an existing
// shared_ptr (or a pointer to a derived class) is passed through unchanged.
template<typename SP, typename V>
inline SP vox_adapt_new_value(V&& value) {
    using T = typename SP::element_type;
    using U = std::remove_cv_t<std::remove_reference_t<V>>;
    if constexpr (std::is_same_v<U, SP> || std::is_convertible_v<V, SP>) {
        return SP(std::forward<V>(value));
    } else if constexpr (std::is_constructible_v<T, V>) {
        return std::make_shared<T>(std::forward<V>(value));
    } else {
        return SP(std::forward<V>(value));
    }
}

// ============================================================
// FinalList<T>  ?  List
// ============================================================
template<typename T>
class FinalList : public List<T> {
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
    using _Iterator = typename List<T>::_Iterator;
    using List<T>::_begin_;
    using List<T>::join;

    // ? [] / at() ?
    //   add ?FinalList?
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

    String toString() const { return this->List<T>::toString(); }
    String _string_() const { return toString(); }
};

// ============================================================
// Dict<K,V>  ? Vox ?
// ============================================================
template<typename K, typename V>
class Dict {
public:
    VoxDictStorage<K, V> _data;   // ?

    Dict() = default;
    Dict(std::initializer_list<std::pair<const K, V>> il) : _data(il) {}

    void add(const K& k, const V& v) { _data[k] = v; }

    bool operator<(const Dict& o) const { return _data < o._data; }

    // ??List 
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
            String keyText = vox_str(k);
            String dictText = toString();
            if (dictText.size() > 240) dictText = dictText.substr(0, 240) + "...";
            throw IndexException("IndexException",
                "key not found in dict (key: '" + keyText + "', dict: " + dictText + ")");
        }
        return it->second; 
    }
    const V& operator[](const K& k) const { 
        auto it = _data.find(k);
        if (it == _data.end()) {
            String keyText = vox_str(k);
            String dictText = toString();
            if (dictText.size() > 240) dictText = dictText.substr(0, 240) + "...";
            throw IndexException("IndexException",
                "key not found in dict (key: '" + keyText + "', dict: " + dictText + ")");
        }
        return it->second; 
    }
    V& at(const K& k) { 
        auto it = _data.find(k);
        if (it == _data.end()) {
            String keyText = vox_str(k);
            String dictText = toString();
            if (dictText.size() > 240) dictText = dictText.substr(0, 240) + "...";
            throw IndexException("IndexException",
                "key not found in dict (key: '" + keyText + "', dict: " + dictText + ")");
        }
        return it->second; 
    }
    const V& at(const K& k) const { 
        auto it = _data.find(k);
        if (it == _data.end()) {
            String keyText = vox_str(k);
            String dictText = toString();
            if (dictText.size() > 240) dictText = dictText.substr(0, 240) + "...";
            throw IndexException("IndexException",
                "key not found in dict (key: '" + keyText + "', dict: " + dictText + ")");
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

    // ---- ?key?----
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

    String _string_() const { return toString(); }
};

// ============================================================
// FinalDict<K,V>  ?  Dict
// ============================================================
template<typename K, typename V>
class FinalDict : public Dict<K, V> {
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
    using _Iterator = typename Dict<K, V>::_Iterator;
    using Dict<K, V>::_begin_;

    // ? [] / at() ?
    //   add ?
    const V& operator[](const K& k) const { return this->Dict<K, V>::operator[](k); }
    const V& at(const K& k) const         { return this->Dict<K, V>::at(k); }
    auto begin() const { return this->Dict<K, V>::begin(); }
    auto end()   const { return this->Dict<K, V>::end(); }

    String toString() const { return this->Dict<K, V>::toString(); }
    String _string_() const { return toString(); }
};

// ---------- String::split  ----------
// ============================================================
// Set<T>  ? hash-backed set (vector fallback for non-hashable T)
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

// ? `["a", "b"].join(",")` 
template<typename T = String>
inline List<T> vox_list(std::initializer_list<T> il) {
    return List<T>(il);
}

// ---- ?+ if constexpr ?----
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
        // ??
        return !v.expired();
    } else if constexpr (VoxIsSharedPtr<U>::value) {
        if (!v) return false;
        using E = typename U::element_type;
        if constexpr (VoxHasBoolMagic<E>::value) {
            return const_cast<E&>(*v)._bool_();
        }
        return true;
    } else if constexpr (VoxHasEmpty<U>::value) {
        return !v.empty();                            // String / List / Dict
    } else if constexpr (VoxHasBoolMagic<U>::value) {
        return const_cast<U&>(v)._bool_();            // Vox  _bool_
    } else if constexpr (VoxHasBoolConversion<U>::value) {
        return static_cast<bool>(v);                  // ?std::function / shared_ptr / optional /  C++ ?
    } else {
        return true;                                  // 
    }
}

// ?with shared_ptr/unique_ptr ?
template<typename T>
decltype(auto) vox_with_object(T& v) {
    if constexpr (requires { v.operator->(); }) return *v;
    else return (v);
}

// ?optional<T> ?truthyngaged ?truthy
template<typename T>
inline bool vox_truthy(const std::optional<T>& o) {
    return o.has_value() && vox_truthy(*o);
}

// ============================================================
// _index_ / _call_ / _neg_ / _not_ ?SFINAE 
// ============================================================

// ----------  ?decltype(auto)?----------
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

// ? tuple ?
template<typename Tuple, std::size_t... Is>
auto vox_tuple_index_impl(Tuple&& tup, std::size_t idx, std::index_sequence<Is...>)
    -> decltype(std::get<0>(tup))
{
    using RefT = decltype(std::get<0>(tup));
    using BaseT = std::remove_reference_t<RefT>;
    BaseT* ptrs[] = { &std::get<Is>(tup)... };
    return *ptrs[idx];
}

// ? std::tuple 
template<typename Tuple, typename I>
auto vox_index_impl(char, Tuple&& tup, I&& idx)
    -> decltype(std::get<0>(tup))
{
    using TupleT = std::remove_reference_t<Tuple>;
    constexpr std::size_t N = std::tuple_size<TupleT>::value;
    return vox_tuple_index_impl(std::forward<Tuple>(tup), (std::size_t)idx, std::make_index_sequence<N>{});
}

template<typename T, typename I>
decltype(auto) vox_index(T&& obj, I&& idx) {         // ? decltype(auto)
    using U = std::remove_cv_t<std::remove_reference_t<T>>;
    if constexpr (VoxIsSharedPtr<U>::value) {
        if (!obj) throw NullReferenceException("NullReferenceException", "null reference: cannot index a null object");
        return vox_index(*obj, std::forward<I>(idx));
    } else {
        return vox_index_impl('0', std::forward<T>(obj), std::forward<I>(idx));
    }
}
template<typename T, typename I>
decltype(auto) vox_index(const std::shared_ptr<T>& obj, I&& idx) {
    if (!obj) throw NullReferenceException("NullReferenceException", "null reference: cannot index a null object");
    return vox_index(*obj, std::forward<I>(idx));
}
template<typename K, typename V, typename I>
inline V& vox_index_assign(Dict<K, V>& dict, I&& idx){
    return dict._data[static_cast<K>(std::forward<I>(idx))];
}

template<typename T, typename I>
decltype(auto) vox_index_assign(T&& obj, I&& idx){
    using U = std::remove_cv_t<std::remove_reference_t<T>>;
    if constexpr (VoxIsSharedPtr<U>::value) {
        if (!obj) throw NullReferenceException("NullReferenceException", "null reference: cannot assign through a null object");
        return vox_index_assign(*obj, std::forward<I>(idx));
    } else {
        return std::forward<T>(obj)[std::forward<I>(idx)];
    }
}
template<typename T, typename I>
decltype(auto) vox_index_assign(const std::shared_ptr<T>& obj, I&& idx) {
    if (!obj) throw NullReferenceException("NullReferenceException", "null reference: cannot assign through a null object");
    return vox_index_assign(*obj, std::forward<I>(idx));
}

// ---------- class _index_ getter/setter with a Vox-selected overload ----------
// The Vox type checker already picked the overload. Cast the arguments to
// that overload's C++ parameter types explicitly so C++ overload resolution
// cannot pick a different one (e.g. const char* -> bool instead of String).
template<typename P, typename T, typename I>
decltype(auto) vox_index_cast(T&& obj, I&& idx) {
    using U = std::remove_cv_t<std::remove_reference_t<T>>;
    if constexpr (VoxIsSharedPtr<U>::value) {
        if (!obj) throw NullReferenceException("NullReferenceException", "null reference: cannot index a null object");
        return vox_index_cast<P>(*obj, std::forward<I>(idx));
    } else {
        return const_cast<std::remove_reference_t<T>&>(obj)._index_(
            static_cast<P>(std::forward<I>(idx)));
    }
}
template<typename P, typename V, typename T, typename I, typename Val>
decltype(auto) vox_index_set(T&& obj, I&& idx, Val&& value) {
    using U = std::remove_cv_t<std::remove_reference_t<T>>;
    if constexpr (VoxIsSharedPtr<U>::value) {
        if (!obj) throw NullReferenceException("NullReferenceException", "null reference: cannot assign through a null object");
        return vox_index_set<P, V>(*obj, std::forward<I>(idx), std::forward<Val>(value));
    } else {
        return const_cast<std::remove_reference_t<T>&>(obj)._index_(
            static_cast<P>(std::forward<I>(idx)),
            static_cast<V>(std::forward<Val>(value)));
    }
}
template<typename P, typename V, typename T, typename I>
struct VoxIndexMagicAssign {
    T&& obj;
    I&& idx;
    template<typename Val>
    decltype(auto) operator=(Val&& value) {
        return vox_index_set<P, V>(std::forward<T>(obj), std::forward<I>(idx),
                                   std::forward<Val>(value));
    }
};
template<typename P, typename V, typename T, typename I>
auto vox_index_magic_assign(T&& obj, I&& idx)
    -> VoxIndexMagicAssign<P, V, T, I> {
    return VoxIndexMagicAssign<P, V, T, I>{std::forward<T>(obj), std::forward<I>(idx)};
}


// ----------  ----------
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
    using U = std::remove_cv_t<std::remove_reference_t<F>>;
    if constexpr (VoxIsSharedPtr<U>::value) {
        if (!fn) throw NullReferenceException("NullReferenceException", "null reference: cannot call a null object");
        return vox_invoke(*fn, std::forward<Args>(args)...);
    } else {
        return vox_invoke_impl(0, std::forward<F>(fn), std::forward<Args>(args)...);
    }
}

// ----------  ----------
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
    using U = std::remove_cv_t<std::remove_reference_t<T>>;
    if constexpr (VoxIsSharedPtr<U>::value) {
        if (!fn) throw NullReferenceException("NullReferenceException", "null reference: cannot call a null object");
        return vox_invoke(*fn, std::forward<Args>(args)...);
    } else {
        return vox_invoke_impl(0, fn, std::forward<Args>(args)...);
    }
}
template<typename T, typename... Args>
auto vox_invoke(const std::shared_ptr<T>& fn, Args&&... args)
    -> decltype(vox_invoke(*fn, std::forward<Args>(args)...)) {
    if (!fn) throw NullReferenceException("NullReferenceException", "null reference: cannot call a null object");
    return vox_invoke(*fn, std::forward<Args>(args)...);
}

// ---------- ?----------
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
    using U = std::remove_cv_t<std::remove_reference_t<T>>;
    if constexpr (VoxIsSharedPtr<U>::value) {
        if (!v) throw NullReferenceException("NullReferenceException", "null reference: cannot negate a null object");
        return vox_neg(*v);
    } else {
        return vox_neg_impl(0, v);
    }
}
template<typename T>
auto vox_neg(const std::shared_ptr<T>& v) -> decltype(vox_neg(*v)) {
    if (!v) throw NullReferenceException("NullReferenceException", "null reference: cannot negate a null object");
    return vox_neg(*v);
}

// ---------- ?----------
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
    using U = std::remove_cv_t<std::remove_reference_t<T>>;
    if constexpr (VoxIsSharedPtr<U>::value) {
        if (!v) throw NullReferenceException("NullReferenceException", "null reference: cannot apply '!' to a null object");
        return vox_not(*v);
    } else {
        return vox_not_impl(0, v);
    }
}
template<typename T>
auto vox_not(const std::shared_ptr<T>& v) -> decltype(vox_not(*v)) {
    if (!v) throw NullReferenceException("NullReferenceException", "null reference: cannot apply '!' to a null object");
    return vox_not(*v);
}

// ---- cast  ----
template<typename T>
int vox_cast_int(const T& v){
    using U = std::remove_cv_t<std::remove_reference_t<T>>;
    if constexpr (VoxIsSharedPtr<U>::value) {
        if (!v) return 0;
        return vox_cast_int(*v);
    } else if constexpr (VoxHasIntMagic<U>::value) {
        return const_cast<U&>(v)._int_();          // ??const ?
    } else if constexpr (std::is_same_v<U, String>) {
        return v.toInt();                          // ??TypeException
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
    if constexpr (VoxIsSharedPtr<U>::value) {
        return vox_truthy(v);
    } else if constexpr (VoxHasBoolMagic<U>::value) {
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
    if constexpr (VoxIsSharedPtr<U>::value) {
        if (!v) return '\0';
        return vox_cast_char(*v);
    } else if constexpr (VoxHasCharMagic<U>::value) {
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
    if constexpr (VoxIsSharedPtr<U>::value) {
        if (!v) return 0.0f;
        return vox_cast_float(*v);
    } else if constexpr (VoxHasFloatMagic<U>::value) {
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
    if constexpr (VoxIsSharedPtr<U>::value) {
        if (!v) return 0.0;
        return vox_cast_double(*v);
    } else if constexpr (VoxHasDoubleMagic<U>::value) {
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
// vox_str  ? 
// ============================================================
inline String vox_str(const String& s) { return s; }
inline String vox_str(const char* s)   { return String(s); }
inline String vox_str(char c)          { return String(c); }

//  traceback har  '\0' ?
inline std::string vox_local_repr(char c) {
    switch (c) {
        case '\0': return "'\\0'";
        case '\n': return "'\\n'";
        case '\r': return "'\\r'";
        case '\t': return "'\\t'";
        case '\'': return "'\\''";
        case '\\': return "'\\\\'";
        default: break;
    }
    if ((unsigned char)c < 32 || (unsigned char)c == 127) {
        char buf[16];
        std::snprintf(buf, sizeof(buf), "'\\x%02X'", (unsigned char)c);
        return std::string(buf);
    }
    return std::string("'") + c + "'";
}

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

// ---- ?vox_str ?vox_typeof ----
template<typename T>
inline String vox_str(const std::shared_ptr<T>& v) {
    if (!v) return String("null");
    return vox_str(*v); // 
}

template<typename T>
inline String vox_typeof(const std::shared_ptr<T>& v) {
    if (!v) return String("null");
    return vox_typeof(*v);
}

// ?
inline String vox_str(int v)                { return String(std::to_string(v)); }
inline String vox_str(long v)               { return String(std::to_string(v)); }
inline String vox_str(long long v)          { return String(std::to_string(v)); }
inline String vox_str(unsigned int v)       { return String(std::to_string(v)); }
inline String vox_str(unsigned long v)      { return String(std::to_string(v)); }
inline String vox_str(unsigned long long v) { return String(std::to_string(v)); }

// ============================================================
// vox_str  1?  ?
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
        // ??"?+ "
        String typeName = vox_typeof(v);
        
        // 
        char addrBuf[32];
        snprintf(addrBuf, sizeof(addrBuf), "%p", (const void*)&v);
        
        if (typeName == "unknown" || typeName == "null") {
            return String("<Vox object at " + std::string(addrBuf) + ">");
        }
        return String("<" + typeName + " object at " + std::string(addrBuf) + ">");
    }
}

// ============================================================
// vox_str  ? 
// ============================================================
// ?List<T> / FinalList<T> ?vox_str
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

// ?Dict<K, V> / FinalDict<K, V> ?vox_str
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
    for (auto it = dict.begin(); it != dict.end(); ++it){
        if (!first) r += ", ";
        first = false;
        r += vox_str(it->first) + ": " + vox_str(it->second);
    }
    r += "}";
    return r;
}

// ??
inline std::string vox_escape_for_print(const std::string& s) {
    std::string r;
    for (char c : s) {
        if (c == '"') r += "\\\"";
        else r += c;
    }
    return r;
}

// ? List 
template<typename T>
inline std::string vox_tuple_elem_str(const T& v) {
    return vox_str(v).raw();
}

// ?std::tuple ?[]  List 
template<typename Tuple, std::size_t... Is>
inline std::string vox_tuple_to_str(const Tuple& t, std::index_sequence<Is...>) {
    std::string r = "[";
    ((r += (Is == 0 ? "" : ", ") + vox_tuple_elem_str(std::get<Is>(t))), ...);
    r += "]";
    return r;
}

// ??std::tuple  vox_str
template<typename... Args>
inline String vox_str(const std::tuple<Args...>& t) {
    return String(vox_tuple_to_str(t, std::index_sequence_for<Args...>{}));
}

// ? tuple 
template<typename... Args>
inline int vox_tuple_size(const std::tuple<Args...>&) {
    return sizeof...(Args);
}

// ??std::tuple  ListType (?vox::List<int>)
template<typename ListType, typename TupleType>
inline ListType vox_cast_tuple_to_list(const TupleType& t) {
    ListType res;
    std::apply([&](auto&&... args) { (res.add(args), ...); }, t);
    return res;
}

// ============================================================
// String + ?_string_() ?
// ============================================================
// ---- _list_ / _finalList_ / _dict_ / _finalDict_ ----
template<typename T, typename = void>
struct VoxHasListMagic : std::false_type {};
template<typename T>
struct VoxHasListMagic<T, std::void_t<decltype(std::declval<T&>()._list_())>>
    : std::true_type {};

template<typename T, typename = void>
struct VoxHasFinalListMagic : std::false_type {};
template<typename T>
struct VoxHasFinalListMagic<T, std::void_t<decltype(std::declval<T&>()._finalList_())>>
    : std::true_type {};

template<typename T, typename = void>
struct VoxHasDictMagic : std::false_type {};
template<typename T>
struct VoxHasDictMagic<T, std::void_t<decltype(std::declval<T&>()._dict_())>>
    : std::true_type {};

template<typename T, typename = void>
struct VoxHasFinalDictMagic : std::false_type {};
template<typename T>
struct VoxHasFinalDictMagic<T, std::void_t<decltype(std::declval<T&>()._finalDict_())>>
    : std::true_type {};

template<typename Container, typename T>
inline Container vox_cast_list(const T& v) {
    using U = std::remove_cv_t<std::remove_reference_t<T>>;
    if constexpr (VoxIsSharedPtr<U>::value) {
        if (!v) return Container{};
        return vox_cast_list<Container>(*v);
    } else if constexpr (VoxHasListMagic<U>::value) return Container(v._list_());
    else return Container(v);
}

template<typename Container, typename T>
inline Container vox_cast_final_list(const T& v) {
    using U = std::remove_cv_t<std::remove_reference_t<T>>;
    if constexpr (VoxIsSharedPtr<U>::value) {
        if (!v) return Container{};
        return vox_cast_final_list<Container>(*v);
    } else if constexpr (VoxHasFinalListMagic<U>::value) return Container(v._finalList_());
    else return Container(v);
}

template<typename Container, typename T>
inline Container vox_cast_dict(const T& v) {
    using U = std::remove_cv_t<std::remove_reference_t<T>>;
    if constexpr (VoxIsSharedPtr<U>::value) {
        if (!v) return Container{};
        return vox_cast_dict<Container>(*v);
    } else if constexpr (VoxHasDictMagic<U>::value) return Container(v._dict_());
    else return Container(v);
}

template<typename Container, typename T>
inline Container vox_cast_final_dict(const T& v) {
    using U = std::remove_cv_t<std::remove_reference_t<T>>;
    if constexpr (VoxIsSharedPtr<U>::value) {
        if (!v) return Container{};
        return vox_cast_final_dict<Container>(*v);
    } else if constexpr (VoxHasFinalDictMagic<U>::value) return Container(v._finalDict_());
    else return Container(v);
}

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
// vox::Any ?Python dynamic / C# dynamic?
// ============================================================

enum class AnyNumKind : uint8_t {
    None,    // ?
    Int,     // bool/char/int64/uint64 
    Float,   // float / double
};

// ?U  ==
template<typename U, typename = void>
struct VoxHasEquals : std::false_type {};
template<typename U>
struct VoxHasEquals<U, std::void_t<decltype(
    std::declval<const U&>() == std::declval<const U&>())>>
    : std::true_type {};

// ??std::function<R(Args...)>
template<typename T>
struct IsStdFunction : std::false_type {};

template<typename R, typename... Args>
struct IsStdFunction<std::function<R(Args...)>> : std::true_type {};

// ? operator()
template<typename T, typename = void>
struct VoxHasOperatorCall : std::false_type {};

template<typename T>
struct VoxHasOperatorCall<T, std::void_t<decltype(&T::operator())>>
    : std::true_type {};

// ? lambda /  +  tuple?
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
    bool _is_vox_object = false;

    // ?1?
    AnyNumKind _numKind  = AnyNumKind::None;
    double     _numValue = 0;

    String (*_to_str)   (const void*) = nullptr;
    String (*_type_name)(const void*) = nullptr;
    String (*_tag_full) (const void*) = nullptr;
    bool   (*_to_bool)  (const void*) = nullptr;
    bool   (*_equals)   (const void*, const void*) = nullptr;
    bool   (*_has_attr) (const void*, const String&) = nullptr;
    bool   (*_is_type)  (const void*, const String&) = nullptr;
    bool   (*_reflect_read) (const void*, const String&, Any&) = nullptr;
    bool   (*_reflect_write)(void*, const String&, const Any&) = nullptr;
    bool   (*_reflect_call) (const void*, const String&, const std::vector<Any>&, Any&) = nullptr;

    // ? vector<Any> 
    std::function<Any(const std::vector<Any>&)> _caller;

    template<typename... Args>
    Any _call_(Args&&... args) const {
        if (!_caller) {
            throw TypeException("TypeException",
                "value of type '" + typeName().raw() + "' is not callable");
        }
        std::vector<Any> vec = { Any(std::forward<Args>(args))... };
        return _caller(vec);
    }

    Any() = default;
    Any(std::nullptr_t) {}

    // C  vox::String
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
        _is_vox_object = VoxIsVoxObject<U>::value;

        // ??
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
            _type_name = [](const void* p) -> String {
                return vox_typeof(*static_cast<const U*>(p));
            };
        } else {
            // ?lambda / 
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
        if constexpr (VoxHasReflectHas<U>::value) {
            _has_attr = [](const void* p, const String& name) -> bool {
                return static_cast<const U*>(p)->vox_reflect_has(name.raw());
            };
        } else if constexpr (VoxIsSharedPtr<U>::value) {
            using E = typename U::element_type;
            if constexpr (VoxHasReflectHas<E>::value) {
                _has_attr = [](const void* p, const String& name) -> bool {
                    const U& ptr = *static_cast<const U*>(p);
                    return ptr && ptr->vox_reflect_has(name.raw());
                };
            }
        }
        if constexpr (VoxHasIsType<U>::value) {
            _is_type = [](const void* p, const String& name) -> bool {
                return static_cast<const U*>(p)->vox_is_type(name);
            };
        } else if constexpr (VoxIsSharedPtr<U>::value) {
            using E = typename U::element_type;
            if constexpr (VoxHasIsType<E>::value) {
                _is_type = [](const void* p, const String& name) -> bool {
                    const U& ptr = *static_cast<const U*>(p);
                    return ptr && ptr->vox_is_type(name);
                };
            }
        }
        if constexpr (VoxHasReflectOps<U>::value) {
            _reflect_read = [](const void* p, const String& name, Any& out) -> bool {
                return static_cast<const U*>(p)->vox_reflect_read(name.raw(), out);
            };
            _reflect_write = [](void* p, const String& name, const Any& value) -> bool {
                return static_cast<U*>(p)->vox_reflect_write(name.raw(), value);
            };
            _reflect_call = [](const void* p, const String& name,
                               const std::vector<Any>& args, Any& out) -> bool {
                return static_cast<const U*>(p)->vox_reflect_call(name.raw(), args, out);
            };
        } else if constexpr (VoxIsSharedPtr<U>::value) {
            using E = typename U::element_type;
            if constexpr (VoxHasReflectOps<E>::value) {
                _reflect_read = [](const void* p, const String& name, Any& out) -> bool {
                    const U& ptr = *static_cast<const U*>(p);
                    return ptr && ptr->vox_reflect_read(name.raw(), out);
                };
                _reflect_write = [](void* p, const String& name, const Any& value) -> bool {
                    U& ptr = *static_cast<U*>(p);
                    return ptr && ptr->vox_reflect_write(name.raw(), value);
                };
                _reflect_call = [](const void* p, const String& name,
                                   const std::vector<Any>& args, Any& out) -> bool {
                    const U& ptr = *static_cast<const U*>(p);
                    return ptr && ptr->vox_reflect_call(name.raw(), args, out);
                };
            }
        }
        if constexpr (VoxHasEquals<U>::value) {
            _equals = [](const void* a, const void* b) -> bool {
                return *static_cast<const U*>(a) == *static_cast<const U*>(b);
            };
        }
        // ??callableambda / std::function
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
        // ?std::function<R(Args...)> ?Any ?
        if constexpr (IsStdFunction<U>::value) {
            _caller = makeCallerFromStdFn<U>(_ptr.get());
        }
        // ? lambda /  operator() ?
        if constexpr (VoxHasOperatorCall<U>::value) {
            using Traits = VoxFunctionTraits<U>;
            using R = typename Traits::return_type;
            using ArgsTuple = typename Traits::args_tuple;
            _caller = makeLambdaCaller<R>(static_cast<const U*>(_ptr.get()),
                                          (ArgsTuple*)nullptr);
        }
        // Vox classes boxed in any keep their `_call_` protocol: dispatch the
        // dynamic argument vector through the generated public reflection
        // dispatcher (which checks overloads and casts Any arguments).
        if constexpr (VoxHasReflectOps<U>::value) {
            if (rawPtr->vox_reflect_has("_call_")) {
                _caller = [rawPtr](const std::vector<Any>& args) -> Any {
                    Any out;
                    return rawPtr->vox_reflect_call("_call_", args, out) ? out : Any{};
                };
            }
        } else if constexpr (VoxIsSharedPtr<U>::value) {
            using E = typename U::element_type;
            if constexpr (VoxHasReflectOps<E>::value) {
                if (rawPtr && *rawPtr && (*rawPtr)->vox_reflect_has("_call_")) {
                    _caller = [rawPtr](const std::vector<Any>& args) -> Any {
                        const auto& ptr = *rawPtr;
                        Any out;
                        if (ptr && ptr->vox_reflect_call("_call_", args, out)) return out;
                        return Any{};
                    };
                }
            }
        }

        // ? C ?void(*)()nt(*)(int)
        if constexpr (std::is_pointer_v<U> && std::is_function_v<std::remove_pointer_t<U>>) {
            _caller = makeCallerForFnPtr(*static_cast<U*>(_ptr.get()));
        }
    }

    // ----  ----
    bool isNull() const { return _ptr == nullptr; }
    bool truthy() const { return _ptr ? _to_bool(_ptr.get()) : false; }
    String toString() const {
        return _ptr ? _to_str(_ptr.get()) : String("null");
    }
    String typeName() const {
        return _ptr ? _type_name(_ptr.get()) : String("null");
    }
    bool hasAttr(const String& name) const {
        return _ptr && _has_attr ? _has_attr(_ptr.get(), name) : false;
    }
    bool isType(const String& name) const {
        if (!_ptr) return false;
        if (_is_type) return _is_type(_ptr.get(), name);
        if (name == String("VoxObject")) return _is_vox_object;
        return typeName() == name;
    }

    // ---- dynamic reflection on classes ----
    Any read(const String& name) const {
        Any out;
        if (_ptr && _reflect_read) _reflect_read(_ptr.get(), name, out);
        return out;
    }
    bool write(const String& name, const Any& value) {
        return _ptr && _reflect_write && _reflect_write(_ptr.get(), name, value);
    }
    template<typename... Args>
    Any call(const String& name, Args&&... args) const {
        Any out;
        if (!_ptr || !_reflect_call) return out;
        std::vector<Any> vals{ Any(std::forward<Args>(args))... };
        _reflect_call(_ptr.get(), name, vals, out);
        return out;
    }
    bool destroy() {
        if (!_ptr) return false;
        *this = Any();
        return true;
    }

    // ---- ?----
    template<typename T>
    bool is() const {
        return _type && *_type == typeid(std::decay_t<T>);
    }

    // ---- ?nullptr ----
    template<typename T>
    T* try_cast() const {
        using U = std::decay_t<T>;
        if (!_ptr || !_type || *_type != typeid(U)) return nullptr;
        return static_cast<U*>(_ptr.get());
    }

    // ============================================================
    // ?std::function  Any 
    // ============================================================

    // Any ? T T{}?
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
            //  / ?
            if (auto p = a.try_cast<U>()) return *p;
            if constexpr (std::is_default_constructible_v<U>) {
                return U{};
            } else if constexpr (std::is_constructible_v<U, NoInit>) {
                return U(NoInit{});
            } else {
                throw Exception("TypeException", "cannot convert any to target type");
            }
        }
    }

    // ?castAnyTo<Args> ?args[Is]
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

    // ?std::function<R(Args...)>  _caller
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
    // ? lambda / 
    //    VoxFunctionTraits castAnyTo<Arg>(args[i])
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

    // ??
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

    //  void* ?std::function 
    template<typename U>
    static std::function<Any(const std::vector<Any>&)> makeCallerFromStdFn(void* rawPtr) {
        return makeCallerForStdFn(static_cast<U*>(rawPtr));
    }

    // ----  ----
    bool operator==(const Any& o) const {
        if (isNull() && o.isNull()) return true;
        if (isNull() != o.isNull()) return false;
        if (_type != o._type)       return false;
        return _equals ? _equals(_ptr.get(), o._ptr.get()) : false;
    }

    // ============================================================
    // ? Any  List ?String 
    // ============================================================
    // ??Any  Key?
    Any _index_(const Any& idx) const {
        // 1.  List 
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
        // 2.  Dict 
        else if (auto p = try_cast<Dict<Any, Any>>()) {
            if (p->contains(idx)) return p->at(idx);
        }
        else if (auto p = try_cast<Dict<String, Any>>()) {
            if (auto k = idx.try_cast<String>()) {
                if (p->contains(*k)) return p->at(*k);
            }
        }
        // 3.  String 
        else if (auto p = try_cast<String>()) {
            if (auto i = idx.try_cast<int>()) {
                if (*i >= 0 && *i < p->charCount()) return Any(p->charAt(*i));
            }
        }
        return Any{}; // ?null
    }

    // ?get 
    // ? get? 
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

    // ? get? ?Any{} 
    Any get(const Any& key) const {
        return get(key, Any{});
    }

    // ============================================================
    // ?List / Dict ?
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
        // ??String ?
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
        //  List<Any> 
        if (auto p = try_cast<List<Any>>()) { p->add(v); }
    }

    void add(const Any& k, const Any& v) {
        //  Dict<Any, Any> 
        if (auto p = try_cast<Dict<Any, Any>>()) { p->add(k, v); }
    }

    // ============================================================
    // ?String 
    //   Any  String ?
    // ============================================================
    
    // ============================================================
    // ? /  / codeAt / format / joinny ?String/List ?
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
        // Any  List<T>?T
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
        if (auto p = try_cast<Dict<Any, Any>>())      return p->size(); // ??
        if (auto p = try_cast<Dict<String, Any>>())   return p->size(); // ??
        return 0;
    }
    bool empty() const {
        if (auto s = try_cast<String>()) return s->empty();
        return true;
    }

    // ----  ----
    Any arith(const Any& o, char op) const {
        // ?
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

    // ? std::map<Any, Any>ict ?K ?Any 
    bool operator<(const Any& o) const {
        //  + 
        if (_type != o._type) {
            String tn1 = typeName();
            String tn2 = o.typeName();
            if (tn1 != tn2) return tn1 < tn2;
            return reinterpret_cast<uintptr_t>(_type)
                 < reinterpret_cast<uintptr_t>(o._type);
        }
        // ???toString 
        return toString() < o.toString();
    }
};

// `anyVar.value` is the same boxed value (read/write alias of the Any object).
// The LHS MemberAccessNode is lowered to this helper by the compiler.
inline Any& vox_any_value(Any& a) { return a; }
inline const Any& vox_any_value(const Any& a) { return a; }

// Runtime isHasAttr dispatch for concrete class values, shared_ptr class objects,
// optionals and type-erased `any` values.
template<typename T>
inline bool vox_has_attr_value(const T& obj, const String& name) {
    using U = std::remove_cv_t<std::remove_reference_t<T>>;
    if constexpr (std::is_same_v<U, Any>) {
        return obj.hasAttr(name);
    } else if constexpr (VoxIsSharedPtr<U>::value) {
        using E = typename U::element_type;
        if constexpr (VoxHasReflectHas<E>::value) {
            return obj && obj->vox_reflect_has(name.raw());
        }
        return false;
    } else if constexpr (VoxIsOptional<U>::value) {
        return obj.has_value() && vox_has_attr_value(*obj, name);
    } else if constexpr (VoxHasReflectHas<U>::value) {
        return obj.vox_reflect_has(name.raw());
    }
    return false;
}

// ---- runtime class factory registry (used by newAny / Any creation) ----
using VoxAnyFactory = Any (*)(const List<Any>&, bool&);
inline std::unordered_map<std::string, VoxAnyFactory>& vox_any_factory_map() {
    static std::unordered_map<std::string, VoxAnyFactory> factories;
    return factories;
}
inline bool vox_register_any_factory(const std::string& name, VoxAnyFactory factory) {
    vox_any_factory_map()[name] = factory;
    return true;
}
inline Any vox_any_new_impl(String className, List<Any> args) {
    auto& factories = vox_any_factory_map();
    auto it = factories.find(className.raw());
    if (it == factories.end()) return Any{};
    bool ok = false;
    Any result = it->second(args, ok);
    return ok ? result : Any{};
}

// Runtime argument check for dynamic reflection calls: avoids silently passing
// a default-constructed value when Any holds an incompatible type.
template<typename T>
inline bool vox_any_can_cast(const Any& a) {
    using U = std::remove_cv_t<std::remove_reference_t<T>>;
    if constexpr (std::is_same_v<U, Any>) return true;
    if constexpr (std::is_same_v<U, String>) return a._ptr && a.try_cast<String>() != nullptr;
    if constexpr (std::is_arithmetic_v<U>) {
        if (a._numKind != AnyNumKind::None) return true;
        return a._ptr && a.try_cast<U>() != nullptr;
    }
    return a._ptr && a.try_cast<U>() != nullptr;
}

// ? Any ?
template<typename T>
inline T vox_from_any(const Any& a) {
    return Any::castAnyTo<T>(a);
}

// Guard used by the compiler when an `any` lvalue is passed to a concrete
// `ref T` parameter: the call works on a T temporary, then this destructor
// stores the updated value back into the original Any.
template<typename T>
struct VoxAnyRefGuard {
    T& value;
    Any& target;
    ~VoxAnyRefGuard() { target = Any(value); }
};

// ============================================================
//  Any ?Any ?==?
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

// ----  ----
inline String vox_str(const Any& a)     { return a.toString(); }

template <typename T>
inline std::string vox_local_repr(const T& v) {
    return vox::vox_str(v).raw();
}

inline String vox_typeof(const Any& a)  { return a.typeName(); }
inline bool   vox_is_type(const Any& a, const String& t) { return a.isType(t); }
inline bool   vox_truthy(const Any& a)  { return a.truthy(); }
inline bool   vox_is_null(const Any& a) { return a.isNull(); }

// ---- ?Any ?----
inline int vox_cast_int(const Any& a) {
    if (auto p = a.try_cast<int>())        return *p;
    if (auto p = a.try_cast<long long>())  return (int)*p;
    if (auto p = a.try_cast<double>())     return (int)*p;
    if (auto p = a.try_cast<float>())      return (int)*p;
    if (auto p = a.try_cast<bool>())       return *p ? 1 : 0;
    if (auto p = a.try_cast<String>())     return p->toInt();
    return 0;
}

// ???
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

// ??
template<typename T>
inline int64_t vox_cast_int64(const T& v) {
    using U = std::remove_cv_t<std::remove_reference_t<T>>;
    if constexpr (VoxIsSharedPtr<U>::value) {
        if (!v) return 0;
        return vox_cast_int64(*v);
    } else if constexpr (VoxHasIntMagic<U>::value) {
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

// ??T 
template <class T, class = void> struct vox_has_ne : std::false_type {};
template <class T>
struct vox_has_ne<T, std::void_t<decltype(
    std::declval<const T&>() != std::declval<const T&>())>> : std::true_type {};

// ============================================================
// ?Reactive<T> ??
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

    // ?
    Reactive& operator=(const T& newValue) {
        if constexpr (vox_has_ne<T>::value) {
            if (_value == newValue) return *this;     // ???
        } else {
            //  != 
        }
        _value = newValue;
        // ?removeChange / clearChange 
        auto snapshot = _listeners;
        for (auto& listener : snapshot) {
            listener.fn(_value);
        }
        return *this;
    }

    operator T() const { return _value; }

    //  removeChange ?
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

    // ?
    void removeChange(int id) {
        for (auto it = _listeners.begin(); it != _listeners.end(); ++it) {
            if (it->id == id) {
                _listeners.erase(it);
                return;
            }
        }
    }

    // onChange ?
    void offChange(int id) { removeChange(id); }

    // ?
    void clearChange() { _listeners.clear(); }
};

// ---- Any  ----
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


// 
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
// ?/ null 
// ============================================================

// ---- null  ----

// ============================================================
// VoxPoint<T> — low-level pointer type (mapped from Vox VoxPoint<T>)
// ============================================================
// A direct, non-owning pointer: no heap allocation and no reference counting.
// The pointed-to object must outlive the VoxPoint. VoxPointer arithmetic is in T elements.
template<typename T>
class VoxPoint {
public:
    T* _ptr = nullptr;
    T* _base = nullptr;
    std::size_t _count = 0;
    bool _bounded = false;

    VoxPoint() noexcept = default;
    VoxPoint(std::nullptr_t) noexcept : _ptr(nullptr) {}
    explicit VoxPoint(T* p) noexcept : _ptr(p) {}
    VoxPoint(T* p, T* base, std::size_t count) noexcept
        : _ptr(p), _base(base), _count(count), _bounded(true) {}

    void _check_nonnull(const char* op) const {
        if (!_ptr) {
            throw NullReferenceException(
                "NullReferenceException",
                std::string("null pointer: cannot ") + op + " through a null Point");
        }
    }
    void _advance_offset(std::ptrdiff_t delta, const char* op) {
        _check_nonnull(op);
        if (_bounded) {
            std::ptrdiff_t cur = _ptr - _base;
            std::ptrdiff_t size = static_cast<std::ptrdiff_t>(_count);
            if (delta < -cur || delta > size - cur) {
                throw IndexOutException(
                    "IndexOutException",
                    std::string("pointer out of range: offset ")
                    + std::to_string((long long)delta) + " element(s) (range size "
                    + std::to_string((long long)_count) + ")");
            }
        }
        _ptr += delta;
    }
    void _check_dereference() const {
        _check_nonnull("dereference");
        if (_bounded && (_ptr < _base || _ptr >= _base + _count)) {
            throw IndexOutException(
                "IndexOutException",
                "pointer out of range: cannot dereference a one-past-the-end pointer");
        }
    }

    T get() const {
        _check_dereference();
        return *_ptr;
    }
    void set(const T& value) {
        _check_dereference();
        *_ptr = value;
    }
    int64_t getAddress() const noexcept { return (int64_t)(uintptr_t)_ptr; }
    bool isNull() const noexcept { return _ptr == nullptr; }
    bool _bool_() const noexcept { return _ptr != nullptr; }

    String _string_() const {
        char buf[32];
        snprintf(buf, sizeof(buf), "0x%llx", (unsigned long long)(uintptr_t)_ptr);
        return String(buf);
    }

    template<typename I, typename = std::enable_if_t<std::is_integral_v<I>>>
    T& operator[](I i) const {
        _check_nonnull("index");
        std::ptrdiff_t idx = static_cast<std::ptrdiff_t>(i);
        if (_bounded) {
            std::ptrdiff_t cur = _ptr - _base;
            std::ptrdiff_t size = static_cast<std::ptrdiff_t>(_count);
            if (idx < -cur || idx >= size - cur) {
                throw IndexOutException(
                    "IndexOutException",
                    std::string("pointer index out of range: index ") + std::to_string((long long)i)
                    + " (range size " + std::to_string((long long)_count) + ")");
            }
        }
        return _ptr[idx];
    }

    template<typename I, typename = std::enable_if_t<std::is_integral_v<I>>>
    VoxPoint& operator+=(I n) { _advance_offset(static_cast<std::ptrdiff_t>(n), "add"); return *this; }
    template<typename I, typename = std::enable_if_t<std::is_integral_v<I>>>
    VoxPoint& operator-=(I n) { _advance_offset(-static_cast<std::ptrdiff_t>(n), "subtract"); return *this; }

    VoxPoint& operator++() { _advance_offset(1, "increment"); return *this; }
    VoxPoint operator++(int) { VoxPoint old = *this; _advance_offset(1, "increment"); return old; }
    VoxPoint& operator--() { _advance_offset(-1, "decrement"); return *this; }
    VoxPoint operator--(int) { VoxPoint old = *this; _advance_offset(-1, "decrement"); return old; }
};

template<typename T, typename I, typename = std::enable_if_t<std::is_integral_v<I>>>
inline VoxPoint<T> operator+(VoxPoint<T> p, I n) {
    p._advance_offset(static_cast<std::ptrdiff_t>(n), "add");
    return p;
}
template<typename T, typename I, typename = std::enable_if_t<std::is_integral_v<I>>>
inline VoxPoint<T> operator+(I n, VoxPoint<T> p) {
    p._advance_offset(static_cast<std::ptrdiff_t>(n), "add");
    return p;
}
template<typename T, typename I, typename = std::enable_if_t<std::is_integral_v<I>>>
inline VoxPoint<T> operator-(VoxPoint<T> p, I n) {
    p._advance_offset(-static_cast<std::ptrdiff_t>(n), "subtract");
    return p;
}
template<typename T>
inline int64_t operator-(VoxPoint<T> a, VoxPoint<T> b) {
    if (!a._ptr || !b._ptr) {
        throw NullReferenceException("NullReferenceException",
            "null pointer: cannot subtract a null Point");
    }
    if (a._bounded && b._bounded && a._base != b._base) {
        throw ValueException("ValueException",
            "cannot subtract pointers into different ranges");
    }
    return (int64_t)(a._ptr - b._ptr);
}
template<typename T>
inline bool operator==(VoxPoint<T> a, VoxPoint<T> b) noexcept { return a._ptr == b._ptr; }
template<typename T>
inline bool operator!=(VoxPoint<T> a, VoxPoint<T> b) noexcept { return a._ptr != b._ptr; }
template<typename T>
inline bool operator<(VoxPoint<T> a, VoxPoint<T> b) noexcept { return a._ptr < b._ptr; }
template<typename T>
inline bool operator<=(VoxPoint<T> a, VoxPoint<T> b) noexcept { return a._ptr <= b._ptr; }
template<typename T>
inline bool operator>(VoxPoint<T> a, VoxPoint<T> b) noexcept { return a._ptr > b._ptr; }
template<typename T>
inline bool operator>=(VoxPoint<T> a, VoxPoint<T> b) noexcept { return a._ptr >= b._ptr; }
template<typename T>
inline bool operator==(VoxPoint<T> p, std::nullptr_t) noexcept { return p._ptr == nullptr; }
template<typename T>
inline bool operator==(std::nullptr_t, VoxPoint<T> p) noexcept { return p._ptr == nullptr; }
template<typename T>
inline bool operator!=(VoxPoint<T> p, std::nullptr_t) noexcept { return p._ptr != nullptr; }
template<typename T>
inline bool operator!=(std::nullptr_t, VoxPoint<T> p) noexcept { return p._ptr != nullptr; }
template<typename T>
inline bool vox_is_null(const VoxPoint<T>& p) noexcept { return p._ptr == nullptr; }
template<typename T>
inline VoxPoint<T> make_point(T& value) noexcept {
    return VoxPoint<T>(&value, &value, 1);
}
template<typename T, typename I, typename = std::enable_if_t<std::is_integral_v<I>>>
inline VoxPoint<T> make_point_index(List<T>& list, I idx) {
    std::ptrdiff_t i = static_cast<std::ptrdiff_t>(idx);
    if (i < 0) i += static_cast<std::ptrdiff_t>(list.size());
    if (i < 0 || i >= static_cast<std::ptrdiff_t>(list.size())) {
        throw IndexOutException("IndexOutException",
            "list index out of range: " + std::to_string((long long)idx));
    }
    return VoxPoint<T>(&list._data[static_cast<std::size_t>(i)],
                       list._data.data(), list._data.size());
}

template<typename T>
inline bool vox_is_null(const T& v) {
    using U = std::remove_cv_t<std::remove_reference_t<T>>;

    if constexpr (std::is_same_v<U, std::nullptr_t>) {
        return true;
    } else if constexpr (std::is_pointer_v<U>) {
        return v == nullptr;
    } 
    // ??
    else if constexpr (VoxIsWeakPtr<U>::value) {
        return v.expired();
    } else if constexpr (VoxIsSharedPtr<U>::value) {
        return v == nullptr;
    } else if constexpr (VoxIsOptional<U>::value) {     // ?
        return !v.has_value();
    } else {
        return false;
    }
}

// ---- ?----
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
        return a / b;   //  operator/
    }
}

// IEEE 754  inf/nan?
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
        if constexpr (std::is_floating_point_v<R>) {
            return std::fmod(ra, rb);
        } else {
            return ra % rb;
        }
    } else {
        return a % b;   //  operator%
    }
}

// ============================================================
// ?in ?
// ============================================================

// 1. "a" in "abc"
inline bool vox_in(const String& needle, const String& haystack) {
    return haystack.contains(needle);
}
inline bool vox_in(const char* needle, const String& haystack) {
    return haystack.contains(String(needle));
}

// 2. T in List<T>
template<typename T>
bool vox_in(const T& item, const List<T>& list) {
    return list.contains(item);
}

// 3.  KeyK in Dict<K,V>
template<typename K, typename V>
bool vox_in(const K& key, const Dict<K, V>& dict) {
    return dict.contains(key);
}

// 4. ?any ?contains ?
template<typename T, typename C>
auto vox_in(const T& item, const C& container) -> decltype(container.contains(item)) {
    return container.contains(item);
}

// Opt-in base class for user-defined classes:
//   class MyClass(VoxObject) { ... }
// Built-in value types satisfy `is VoxObject` through VoxIsVoxObject, while
// ordinary user classes only satisfy it when they explicitly inherit this
// base. Derived classes inherit the result through their generated
// vox_is_type() base-class chain.
class VoxObject {
public:
    VoxObject() = default;
    VoxObject(NoInit) {}
    virtual ~VoxObject() = default;
    virtual String vox_type_name() const { return String("VoxObject"); }
    virtual bool vox_is_type(const String& t) const { return t == "VoxObject"; }
    virtual bool vox_reflect_has(const std::string&) const { return false; }
    virtual bool vox_reflect_read(const std::string&, Any&) const { return false; }
    virtual bool vox_reflect_write(const std::string&, const Any&) const { return false; }
    virtual bool vox_reflect_call(const std::string&, const std::vector<Any>&, Any&) const { return false; }
};

} // namespace vox

using vox::VoxObject;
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
// ??/ xtern ?
// ============================================================

#ifdef _WIN32
#else
#include <unistd.h>
#ifdef __APPLE__
#include <mach-o/dyld.h>
#endif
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
// ?
// ============================================================
inline std::string& vox_main_source_path() {
    static std::string s;
    // ? DLL ?app DLL ?inline static?
    //    Image/Font  DLL ?
    if (s.empty()) {
        const char* e = std::getenv("VOX_MAIN_SOURCE");
        if (e && *e) s = e;
    }
    return s;
}

inline void vox_set_main_source(const std::string& p) {
    vox_main_source_path() = p;
#if defined(_WIN32)
    _putenv_s("VOX_MAIN_SOURCE", p.c_str());
#else
    setenv("VOX_MAIN_SOURCE", p.c_str(), 1);
#endif
}

inline vox::String vox_source_path() {
    return vox::String(vox_main_source_path());
}

inline vox::String vox_source_dir() {
    std::string p = vox_main_source_path();
    auto pos = p.find_last_of("/\\");
    return vox::String(pos == std::string::npos ? "." : p.substr(0, pos));
}

// ??
//    `new File("../resources/logo.png")` ?
inline std::string vox_resolve_path(const std::string& path) {
    if (path.empty()) return path;
    std::error_code ec;
    std::filesystem::path p(path);
    if (p.is_absolute()) return path;
    if (std::filesystem::exists(p, ec)) return path;
    std::string dir = vox_source_dir().raw();
    if (!dir.empty()) {
        auto cand = (std::filesystem::path(dir) / p).lexically_normal();
        if (std::filesystem::exists(cand, ec)) return cand.string();
    }
    return path;
}

inline vox::String vox_source_name() {
    std::string p = vox_main_source_path();
    auto pos = p.find_last_of("/\\");
    return vox::String(pos == std::string::npos ? p : p.substr(pos + 1));
}

// ============================================================
// ?Standalone Bundle ?
// ============================================================
inline bool vox_get_bundled_resource(const std::string& relPath, std::vector<char>& outData) {
    // ?exe 
    std::string exePath = vox_exe_path().raw();
    if (exePath.empty()) return false;

    std::ifstream f(exePath, std::ios::binary);
    if (!f) return false;

    f.seekg(0, std::ios::end);
    uint64_t fileSize = f.tellg();
    if (fileSize < 16) return false;

    // 1.  8 
    f.seekg(fileSize - 8);
    char magic[8];
    f.read(magic, 8);
    if (std::string(magic, 8) != std::string("VOXPACK\0", 8)) return false;

    // 2.  JSON 
    f.seekg(fileSize - 16);
    uint64_t jsonSize = 0;
    f.read(reinterpret_cast<char*>(&jsonSize), 8);

    // 3.  JSON 
    f.seekg(fileSize - 16 - jsonSize);
    std::string json(jsonSize, '\0');
    f.read(&json[0], jsonSize);

    // 4.  JSON 
    std::string searchKey = "\"" + relPath + "\": {\"offset\": ";
    size_t pos = json.find(searchKey);
    if (pos == std::string::npos) return false;
    
    pos += searchKey.length();
    uint64_t offset = std::stoull(json.substr(pos, json.find(",", pos) - pos));
    
    pos = json.find("size\": ", pos) + 6;
    uint64_t size = std::stoull(json.substr(pos, json.find("}", pos) - pos));

    // 5. ?
    f.seekg(offset);
    outData.resize(size);
    f.read(outData.data(), size);
    return true;
}

// ??Vox extern  Vox 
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
// Task ?C++20  + 
//  vox_from_any namespace vox 
// ============================================================

//  State T?Task<T> ?State?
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
        needStart = (s->fn != nullptr);      // ? taskn ?null
    }
    if (!needStart) return;                  // ??resume  done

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
        return vox_from_any<T>(state_->value);   // ?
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

    // C++20 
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
        vox_task_start(state_);         // ?fn ?task ?
        bool done = false;
        {
            std::lock_guard<std::mutex> lk(state_->mtx);
            done = state_->done;
            if (!done) state_->callbacks.push_back([h](Any){ h.resume(); });
        }
        if (done) h.resume();           // ? resume?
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
// make_task ?vox_task_run 
// ?Any 1?Task<T>::run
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
// ?Vox ?extern 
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
// ??optional ?`ref x`  T& ?
//   ?optional ?emplace() 
//   ?vin / ?
template <class T>
inline T& vox_opt_get_ref(std::optional<T>& o) {
    if (!o) o.emplace();          // T String / ?/ 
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

// ==================== weak_ptr ====================
// vox::Exception / vox::Reactive<T> / <memory> / <optional> / <type_traits>
//       ?Exception ?Reactive ? ?

template <class T>
inline std::shared_ptr<T> vox_weak_lock(const std::weak_ptr<T>& w) noexcept {
    return w.lock();
}

// ? weak_ptr?
//    weak_ptr ? weak_ptr<Node>&  T& ?
//      ?T&              ?identity 
//      ?const weak_ptr<T>& ??const?
//    weak_ptr&?> ?"base operand of '->' has non-pointer type"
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

// ---- 1?<T, U>  weak<Base> ?shared<Derived> ----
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
//  optional<shared_ptr<T>> ?
template <class T, class U>
inline void vox_weak_assign(std::weak_ptr<T>& w,
                            const std::optional<std::shared_ptr<U>>& s) noexcept {
    if (s.has_value()) w = *s; else w.reset();
}
template <class T>
inline void vox_weak_assign(std::weak_ptr<T>& w, std::nullptr_t) noexcept { w.reset(); }

// ?Reactive<T> 
//   ???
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
//  ??C++ ?Vox 
//     `is T<...>`  vox_type_name_of / typeof
//     ?"?"?
// ============================================================================
namespace vox {

inline std::string vox_tag_trim(std::string s){
    while (!s.empty() && (s.front() == ' ' || s.front() == '\t')) s.erase(s.begin());
    while (!s.empty() && (s.back()  == ' ' || s.back()  == '\t')) s.pop_back();
    return s;
}

// ----  is_same / ?int32_t == int  ----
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
        // ?int ?x86 ?int  int32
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

// ----  /  ----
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

// ---- "Dict<string, int>" ?base="Dict", args={"string","int"} ----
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

// ---- ase ??"  ----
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

// ---- `is`  ----
template <class T>
inline bool vox_is_type_ex(const T& v, const String& want){
    const std::string w(want.raw());

    // 1)  ? /  / ?
    if (w.find('<') == std::string::npos){
        return vox_is_type(v, want);
    }

    // 2) ???tag ?
    const std::string full = vox_type_tag<T>().raw();
    if (full != "?"){
        return vox_tag_match(full, w);
    }

    // 3) ny /  / ?
    //    ?""?
    std::string kind = w.substr(0, w.find('<'));
    return vox_is_type(v, String(kind.c_str()));
}

} // namespace vox


namespace vox {

template <class U>
inline std::string vox_tag_of_type(){ return VoxTagOf<U>::get(); }

// ?Any 
inline bool vox_is_type_ex(const Any& a, const String& want){
    const std::string w(want.raw());

    // ?/ 
    if (w.find('<') == std::string::npos){
        return vox_is_type(a, want);
    }

    if (a.isNull()) return false;

    // ?tag
    const std::string full = a._tag_full
                           ? a._tag_full(a._ptr.get()).raw()
                           : std::string("?");

    if (full != "?"){
        return vox_tag_match(full, w);
    }

    //  ?
    std::string kind = w.substr(0, w.find('<'));
    return vox_is_type(a, String(kind.c_str()));
}

} // namespace vox


// ============================================================
// CLI  Vox ?extern ?
// ============================================================
// Global entry point matching Vox extern { any vox_any_new(string, List<any>); }.
inline vox::Any vox_any_new(vox::String className, vox::List<vox::Any> args) {
    return vox::vox_any_new_impl(std::move(className), std::move(args));
}

void vox_cli_init(int argc, char** argv);

// Platform SDK headers (notably on macOS) pull in the C assert() macro. The
// standard Code.log module exposes a public `assert*` Vox function whose C++
// declaration must remain usable. Clear the macro after all runtime includes;
// native sources that include assert.h themselves can re-include it locally.
#ifdef assert
#undef assert
#endif

#endif
