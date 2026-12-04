#ifndef VOX_SYSTEM_FOR_H
#define VOX_SYSTEM_FOR_H

#include <string>
#include <iostream>
#include <cstdlib>
#include <cstdio>
#include <fstream>
#include <sstream>
#include <filesystem>
#include <random>
#include <cstring>
#include <cctype>
#include <chrono>
#include <thread>
#include <cstdint>
#include <vector>

#ifdef _WIN32
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <direct.h>
#include <process.h>
#include <io.h>
#include <fcntl.h>  // ★ 提供 _O_RDONLY 等
#include <sys/stat.h> // ★ 新增：提供 _S_IREAD / _S_IWRITE
#include <windows.h>
#include <tlhelp32.h>
#else
#include <unistd.h>
#include <sys/wait.h>
#include <fcntl.h>
#include <sys/types.h>
#include <sys/stat.h>
#include <pwd.h>
#if defined(__linux__)
#include <sys/sysinfo.h>
#endif
#endif

#include <vox_runtime.h>

#if !defined(_WIN32)
extern char **environ;
#endif

// CLI 参数桥接（定义在 debugFor.cpp）
vox::FinalList<vox::String> vox_arg_list();
vox::String vox_arg_program();
int vox_arg_count();

// =========================================================================
// ========================= 系统底层封装 ==================================
// =========================================================================

inline vox::String vox_sys_run_command(vox::String cmd) {
    std::string command = cmd.raw();
    std::string result;
#ifdef _WIN32
    FILE* pipe = _popen(command.c_str(), "r");
    if (!pipe) return vox::String("Error: Failed to run command.");
    char buffer[256];
    while (fgets(buffer, sizeof(buffer), pipe) != nullptr) {
        result += buffer;
    }
    _pclose(pipe);
#else
    FILE* pipe = popen(command.c_str(), "r");
    if (!pipe) return vox::String("Error: Failed to run command.");
    char buffer[256];
    while (fgets(buffer, sizeof(buffer), pipe) != nullptr) {
        result += buffer;
    }
    pclose(pipe);
#endif
    return vox::String(result);
}

inline int vox_sys_run_command_exit_code(vox::String cmd) {
    std::string command = cmd.raw();
#ifdef _WIN32
    command = "cmd /c " + command + " >nul 2>&1";
#else
    command = command + " >/dev/null 2>&1";
#endif
    int ret = std::system(command.c_str());
#ifdef _WIN32
    return ret;
#else
    if (WIFEXITED(ret)) return WEXITSTATUS(ret);
    return ret;
#endif
}

inline vox::String vox_sys_get_system_type() {
#if defined(_WIN32)
    return "windows";
#elif defined(__APPLE__)
    #include <TargetConditionals.h>
    #if TARGET_OS_IPHONE
        return "ios";
    #else
        return "macos";
    #endif
#elif defined(__ANDROID__)
    return "android";
#elif defined(__linux__)
    return "linux";
#else
    return "unknown";
#endif
}

inline vox::String vox_sys_get_env(vox::String key) {
    const char* val = std::getenv(key.raw().c_str());
    return val ? vox::String(val) : vox::String("");
}

inline void vox_sys_set_env(vox::String key, vox::String value) {
#ifdef _WIN32
    _putenv_s(key.raw().c_str(), value.raw().c_str());
#else
    setenv(key.raw().c_str(), value.raw().c_str(), 1);
#endif
}

inline vox::String vox_sys_get_cwd() {
#ifdef _WIN32
    std::error_code ec;
    auto p = std::filesystem::current_path(ec);
    if (!ec){
        auto u8 = p.u8string();
        return vox::String(std::string(u8.begin(), u8.end()));
    }
#else
    char buffer[1024];
    if (getcwd(buffer, sizeof(buffer))) return vox::String(buffer);
#endif
    return vox::String(".");
}

inline bool vox_sys_chdir(vox::String path) {
    std::error_code ec;
    std::filesystem::current_path(vox::vox_fs_path(path.raw()), ec);
    return !ec;
}

inline void vox_sys_exit(int code) {
    std::exit(code);
}

// ★ 系统常量
inline vox::String vox_sys_get_sep() {
#ifdef _WIN32
    return "\\";
#else
    return "/";
#endif
}

inline vox::String vox_sys_get_pathsep() {
#ifdef _WIN32
    return ";";
#else
    return ":";
#endif
}

