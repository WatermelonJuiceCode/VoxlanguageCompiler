#include <iostream>
#include <string>
#include <chrono>
#include <ctime>
#include <iomanip>
#include <sstream>
#include <fstream>
#include <queue>
#include <mutex>
#include <condition_variable>
#include <thread>
#include <memory>
#include <atomic>
#include <functional>
#include <vector>
#include <cstdlib>
#include <cstdint>
#include <utility>

#ifdef _WIN32
#include <fcntl.h>
#include <io.h>
#endif

#include "vox_runtime.h"

inline void writeToConsole(vox::String s, vox::String end = "\n") {
    std::cout << s.raw() << end.raw();
}

#ifdef _WIN32
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>

// ★ windows.h 会把 ERROR 定义成宏；Vox 的 log 模块有 `const int ERROR = 4;`。
//   这里在系统头之后取消它，避免生成的 C++ 出现 `const int 0 = 4;`。
#ifdef ERROR
#undef ERROR
#endif

static std::string vox_wide_to_utf8(const std::wstring& value) {
    if (value.empty()) {
        return {};
    }

    const int size = WideCharToMultiByte(
        CP_UTF8,
        WC_ERR_INVALID_CHARS,
        value.data(),
        static_cast<int>(value.size()),
        nullptr,
        0,
        nullptr,
        nullptr
    );

    if (size <= 0) {
        return {};
    }

    std::string result(static_cast<size_t>(size), '\0');

    if (WideCharToMultiByte(
            CP_UTF8,
            WC_ERR_INVALID_CHARS,
            value.data(),
            static_cast<int>(value.size()),
            result.data(),
            size,
            nullptr,
            nullptr
        ) != size) {
        return {};
    }

    return result;
}

static bool vox_read_console_line_utf8(std::string& result) {
    const HANDLE input = GetStdHandle(STD_INPUT_HANDLE);
    if (input == INVALID_HANDLE_VALUE || input == nullptr) {
        return false;
    }

    DWORD mode = 0;
    if (!GetConsoleMode(input, &mode)) {
        return false;
    }

    std::wstring line;
    wchar_t buffer[256];

    for (;;) {
        DWORD read = 0;
        if (!ReadConsoleW(input, buffer, 256, &read, nullptr)) {
            return false;
        }

        for (DWORD i = 0; i < read; ++i) {
            if (buffer[i] == L'\r' || buffer[i] == L'\n') {
                result = vox_wide_to_utf8(line);
                return true;
            }
            line.push_back(buffer[i]);
        }
    }
}
#endif

inline void writeToConsoleAndGet(vox::String text, vox::String& variable) {
    std::cout << text.raw();
    std::cout.flush();

#ifdef _WIN32
    std::string input;
    if (vox_read_console_line_utf8(input)) {
        variable._data = std::move(input);
        return;
    }
#endif

    if (!std::getline(std::cin, variable._data)) {
        variable._data.clear();
    }
}

inline void writeToConsoleError(vox::String s, vox::String end = "\n"){
    std::cerr << "\033[31m" << s.raw() << "\033[0m" << end.raw();
}
inline void writeToConsoleWarning(vox::String s, vox::String end = "\n"){
    std::clog << "\033[33m" << s.raw() << "\033[0m" << end.raw();
}
inline void writeToConsoleSuc(vox::String s, vox::String end = "\n"){
    std::cout << "\033[32m" << s.raw() << "\033[0m" << end.raw();
}
inline void writeToConsoleTrace(vox::String s, vox::String end = "\n"){
    std::cout << "\033[90m" << s.raw() << "\033[0m" << end.raw();
}

inline vox::String vox_now_string(){
    auto now = std::chrono::system_clock::now();
    std::time_t t = std::chrono::system_clock::to_time_t(now);
    auto ms = std::chrono::duration_cast<std::chrono::milliseconds>(
        now.time_since_epoch()) % 1000;
    std::tm tm_buf;
#ifdef _WIN32
    localtime_s(&tm_buf, &t);
#else
    localtime_r(&t, &tm_buf);
#endif
    std::ostringstream oss;
    oss << std::put_time(&tm_buf, "%Y-%m-%d %H:%M:%S")
        << "." << std::setfill('0') << std::setw(3) << ms.count();
    return vox::String(oss.str());
}

// ============================================================
// 异步日志写入器
// ============================================================
namespace {

class LogWriter {
public:
    LogWriter() = default;
    ~LogWriter() { close(); }

    LogWriter(const LogWriter&) = delete;
    LogWriter& operator=(const LogWriter&) = delete;