inline vox::String vox_sys_get_linesep() {
#ifdef _WIN32
    return "\r\n";
#else
    return "\n";
#endif
}

inline vox::String vox_sys_get_name() {
#ifdef _WIN32
    return "nt";
#else
    return "posix";
#endif
}

// ★ 加密安全随机字节
// ★ 生成 size 个加密安全随机字节，每个元素范围 0–255
inline vox::List<int> vox_sys_urandom(int size) {
    vox::List<int> result;
    if (size <= 0) return result;

    std::random_device rd;
    unsigned int buf = 0;
    int bufBytes = 0;

    for (int i = 0; i < size; ++i) {
        if (bufBytes == 0) {
            buf = rd();                        // 一次拿 32 位随机
            bufBytes = (int)sizeof(unsigned int);
        }
        result.add(static_cast<int>(buf & 0xFF));
        buf >>= 8;
        --bufBytes;
    }
    return result;
}

// ★ 临时目录
inline vox::String vox_sys_get_temp_dir() {
    std::error_code ec;
    auto p = std::filesystem::temp_directory_path(ec);
    if (ec) return vox::String("");

    std::string s = vox::vox_path_to_utf8(p);
    // ★ 去掉尾部所有 '\' 或 '/'
    while (!s.empty() && (s.back() == '\\' || s.back() == '/')) {
        s.pop_back();
    }
    return vox::String(s);
}

// ★ 当前进程 ID
inline int vox_sys_get_pid() {
#ifdef _WIN32
    return _getpid();
#else
    return getpid();
#endif
}

// ★ 文件描述符操作
inline int vox_sys_open_file(vox::String path, int flags) {
#ifdef _WIN32
    // 0=只读，1=写，2=读写
    int winFlags = _O_RDONLY;
    if (flags == 1) winFlags = _O_WRONLY | _O_CREAT;
    if (flags == 2) winFlags = _O_RDWR   | _O_CREAT;
    return _wopen(vox::vox_fs_path(path.raw()).c_str(), winFlags, _S_IREAD | _S_IWRITE);
#else
    int posixFlags = O_RDONLY;
    if (flags == 1) posixFlags = O_WRONLY | O_CREAT;
    if (flags == 2) posixFlags = O_RDWR   | O_CREAT;
    return open(path.raw().c_str(), posixFlags, 0666);
#endif
}

inline void vox_sys_close_file(int fd) {
#ifdef _WIN32
    _close(fd);
#else
    close(fd);
#endif
}

inline vox::String vox_sys_read_fd(int fd, int size) {
    if (size <= 0) return vox::String("");
    std::string res(size, '\0');
#ifdef _WIN32
    int n = _read(fd, &res[0], size);
#else
    int n = read(fd, &res[0], size);
#endif
    if (n > 0) res.resize(n);
    else res.clear();
    return vox::String(res);
}

// =========================================================================
// ========================= 环境变量扩展 ===================================
// =========================================================================

inline bool vox_sys_has_env(vox::String key) {
    return std::getenv(key.raw().c_str()) != nullptr;
}

inline void vox_sys_unset_env(vox::String key) {
#ifdef _WIN32
    _putenv_s(key.raw().c_str(), "");
#else
    unsetenv(key.raw().c_str());
#endif
}

static inline bool vox_sys_env_has_token(const std::string& list,
                                         const std::string& token,
                                         const std::string& sep) {
    if (list.empty() || token.empty()) return false;
    std::size_t start = 0;
    while (start <= list.size()) {
        std::size_t end = list.find(sep, start);
        std::string cur = (end == std::string::npos) ? list.substr(start)
                                                     : list.substr(start, end - start);
        if (cur == token) return true;
        if (end == std::string::npos) break;
        start = end + sep.size();
    }
    return false;
}

inline void vox_sys_append_env(vox::String name, vox::String value, vox::String sep) {
    std::string n = name.raw();
    std::string v = value.raw();
    std::string s = sep.raw();
    if (s.empty()) s = vox_sys_get_pathsep().raw();

    std::string cur = vox_sys_get_env(name).raw();
    if (cur.empty()) {
        vox_sys_set_env(name, value);
        return;
    }
    if (vox_sys_env_has_token(cur, v, s)) return;
    vox_sys_set_env(name, vox::String(cur + s + v));
}

inline void vox_sys_prepend_env(vox::String name, vox::String value, vox::String sep) {
    std::string v = value.raw();
    std::string s = sep.raw();
    if (s.empty()) s = vox_sys_get_pathsep().raw();

    std::string cur = vox_sys_get_env(name).raw();
    if (cur.empty()) {
        vox_sys_set_env(name, value);
        return;
    }
    if (vox_sys_env_has_token(cur, v, s)) return;
    vox_sys_set_env(name, vox::String(v + s + cur));
}

inline vox::String vox_sys_expand_env(vox::String text) {
    const std::string in = text.raw();
    std::string out;
    out.reserve(in.size());

    for (std::size_t i = 0; i < in.size(); ) {
        if (in[i] == '%') {
            std::size_t end = in.find('%', i + 1);
            if (end != std::string::npos) {
                std::string name = in.substr(i + 1, end - i - 1);
                const char* v = std::getenv(name.c_str());
                if (v) out += v;
                else out += in.substr(i, end - i + 1);
                i = end + 1;
                continue;
            }
        }

        if (in[i] == '$' && i + 1 < in.size()) {
            std::size_t j = i + 1;
            std::string name;
            if (in[j] == '{') {
                std::size_t end = in.find('}', j + 1);
                if (end != std::string::npos) {
                    name = in.substr(j + 1, end - j - 1);
                    const char* v = std::getenv(name.c_str());
                    if (v) out += v;
                    else out += in.substr(i, end - i + 1);
                    i = end + 1;
                    continue;
                }
            } else {
                while (j < in.size()) {
                    unsigned char c = static_cast<unsigned char>(in[j]);
                    if (std::isalnum(c) || c == '_') ++j;
                    else break;
                }
                if (j > i + 1) {
                    name = in.substr(i + 1, j - i - 1);
                    const char* v = std::getenv(name.c_str());
                    if (v) out += v;
                    else out += in.substr(i, j - i);
                    i = j;
                    continue;
                }
            }
        }

        out += in[i++];
    }
    return vox::String(out);
}

inline vox::Dict<vox::String, vox::String> vox_sys_get_all_env() {
    vox::Dict<vox::String, vox::String> out;
#ifdef _WIN32
    LPCH block = GetEnvironmentStringsA();
    if (!block) return out;
    for (LPCH p = block; *p; p += std::strlen(p) + 1) {
        std::string line(p);
        if (line.empty() || line[0] == '=') continue;
        std::size_t eq = line.find('=');
        if (eq == std::string::npos) continue;
        out.add(vox::String(line.substr(0, eq)), vox::String(line.substr(eq + 1)));
    }
    FreeEnvironmentStringsA(block);
#else
    for (char** p = environ; p && *p; ++p) {
        std::string line(*p);
        std::size_t eq = line.find('=');
        if (eq == std::string::npos || eq == 0) continue;
        out.add(vox::String(line.substr(0, eq)), vox::String(line.substr(eq + 1)));
    }
#endif
    return out;
}

// =========================================================================
// ========================= 进程 / 命令行参数 =============================
// =========================================================================

inline int vox_sys_get_parent_pid() {
#ifdef _WIN32
    DWORD self = GetCurrentProcessId();
    HANDLE snap = CreateToolhelp32Snapshot(TH32CS_SNAPPROCESS, 0);
    if (snap == INVALID_HANDLE_VALUE) return 0;
    PROCESSENTRY32W pe{};
    pe.dwSize = sizeof(pe);
    int parent = 0;
    if (Process32FirstW(snap, &pe)) {
        do {
            if (pe.th32ProcessID == self) {
                parent = static_cast<int>(pe.th32ParentProcessID);
                break;
            }
        } while (Process32NextW(snap, &pe));
    }
    CloseHandle(snap);
    return parent;
#else
    return static_cast<int>(getppid());
#endif
}

inline vox::FinalList<vox::String> vox_sys_get_args() {
    return vox_arg_list();
}

inline int vox_sys_get_arg_count() {
    return vox_arg_count();
}

inline vox::String vox_sys_get_program_name() {
    return vox_arg_program();
}

// =========================================================================
// ========================= 系统信息 =======================================
// =========================================================================

inline vox::String vox_sys_get_architecture() {
#if defined(_M_X64) || defined(__x86_64__)
    return "x86_64";
#elif defined(_M_IX86) || defined(__i386__)
    return "x86";
#elif defined(_M_ARM64) || defined(__aarch64__)
    return "arm64";
#elif defined(_M_ARM) || defined(__arm__)
    return "arm";
#else
    return "unknown";
#endif
}