    bool open(const std::string& path, bool append){
        close();
        std::lock_guard<std::mutex> lk(_mtx);
        _path = path;
        _file.clear();
        _file.open(path, append ? std::ios::app : std::ios::trunc);
        if (!_file.is_open()) return false;
        _running = true;
        _worker = std::thread([this] { run(); });
        return true;
    }

    bool isOpen(){
        std::lock_guard<std::mutex> lk(_mtx);
        return _file.is_open();
    }

    void write(const std::string& line){
        std::lock_guard<std::mutex> lk(_mtx);
        if (!_file.is_open()) return;
        _queue.push(line);
        _cv.notify_one();
    }

    void flush(){
        std::unique_lock<std::mutex> lk(_mtx);
        while (!_queue.empty()){
            _file << _queue.front();
            _queue.pop();
        }
        _file.flush();
    }

    void close(){
        {
            std::lock_guard<std::mutex> lk(_mtx);
            if (!_running) return;
            _running = false;
        }
        _cv.notify_all();
        if (_worker.joinable()) _worker.join();

        std::lock_guard<std::mutex> lk(_mtx);
        while (!_queue.empty()){
            _file << _queue.front();
            _queue.pop();
        }
        _file.flush();
        _file.close();
    }

private:
    void run(){
        std::unique_lock<std::mutex> lk(_mtx);
        while (true){
            _cv.wait_for(lk, std::chrono::milliseconds(100), [this] {
                return !_queue.empty() || !_running;
            });
            while (!_queue.empty()){
                _file << _queue.front();
                _queue.pop();
            }
            _file.flush();
            if (!_running) break;
        }
    }

    std::ofstream _file;
    std::string _path;
    std::queue<std::string> _queue;
    std::mutex _mtx;
    std::condition_variable _cv;
    std::thread _worker;
    bool _running = false;
};

LogWriter g_logWriter;
std::atomic<int64_t> g_logPassCount{0};
std::atomic<int64_t> g_logFailCount{0};

} // namespace

// ---------- 暴露给 Vox ----------
inline bool vox_log_open(vox::String path, bool append){
    return g_logWriter.open(path.raw(), append);
}
inline bool vox_log_is_open(){
    return g_logWriter.isOpen();
}
inline void vox_log_count_pass(){ g_logPassCount.fetch_add(1); }
inline void vox_log_count_fail(){ g_logFailCount.fetch_add(1); }
inline int64_t vox_log_pass_count(){ return g_logPassCount.load(); }
inline int64_t vox_log_fail_count(){ return g_logFailCount.load(); }
inline void vox_log_reset_counts(){ g_logPassCount.store(0); g_logFailCount.store(0); }
inline void vox_log_write(vox::String line){
    g_logWriter.write(line.raw());
}
inline void vox_log_flush(){
    g_logWriter.flush();
}
inline void vox_log_close(){
    g_logWriter.close();
}

// ============================================================
// 线程支持
// ============================================================
namespace {
    std::vector<std::thread> g_threads;
    std::mutex g_threadsMtx;
}

inline void vox_thread_spawn(std::function<void()> fn){
    std::lock_guard<std::mutex> lk(g_threadsMtx);
    g_threads.emplace_back([fn]{
        try { fn(); }
        catch (const std::exception& e){
            std::cerr << "[thread] uncaught: " << e.what() << std::endl;
        }
    });
}

inline void vox_thread_sleep_ms(int64_t ms){
    std::this_thread::sleep_for(std::chrono::milliseconds(ms));
}

inline void vox_thread_sleep_sec(double s){
    std::this_thread::sleep_for(std::chrono::duration<double>(s));
}

inline void vox_thread_join_all(){
    std::vector<std::thread> local;
    {
        std::lock_guard<std::mutex> lk(g_threadsMtx);
        local.swap(g_threads);
    }
    for (auto& t : local){
        if (t.joinable()) t.join();
    }
}

inline int vox_thread_hardware(){
    unsigned n = std::thread::hardware_concurrency();
    return n == 0 ? 1 : (int)n;
}

#include <atomic>

namespace {
    // 用 int64_t 做句柄 → shared_ptr<atomic>
    std::vector<std::shared_ptr<std::atomic<int64_t>>> g_atomics;
    std::mutex g_atomicsMtx;

    std::vector<std::shared_ptr<std::mutex>> g_mutexes;
    std::mutex g_mutexesMtx;
}

inline int64_t vox_atomic_create(int64_t init){
    std::lock_guard<std::mutex> lk(g_atomicsMtx);
    auto p = std::make_shared<std::atomic<int64_t>>(init);
    g_atomics.push_back(p);
    return (int64_t)g_atomics.size() - 1;
}