inline bool vox_sys_is_64bit() {
    return sizeof(void*) == 8;
}

inline int vox_sys_get_cpu_count() {
    unsigned int n = std::thread::hardware_concurrency();
    return n > 0 ? static_cast<int>(n) : 1;
}

inline int vox_sys_get_page_size() {
#ifdef _WIN32
    SYSTEM_INFO si{};
    GetSystemInfo(&si);
    return static_cast<int>(si.dwPageSize);
#else
    long v = sysconf(_SC_PAGESIZE);
    return v > 0 ? static_cast<int>(v) : 4096;
#endif
}

// =========================================================================
// =========================== 屏幕 / 显示器 =================================
// =========================================================================

inline int vox_sys_get_screen_width() {
#ifdef _WIN32
    int w = GetSystemMetrics(SM_CXSCREEN);
    return w > 0 ? w : 1920;
#else
    return 1920;
#endif
}

inline int vox_sys_get_screen_height() {
#ifdef _WIN32
    int h = GetSystemMetrics(SM_CYSCREEN);
    return h > 0 ? h : 1080;
#else
    return 1080;
#endif
}

inline int vox_sys_get_screen_work_width() {
#ifdef _WIN32
    RECT r{};
    if (SystemParametersInfoW(SPI_GETWORKAREA, 0, &r, 0)) {
        return r.right - r.left;
    }
    return vox_sys_get_screen_width();
#else
    return vox_sys_get_screen_width();
#endif
}

inline int vox_sys_get_screen_work_height() {
#ifdef _WIN32
    RECT r{};
    if (SystemParametersInfoW(SPI_GETWORKAREA, 0, &r, 0)) {
        return r.bottom - r.top;
    }
    return vox_sys_get_screen_height();
#else
    return vox_sys_get_screen_height();
#endif
}

inline int vox_sys_get_screen_count() {
#ifdef _WIN32
    int n = GetSystemMetrics(SM_CMONITORS);
    return n > 0 ? n : 1;
#else
    return 1;
#endif
}

inline double vox_sys_get_screen_scale() {
#ifdef _WIN32
    HDC dc = GetDC(nullptr);
    if (!dc) return 1.0;
    int dpi = GetDeviceCaps(dc, LOGPIXELSX);
    ReleaseDC(nullptr, dc);
    return dpi > 0 ? (double)dpi / 96.0 : 1.0;
#else
    return 1.0;
#endif
}

inline int64_t vox_sys_get_total_memory() {
#ifdef _WIN32
    MEMORYSTATUSEX ms{};
    ms.dwLength = sizeof(ms);
    if (GlobalMemoryStatusEx(&ms)) return static_cast<int64_t>(ms.ullTotalPhys);
    return 0;
#elif defined(__linux__)
    struct sysinfo si{};
    if (sysinfo(&si) == 0) return static_cast<int64_t>(si.totalram) * si.mem_unit;
    return 0;
#else
    long pages = sysconf(_SC_PHYS_PAGES);
    long pageSize = sysconf(_SC_PAGESIZE);
    if (pages > 0 && pageSize > 0) return static_cast<int64_t>(pages) * pageSize;
    return 0;
#endif
}

inline int64_t vox_sys_get_available_memory() {
#ifdef _WIN32
    MEMORYSTATUSEX ms{};
    ms.dwLength = sizeof(ms);
    if (GlobalMemoryStatusEx(&ms)) return static_cast<int64_t>(ms.ullAvailPhys);
    return 0;
#elif defined(__linux__)
    struct sysinfo si{};
    if (sysinfo(&si) == 0) return static_cast<int64_t>(si.freeram) * si.mem_unit;
    return 0;
#else
    return 0;
#endif
}

inline int64_t vox_sys_get_uptime_ms() {
#ifdef _WIN32
    return static_cast<int64_t>(GetTickCount64());
#elif defined(__linux__)
    struct sysinfo si{};
    if (sysinfo(&si) == 0) return static_cast<int64_t>(si.uptime) * 1000;
    return 0;
#else
    return 0;
#endif
}

inline vox::String vox_sys_get_host_name() {
    char buf[256] = {0};
#ifdef _WIN32
    DWORD size = sizeof(buf);
    if (GetComputerNameA(buf, &size)) return vox::String(buf);
#else
    if (gethostname(buf, sizeof(buf) - 1) == 0) return vox::String(buf);
#endif
    return vox::String("");
}

inline vox::String vox_sys_get_user_name() {
#ifdef _WIN32
    char buf[256] = {0};
    DWORD size = sizeof(buf);
    if (GetUserNameA(buf, &size)) return vox::String(buf);
    return vox::String("");
#else
    struct passwd* pw = getpwuid(getuid());
    return pw && pw->pw_name ? vox::String(pw->pw_name) : vox::String("");
#endif
}

inline vox::String vox_sys_get_home_dir() {
#ifdef _WIN32
    const char* v = std::getenv("USERPROFILE");
#else
    const char* v = std::getenv("HOME");
#endif
    return v ? vox::String(v) : vox::String("");
}

inline vox::String vox_sys_get_config_dir() {
#ifdef _WIN32
    const char* appdata = std::getenv("APPDATA");
    return appdata ? vox::String(appdata) : vox::String("");
#else
    const char* xdg = std::getenv("XDG_CONFIG_HOME");
    if (xdg && *xdg) return vox::String(xdg);
    std::string home = vox_sys_get_home_dir().raw();
    return home.empty() ? vox::String("") : vox::String(home + "/.config");
#endif
}

// =========================================================================
// ========================= 时间 ===========================================
// =========================================================================

inline int64_t vox_sys_now_millis() {
    using namespace std::chrono;
    return duration_cast<milliseconds>(system_clock::now().time_since_epoch()).count();
}

inline int64_t vox_sys_now_micros() {
    using namespace std::chrono;
    return duration_cast<microseconds>(system_clock::now().time_since_epoch()).count();
}

inline int64_t vox_sys_now_nanos() {
    using namespace std::chrono;
    return duration_cast<nanoseconds>(system_clock::now().time_since_epoch()).count();
}

inline int64_t vox_sys_monotonic_millis() {
    using namespace std::chrono;
    return duration_cast<milliseconds>(steady_clock::now().time_since_epoch()).count();
}

inline int64_t vox_sys_monotonic_nanos() {
    using namespace std::chrono;
    return duration_cast<nanoseconds>(steady_clock::now().time_since_epoch()).count();
}

inline void vox_sys_sleep_ms(int ms) {
    if (ms > 0) std::this_thread::sleep_for(std::chrono::milliseconds(ms));
}

inline void vox_sys_sleep_micros(int us) {
    if (us > 0) std::this_thread::sleep_for(std::chrono::microseconds(us));
}

// =========================================================================
// ========================= 文件系统封装 ===================================
// =========================================================================

inline bool vox_sys_path_exists(vox::String path) {
    std::error_code ec;
    return std::filesystem::exists(vox::vox_fs_path(path.raw()), ec) && !ec;
}

inline bool vox_sys_is_file(vox::String path) {
    std::error_code ec;
    return std::filesystem::is_regular_file(vox::vox_fs_path(path.raw()), ec) && !ec;
}

inline bool vox_sys_is_directory(vox::String path) {
    std::error_code ec;
    return std::filesystem::is_directory(vox::vox_fs_path(path.raw()), ec) && !ec;
}

inline bool vox_sys_create_dir(vox::String path) {
    std::error_code ec;
    return std::filesystem::create_directory(vox::vox_fs_path(path.raw()), ec) && !ec;
}

inline bool vox_sys_create_dirs(vox::String path) {
    std::error_code ec;
    return std::filesystem::create_directories(vox::vox_fs_path(path.raw()), ec) && !ec;
}

inline bool vox_sys_remove_file(vox::String path) {
    std::error_code ec;
    if (!std::filesystem::is_regular_file(vox::vox_fs_path(path.raw()), ec)) return false;
    return std::filesystem::remove(vox::vox_fs_path(path.raw()), ec) && !ec;
}

inline bool vox_sys_remove_dir(vox::String path) {
    std::error_code ec;
    if (!std::filesystem::is_directory(vox::vox_fs_path(path.raw()), ec)) return false;
    return std::filesystem::remove(vox::vox_fs_path(path.raw()), ec) && !ec;
}

inline bool vox_sys_remove_all(vox::String path) {
    std::error_code ec;
    std::filesystem::remove_all(vox::vox_fs_path(path.raw()), ec);
    return !ec;
}