inline int64_t vox_atomic_get(int64_t h){
    std::lock_guard<std::mutex> lk(g_atomicsMtx);
    if (h < 0 || h >= (int64_t)g_atomics.size()) return 0;
    return g_atomics[h]->load();
}

inline void vox_atomic_set(int64_t h, int64_t v){
    std::lock_guard<std::mutex> lk(g_atomicsMtx);
    if (h < 0 || h >= (int64_t)g_atomics.size()) return;
    g_atomics[h]->store(v);
}

inline int64_t vox_atomic_inc(int64_t h){
    std::lock_guard<std::mutex> lk(g_atomicsMtx);
    if (h < 0 || h >= (int64_t)g_atomics.size()) return 0;
    return g_atomics[h]->fetch_add(1) + 1;
}

inline int64_t vox_atomic_dec(int64_t h){
    std::lock_guard<std::mutex> lk(g_atomicsMtx);
    if (h < 0 || h >= (int64_t)g_atomics.size()) return 0;
    return g_atomics[h]->fetch_sub(1) - 1;
}

inline int64_t vox_mutex_create(){
    std::lock_guard<std::mutex> lk(g_mutexesMtx);
    auto p = std::make_shared<std::mutex>();
    g_mutexes.push_back(p);
    return (int64_t)g_mutexes.size() - 1;
}

inline std::shared_ptr<std::mutex> vox_mutex_lookup(int64_t h){
    std::lock_guard<std::mutex> lk(g_mutexesMtx);
    if (h < 0 || h >= (int64_t)g_mutexes.size()) return nullptr;
    return g_mutexes[h];
}

inline void vox_mutex_lock(int64_t h){
    // Do not hold the global table mutex while blocking on a user mutex:
    // another thread must be able to unlock (and look up) the same mutex.
    auto m = vox_mutex_lookup(h);
    if (m) m->lock();
}

inline void vox_mutex_unlock(int64_t h){
    auto m = vox_mutex_lookup(h);
    if (m) m->unlock();
}

inline bool vox_mutex_try_lock(int64_t h){
    auto m = vox_mutex_lookup(h);
    if (!m) return false;
    return m->try_lock();
}


// ============================================================
// CLI 参数桥接
// ============================================================
// Inline variables (external linkage): the app DLL and separately compiled
// module objects must all observe the same CLI argument state.
inline int vox_cli_argc = 0;
inline char** vox_cli_argv = nullptr;
#ifdef _WIN32
inline std::vector<std::string> vox_cli_utf8Argv;
#endif

inline void vox_cli_init(int argc, char** argv){
#ifdef _WIN32
    // Windows 的 main(int, char**) 拿到的是本地 ANSI 参数，
    // 中文路径会变成非法 UTF-8。这里改从宽字符命令行重新取一遍，
    // 再统一转成 UTF-8，保证 Vox 的 string 始终是合法 UTF-8。
    int wargc = 0;
    LPWSTR* wargv = CommandLineToArgvW(GetCommandLineW(), &wargc);
    if (wargv){
        vox_cli_utf8Argv.clear();
        for (int i = 0; i < wargc; ++i){
            vox_cli_utf8Argv.push_back(vox_wide_to_utf8(wargv[i]));
        }
        LocalFree(wargv);
        vox_cli_argc = wargc;
        vox_cli_argv = nullptr;
        return;
    }
#endif
    vox_cli_argc = argc;
    vox_cli_argv = argv;
}

inline vox::FinalList<vox::String> vox_arg_list(){
    vox::FinalList<vox::String> r;
#ifdef _WIN32
    if (!vox_cli_utf8Argv.empty()){
        for (int i = 1; i < (int)vox_cli_utf8Argv.size(); ++i){
            r.add(vox::String(vox_cli_utf8Argv[i]));
        }
        return r;
    }
#endif
    for (int i = 1; i < vox_cli_argc; ++i){
        r.add(vox::String(vox_cli_argv[i]));
    }
    return r;
}

inline vox::String vox_arg_program(){
#ifdef _WIN32
    if (!vox_cli_utf8Argv.empty()) return vox::String(vox_cli_utf8Argv[0]);
#endif
    if (vox_cli_argc > 0 && vox_cli_argv) return vox::String(vox_cli_argv[0]);
    return vox::String("");
}

inline int vox_arg_count(){
    return vox_cli_argc > 0 ? vox_cli_argc - 1 : 0;
}

inline vox::String vox_env_get(vox::String name){
    const char* v = std::getenv(name.raw().c_str());
    if (v) return vox::String(v);
    return vox::String("");
}