inline bool vox_sys_rename_path(vox::String from, vox::String to) {
    std::error_code ec;
    std::filesystem::rename(vox::vox_fs_path(from.raw()), vox::vox_fs_path(to.raw()), ec);
    return !ec;
}

inline bool vox_sys_copy_file(vox::String from, vox::String to, bool overwrite) {
    std::error_code ec;
    auto opt = overwrite ? std::filesystem::copy_options::overwrite_existing
                         : std::filesystem::copy_options::none;
    return std::filesystem::copy_file(vox::vox_fs_path(from.raw()), vox::vox_fs_path(to.raw()), opt, ec) && !ec;
}

inline bool vox_sys_copy_dir(vox::String from, vox::String to) {
    std::error_code ec;
    std::filesystem::copy(vox::vox_fs_path(from.raw()), vox::vox_fs_path(to.raw()),
                          std::filesystem::copy_options::recursive |
                          std::filesystem::copy_options::overwrite_existing,
                          ec);
    return !ec;
}

inline int64_t vox_sys_file_size(vox::String path) {
    std::error_code ec;
    auto n = std::filesystem::file_size(vox::vox_fs_path(path.raw()), ec);
    if (ec) return -1;
    return static_cast<int64_t>(n);
}

inline vox::List<vox::String> vox_sys_list_dir(vox::String path) {
    vox::List<vox::String> out;
    std::error_code ec;
    std::filesystem::directory_iterator it(vox::vox_fs_path(path.raw()), ec);
    if (ec) return out;
    for (const auto& entry : it) {
        out.add(vox::String(vox::vox_path_to_utf8(entry.path())));
    }
    return out;
}

inline vox::String vox_sys_absolute_path(vox::String path) {
    std::error_code ec;
    auto p = std::filesystem::absolute(vox::vox_fs_path(path.raw()), ec);
    return ec ? vox::String("") : vox::String(vox::vox_path_to_utf8(p));
}

inline vox::String vox_sys_canonical_path(vox::String path) {
    std::error_code ec;
    auto p = std::filesystem::weakly_canonical(vox::vox_fs_path(path.raw()), ec);
    return ec ? vox::String("") : vox::String(vox::vox_path_to_utf8(p));
}

inline vox::String vox_sys_join_path(vox::String a, vox::String b) {
    std::filesystem::path p(vox::vox_fs_path(a.raw()));
    p /= vox::vox_fs_path(b.raw());
    return vox::String(vox::vox_path_to_utf8(p));
}

inline vox::String vox_sys_parent_path(vox::String path) {
    std::filesystem::path p(vox::vox_fs_path(path.raw()));
    return vox::String(vox::vox_path_to_utf8(p.parent_path()));
}

inline vox::String vox_sys_file_name(vox::String path) {
    std::filesystem::path p(vox::vox_fs_path(path.raw()));
    return vox::String(vox::vox_path_to_utf8(p.filename()));
}

inline vox::String vox_sys_file_extension(vox::String path) {
    std::filesystem::path p(vox::vox_fs_path(path.raw()));
    return vox::String(vox::vox_path_to_utf8(p.extension()));
}

inline vox::String vox_sys_file_stem(vox::String path) {
    std::filesystem::path p(vox::vox_fs_path(path.raw()));
    return vox::String(vox::vox_path_to_utf8(p.stem()));
}

// =========================================================================
// ========================= 标准输出 / 输入 ================================
// =========================================================================

inline void vox_sys_write_stdout(vox::String text) {
    std::cout << text.raw();
    std::cout.flush();
}

inline void vox_sys_write_stderr(vox::String text) {
    std::cerr << text.raw();
    std::cerr.flush();
}

inline vox::String vox_sys_read_stdin_line() {
    std::string line;
    if (!std::getline(std::cin, line)) return vox::String("");
    return vox::String(line);
}

#endif // VOX_SYSTEM_FOR_H
inline vox::List<vox::String> vox_sys_list_dir_recursive(vox::String path) {
    vox::List<vox::String> out;
    std::error_code ec;
    std::filesystem::recursive_directory_iterator it(vox::vox_fs_path(path.raw()), ec);
    std::filesystem::recursive_directory_iterator end;
    if (ec) return out;
    for (; it != end; it.increment(ec)) {
        if (ec) break;
        out.add(vox::String(vox::vox_path_to_utf8(it->path())));
    }
    return out;
}