#include <cstdio>
#include <cstdlib>
#include <cctype>
#include <ctime>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <sstream>
#include <string>
#include <vector>
#include <set>
#include <map>
#include <regex>
#include <climits>
#include <chrono>
#include <thread>
#include <atomic>
#include <algorithm>
#include <optional>

#ifndef MAX_PATH
#define MAX_PATH 260
#endif

#include "lexer.h"
#include "token.h"
#include "formatter.h"
#include "Parser.h"
#include "AstNodes.h"
#include "exception.h"
#include "variables.h"

// ============================================================
// Windows API ?
// ============================================================
#ifdef _WIN32
extern "C" __declspec(dllimport) void* __stdcall GetStdHandle(unsigned long);
extern "C" __declspec(dllimport) int   __stdcall SetConsoleMode(void*, unsigned long);
extern "C" __declspec(dllimport) int   __stdcall GetConsoleMode(void*, unsigned long*);
extern "C" __declspec(dllimport) int   __stdcall SetConsoleOutputCP(unsigned int);
extern "C" __declspec(dllimport) int   __stdcall SetConsoleCP(unsigned int);
extern "C" __declspec(dllimport) unsigned long __stdcall GetEnvironmentVariableW(const wchar_t* lpName, wchar_t* lpBuffer, unsigned long nSize);
extern "C" __declspec(dllimport) int __stdcall SetEnvironmentVariableW(const wchar_t* lpName, const wchar_t* lpValue);

extern "C" __declspec(dllimport) int __stdcall MultiByteToWideChar(
    unsigned int CodePage, unsigned long dwFlags, const char* lpMultiByteStr,
    int cbMultiByte, wchar_t* lpWideCharStr, int cchWideChar);
extern "C" __declspec(dllimport) int __stdcall WideCharToMultiByte(
    unsigned int CodePage, unsigned long dwFlags, const wchar_t* lpWideCharStr,
    int cchWideChar, char* lpMultiByteStr, int cbMultiByte,
    const char* lpDefaultChar, int* lpUsedDefaultChar);

extern "C" unsigned long __stdcall vox_GetModuleFileNameA(
    void* hModule, char* lpFilename, unsigned long nSize)
    __asm__("GetModuleFileNameA");

#ifndef CP_UTF8
#define CP_UTF8 65001
#endif
#ifndef CP_ACP
#define CP_ACP 0
#endif
#endif

// ============================================================
// 
// ============================================================
#ifdef _WIN32
static std::string ansiToUtf8(const std::string& s) {
    if (s.empty()) return s;
    int wlen = MultiByteToWideChar(CP_ACP, 0, s.c_str(), -1, nullptr, 0);
    if (wlen <= 0) return s;
    std::wstring wbuf(wlen, 0);
    MultiByteToWideChar(CP_ACP, 0, s.c_str(), -1, &wbuf[0], wlen);
    if (!wbuf.empty() && wbuf.back() == L'\0') wbuf.pop_back();

    int u8len = WideCharToMultiByte(CP_UTF8, 0, wbuf.c_str(), -1, nullptr, 0, nullptr, nullptr);
    if (u8len <= 0) return s;
    std::string ubuf(u8len, 0);
    WideCharToMultiByte(CP_UTF8, 0, wbuf.c_str(), -1, &ubuf[0], u8len, nullptr, nullptr);
    if (!ubuf.empty() && ubuf.back() == '\0') ubuf.pop_back();
    return ubuf;
}

static std::string utf8_to_ansi(const std::string& utf8) {
    if (utf8.empty()) return "";
    int wlen = MultiByteToWideChar(CP_UTF8, 0, utf8.c_str(), -1, NULL, 0);
    if (wlen == 0) return "";
    std::wstring wstr(wlen, 0);
    MultiByteToWideChar(CP_UTF8, 0, utf8.c_str(), -1, &wstr[0], wlen);
    if (!wstr.empty() && wstr.back() == L'\0') wstr.pop_back();

    int alen = WideCharToMultiByte(CP_ACP, 0, wstr.c_str(), -1, NULL, 0, NULL, NULL);
    if (alen == 0) return "";
    std::string astr(alen, 0);
    WideCharToMultiByte(CP_ACP, 0, wstr.c_str(), -1, &astr[0], alen, NULL, NULL);
    if (!astr.empty() && astr.back() == '\0') astr.pop_back();
    return astr;
}
#else
static std::string ansiToUtf8(const std::string& s) { return s; }
static std::string utf8_to_ansi(const std::string& s) { return s; }
#endif

// ============================================================
// ?
// ============================================================
#ifdef _WIN32
struct STARTUPINFOW;
struct PROCESS_INFORMATION;

extern "C" __declspec(dllimport) int __stdcall CreateProcessW(
    const wchar_t* lpApplicationName, wchar_t* lpCommandLine,
    void* lpProcessAttributes, void* lpThreadAttributes,
    int bInheritHandles, unsigned long dwCreationFlags,
    void* lpEnvironment, const wchar_t* lpCurrentDirectory,
    STARTUPINFOW* lpStartupInfo, PROCESS_INFORMATION* lpProcessInformation);

extern "C" __declspec(dllimport) unsigned long __stdcall WaitForSingleObject(
    void* hHandle, unsigned long dwMilliseconds);

extern "C" __declspec(dllimport) int __stdcall GetExitCodeProcess(
    void* hProcess, unsigned long* lpExitCode);

extern "C" __declspec(dllimport) int __stdcall CloseHandle(void* hObject);
extern "C" __declspec(dllimport) int __stdcall TerminateProcess(void* hProcess, unsigned int uExitCode);
extern "C" __declspec(dllimport) unsigned long __stdcall GetCurrentProcessId();

struct STARTUPINFOW {
    unsigned long cb;
    wchar_t* lpReserved;
    wchar_t* lpDesktop;
    wchar_t* lpTitle;
    unsigned long dwX, dwY, dwXSize, dwYSize, dwXCountChars, dwYCountChars, dwFillAttribute, dwFlags;
    unsigned short wShowWindow, cbReserved2;
    unsigned char* lpReserved2;
    void* hStdInput, *hStdOutput, *hStdError;
};
struct PROCESS_INFORMATION {
    void* hProcess;
    void* hThread;
    unsigned long dwProcessId;
    unsigned long dwThreadId;
};
#endif

// ============================================================
// ?
// ============================================================
static bool g_color_enabled = false;

static bool init_console_color() {
#ifdef _WIN32
    SetConsoleOutputCP(65001);
    void* hOut = GetStdHandle((unsigned long)-11);
    if (!hOut || hOut == (void*)-1) return false;
    unsigned long mode = 0;
    if (!GetConsoleMode(hOut, &mode)) return false;
    if (!SetConsoleMode(hOut, mode | 0x0004)) return false;
    return true;
#else
    return true;
#endif
}

// ============================================================
// ?
// ============================================================
namespace fs = std::filesystem;

static const char* VOX_VERSION = "2.4.1";
// ?ABImanifest ?"abi" ?
static const int VOX_EXTENSION_ABI = 1;
static std::vector<std::string> g_extraSearchDirs;
static std::vector<std::string> g_programArgs;  // arguments passed to the Vox program by `vox run`
static int g_errorLimit = 50;

// ??C++20?string ?
static inline std::string to_str(const fs::path& p) {
    auto u8 = p.u8string();
    return std::string(u8.begin(), u8.end());
}

static inline fs::path u8Path(const std::string& s) {
#ifdef _WIN32
    return fs::path(reinterpret_cast<const char8_t*>(s.c_str()));
#else
    return fs::path(s);
#endif
}

// Windows ?'\' ?E:\"?
// ?"E:\" ?
static inline std::string quoteArg(const std::string& s) {
    std::string out = "\"";
    for (char c : s) {
        if (c == '"') out += "\\\"";
        else out += c;
    }
    if (!s.empty() && s.back() == '\\') out += '\\';
    out += "\"";
    return out;
}

// ============================================================================
//  --nowarning ?Parser ]1?
// ============================================================================
static bool g_noWarning  = false;
static fs::path g_vox_runtime_dir;
static bool g_keepGoing  = false;    // ??run ?

// allowKeepGoing?run ?true
static void voxApplyParserFlags(Parser& p, bool allowKeepGoing){
    p.isWarning = !g_noWarning;
    if (allowKeepGoing) p.keepGoing = g_keepGoing;
}

// ============================================================
// ?
// ============================================================
static fs::path exeDir(){
#ifdef _WIN32
    char buf[MAX_PATH];
    unsigned long n = vox_GetModuleFileNameA(nullptr, buf, MAX_PATH);
    if (n > 0 && n < MAX_PATH){
        return fs::path(ansiToUtf8(std::string(buf, n))).parent_path();
    }
    return fs::current_path();
#else
    std::error_code ec;
    auto p = fs::canonical("/proc/self/exe", ec);
    if (!ec) return p.parent_path();
    return fs::current_path();
#endif
}

static fs::path configPath(){
    return exeDir() / "vox.config";
}

// ----  ----
static std::map<std::string, std::string> readConfig() {
    std::map<std::string, std::string> config;
    std::ifstream in(configPath());
    if (!in) return config;
    std::string line;
    while (std::getline(in, line)) {
        auto pos = line.find('=');
        if (pos != std::string::npos) {
            std::string k = line.substr(0, pos);
            std::string v = line.substr(pos + 1);
            while(!k.empty() && isspace((unsigned char)k.back())) k.pop_back();
            while(!v.empty() && isspace((unsigned char)v.front())) v.erase(v.begin());
            while(!v.empty() && isspace((unsigned char)v.back())) v.pop_back();
            config[k] = v;
        }
    }
    return config;
}

static bool writeConfig(const std::map<std::string, std::string>& config) {
    std::ofstream out(configPath(), std::ios::trunc);
    if (!out) return false;
    for (const auto& kv : config) {
        out << kv.first << "=" << kv.second << "\n";
    }
    return true;
}

static std::string voxTrimDeveloperPart(std::string s) {
    while (!s.empty() && std::isspace(static_cast<unsigned char>(s.front()))) s.erase(s.begin());
    while (!s.empty() && std::isspace(static_cast<unsigned char>(s.back()))) s.pop_back();
    if (s.size() >= 2 && ((s.front() == '\'' && s.back() == '\'') ||
                          (s.front() == '"' && s.back() == '"'))) {
        s = s.substr(1, s.size() - 2);
        while (!s.empty() && std::isspace(static_cast<unsigned char>(s.front()))) s.erase(s.begin());
        while (!s.empty() && std::isspace(static_cast<unsigned char>(s.back()))) s.pop_back();
    }
    return s;
}

// Accept both comma-separated names and the bracketed form users may copy from
// project metadata, e.g. `[WatermelonCode, People]`.
static std::vector<std::string> voxSplitDeveloperNames(const std::string& raw) {
    std::string s = voxTrimDeveloperPart(raw);
    if (s.size() >= 2 && s.front() == '[' && s.back() == ']') {
        s = s.substr(1, s.size() - 2);
    }
    std::vector<std::string> names;
    std::string cur;
    // Split on ASCII comma/semicolon.  Chinese commas are normalized first.
    const std::string input = s;
    s.clear();
    for (std::size_t i = 0; i < input.size(); ++i) {
        unsigned char c = static_cast<unsigned char>(input[i]);
        if (c == '\xEF' && i + 2 < input.size() &&
            static_cast<unsigned char>(input[i + 1]) == 0xBC &&
            static_cast<unsigned char>(input[i + 2]) == 0x8C) {
            s += ',';
            i += 2;
        } else if (c == '\xE3' && i + 2 < input.size() &&
                   static_cast<unsigned char>(input[i + 1]) == 0x80 &&
                   static_cast<unsigned char>(input[i + 2]) == 0x81) {
            s += ',';
            i += 2;
        } else {
            s += input[i];
        }
    }
    for (char c : s) {
        if (c == ',' || c == ';') {
            std::string item = voxTrimDeveloperPart(cur);
            if (!item.empty()) names.push_back(item);
            cur.clear();
        } else {
            cur += c;
        }
    }
    std::string item = voxTrimDeveloperPart(cur);
    if (!item.empty()) names.push_back(item);
    return names;
}

static std::string voxJoinDeveloperNames(const std::vector<std::string>& names) {
    std::string out;
    for (std::size_t i = 0; i < names.size(); ++i) {
        if (i > 0) out += ", ";
        out += names[i];
    }
    return out;
}

static fs::path getMinGWRoot() {
    auto c = readConfig();
    if (c.count("mingw")) return fs::path(c["mingw"]);
    return {};
}

static const char* exeSuffix() {
#ifdef _WIN32
    return ".exe";
#else
    return "";
#endif
}

// ? lldMinGW  lld.exe?ld.lld.exe?
//   ?ld.lld.exe ?-B ?g++ 11?
static std::string vox_lld_link_flags(const fs::path& gxx) {
#if defined(_WIN32)
    std::error_code ec;
    fs::path dir = gxx.parent_path();
    if (fs::exists(dir / ("ld.lld" + std::string(exeSuffix())), ec)) {
        return " -fuse-ld=lld";
    }
    fs::path lld = dir / ("lld" + std::string(exeSuffix()));
    if (!fs::exists(lld, ec)) return "";
    fs::path cache = fs::temp_directory_path(ec) / "vox_cache" / "lld";
    fs::create_directories(cache, ec);
    fs::path dst = cache / ("ld.lld" + std::string(exeSuffix()));
    if (!fs::exists(dst, ec)) {
        fs::copy_file(lld, dst, fs::copy_options::overwrite_existing, ec);
        if (ec) return "";
    }
    return " -B \"" + to_str(cache) + "\" -fuse-ld=lld";
#else
    (void)gxx;
    return "";
#endif
}

// ??vox_modules.cpp ?namespace 17
static std::vector<std::string> vox_split_module_chunks(const std::string& src) {
    std::vector<std::size_t> starts;
    std::size_t pos = 0;
    while ((pos = src.find("\nnamespace ", pos)) != std::string::npos) {
        std::size_t ns = pos + 11;
        if (ns < src.size() && (std::isalpha((unsigned char)src[ns]) || src[ns] == '_')) {
            starts.push_back(pos + 1);
        }
        pos += 10;
    }
    if (starts.empty()) return { src };
    std::string preamble = src.substr(0, starts[0]);
    std::vector<std::string> out;
    std::string windowChunk;   // window ?stb ?TU
    for (std::size_t i = 0; i < starts.size(); ++i) {
        std::size_t end = (i + 1 < starts.size()) ? starts[i + 1] : src.size();
        std::string block = src.substr(starts[i], end - starts[i]);
        std::size_t nb = block.find("namespace ");
        std::size_t brace = block.find('{', nb == std::string::npos ? 0 : nb);
        std::string nsName = (nb == std::string::npos) ? "" :
            block.substr(nb + 10, brace == std::string::npos ? 0 : brace - (nb + 10));
        while (!nsName.empty() && std::isspace((unsigned char)nsName.back())) nsName.pop_back();
        if (nsName.rfind("vox_mod_Code_window", 0) == 0) windowChunk += block;
        else out.push_back(preamble + block);
    }
    if (!windowChunk.empty()) out.push_back(preamble + windowChunk);
    return out;
}

static fs::path findInPath(const std::string& name) {
    const char* pathEnv = std::getenv("PATH");
    if (!pathEnv) return {};
#ifdef _WIN32
    const char sep = ';';
#else
    const char sep = ':';
#endif
    std::string path(pathEnv);
    std::size_t start = 0;
    while (start <= path.size()) {
        std::size_t end = path.find(sep, start);
        std::string dir = (end == std::string::npos)
                        ? path.substr(start)
                        : path.substr(start, end - start);
        if (!dir.empty()) {
            fs::path p = fs::path(dir) / name;
            std::error_code ec;
            if (fs::exists(p, ec) && fs::is_regular_file(p, ec)) return p;
        }
        if (end == std::string::npos) break;
        start = end + 1;
    }
    return {};
}

static fs::path gxxPath(){
    fs::path root = getMinGWRoot();
    if (!root.empty()) {
#ifdef _WIN32
        fs::path p = root / "bin" / "g++.exe";
        if (fs::exists(p)) return p;
        p = root / "g++.exe";
        if (fs::exists(p)) return p;
#else
        fs::path p = root / "bin" / "g++";
        if (fs::exists(p)) return p;
        p = root / "g++";
        if (fs::exists(p)) return p;
#endif
    }

    fs::path localRoot = exeDir() / "mingw64";
#ifdef _WIN32
    fs::path p = localRoot / "bin" / "g++.exe";
    if (fs::exists(p)) return p;
    p = localRoot / "g++.exe";
    if (fs::exists(p)) return p;
#else
    fs::path p = localRoot / "bin" / "g++";
    if (fs::exists(p)) return p;
    p = localRoot / "g++";
    if (fs::exists(p)) return p;
#endif
    for (const char* name : {"g++", "clang++", "c++"}) {
        fs::path p = findInPath(std::string(name) + exeSuffix());
        if (!p.empty()) return p;
    }
    return {};
}

// ============================================================
// ?
// ============================================================
static std::string readFileText(const fs::path& p){
    std::ifstream in(p, std::ios::in | std::ios::binary);
    if (!in) return "";
    std::ostringstream ss;
    ss << in.rdbuf();
    return ss.str();
}

// 
static void run_process_async(const std::string& command) {
#ifdef _WIN32
    int wlen = MultiByteToWideChar(CP_UTF8, 0, command.c_str(), -1, NULL, 0);
    std::wstring wcmd(wlen, 0);
    MultiByteToWideChar(CP_UTF8, 0, command.c_str(), -1, &wcmd[0], wlen);
    STARTUPINFOW si = {0}; si.cb = sizeof(si);
    PROCESS_INFORMATION pi = {0};
    if (CreateProcessW(NULL, &wcmd[0], NULL, NULL, 1, 0, NULL, NULL, &si, &pi)) {
        CloseHandle(pi.hProcess); CloseHandle(pi.hThread);
    }
#else
    std::thread([command](){ std::system((command + " &").c_str()); }).detach();
#endif
}

//  %TEMP%\vox_cache?VOX_CACHE_DIR  RAM ?SSD
static fs::path vox_cache_root() {
    const char* d = std::getenv("VOX_CACHE_DIR");
    if (d && *d) return fs::path(d);
    return fs::temp_directory_path() / "vox_cache";
}

static std::string vox_quote_program_arg(const std::string& arg) {
#ifdef _WIN32
    if (arg.empty()) return "\"\"";
    bool needQuote = false;
    for (char c : arg) if (c == ' ' || c == '\t' || c == '"' || c == '\n') { needQuote = true; break; }
    if (!needQuote) return arg;
    std::string out = "\"";
    std::size_t backslashes = 0;
    for (char c : arg) {
        if (c == '\\') { ++backslashes; }
        else if (c == '"') {
            out.append(backslashes * 2 + 1, '\\');
            out += '"';
            backslashes = 0;
        } else {
            out.append(backslashes, '\\');
            backslashes = 0;
            out += c;
        }
    }
    out.append(backslashes * 2, '\\');
    out += '"';
    return out;
#else
    std::string out = "'";
    for (char c : arg) {
        if (c == '\'') out += "'\\''";
        else out += c;
    }
    out += "'";
    return out;
#endif
}

static std::string vox_program_args_cmdline() {
    std::string r;
    for (const auto& arg : g_programArgs) {
        r += ' ';
        r += vox_quote_program_arg(arg);
    }
    return r;
}

static int run_process(const std::string& cmd,
                       const fs::path& workingDir = fs::path(),
                       const fs::path& prependPath = fs::path()) {
#ifdef _WIN32
    int wlen = MultiByteToWideChar(CP_UTF8, 0, cmd.c_str(), -1, NULL, 0);
    if (wlen <= 0) {
        std::cerr << "[vox] CreateProcessW failed for command: "
              << cmd << "\n";
        return -1;
    }
    std::wstring wcmd(wlen, 0);
    MultiByteToWideChar(CP_UTF8, 0, cmd.c_str(), -1, &wcmd[0], wlen);

    std::wstring wdir;
    if (!workingDir.empty()) {
        std::string d = to_str(workingDir);
        int wdlen = MultiByteToWideChar(CP_UTF8, 0, d.c_str(), -1, NULL, 0);
        if (wdlen > 0) {
            wdir.resize(wdlen);
            MultiByteToWideChar(CP_UTF8, 0, d.c_str(), -1, &wdir[0], wdlen);
            if (!wdir.empty() && wdir.back() == L'\0') wdir.pop_back();
        }
    }

    STARTUPINFOW si = {0};
    si.cb = sizeof(si);
    PROCESS_INFORMATION pi = {0};

    std::wstring originalPath;
    bool pathChanged = false;

    if (!prependPath.empty()) {
        std::string prefixUtf8 = to_str(prependPath);
        int prefixLen = MultiByteToWideChar(CP_UTF8, 0, prefixUtf8.c_str(), -1, NULL, 0);

        if (prefixLen > 0) {
            std::wstring prefixWide(prefixLen, L'\0');
            MultiByteToWideChar(CP_UTF8, 0, prefixUtf8.c_str(), -1, &prefixWide[0], prefixLen);
            prefixWide.pop_back();

            unsigned long pathLen = GetEnvironmentVariableW(L"PATH", NULL, 0);
            if (pathLen > 0) {
                std::vector<wchar_t> pathBuffer(pathLen);
                GetEnvironmentVariableW(L"PATH", pathBuffer.data(), pathLen);
                originalPath.assign(pathBuffer.data());
            }

            std::wstring newPath = prefixWide;
            if (!originalPath.empty()) newPath += L";" + originalPath;

            pathChanged = SetEnvironmentVariableW(L"PATH", newPath.c_str()) != 0;
        }
    }

    int started = CreateProcessW(NULL, &wcmd[0], NULL, NULL, 0, 0, NULL, wdir.empty() ? NULL : wdir.c_str(), &si, &pi);

    if (pathChanged) {
        SetEnvironmentVariableW(L"PATH", originalPath.empty() ? NULL : originalPath.c_str());
    }

    if (started) {
        WaitForSingleObject(pi.hProcess, (unsigned long)-1);
        unsigned long exitCode = 0;
        GetExitCodeProcess(pi.hProcess, &exitCode);
        CloseHandle(pi.hProcess);
        CloseHandle(pi.hThread);
        return (int)exitCode;
    }

    return -1;
#else
    std::string full = cmd;
    if (!workingDir.empty()) {
        full = "cd \"" + to_str(workingDir) + "\" && " + cmd;
    }
    return std::system(full.c_str());
#endif
}

// ============================================================
// 
// ============================================================
// ? TU1?/ app ?compile 
static int vox_compile_workers() {
    const char* e = std::getenv("VOX_JOBS");
    if (e && *e) { int n = std::atoi(e); if (n > 0) return n; }
    unsigned n = std::thread::hardware_concurrency();
    if (n < 2) n = 2;
    if (n > 8) n = 8;
    return (int)n;
}

struct VoxCompileJob {
    std::filesystem::path cpp;
    std::filesystem::path obj;
    std::string extraFlags;
};

static bool vox_compile_jobs_parallel(const std::vector<VoxCompileJob>& jobs,
                                      const std::filesystem::path& gxx,
                                      const std::string& pchFlags,
                                      const std::string& includeFlags,
                                      int maxWorkers,
                                      const std::string& errMsg,
                                      std::string& errOut) {
    if (jobs.empty()) return true;
    if (maxWorkers < 1) maxWorkers = 1;
    if ((std::size_t)maxWorkers > jobs.size()) maxWorkers = (int)jobs.size();
    std::atomic<std::size_t> next{0};
    std::atomic<int> failed{0};
    auto worker = [&]() {
        for (;;) {
            std::size_t i = next.fetch_add(1);
            if (i >= jobs.size()) break;
            const auto& j = jobs[i];
            std::string cmd = "\"" + to_str(gxx) + "\" -std=c++20 " + pchFlags + includeFlags
                            + j.extraFlags
                            + " -c \"" + to_str(j.cpp) + "\" -o \"" + to_str(j.obj) + "\"";
            if (run_process(cmd) != 0) { failed.store(1); return; }
        }
    };
    std::vector<std::thread> threads;
    for (int k = 0; k < maxWorkers; ++k) threads.emplace_back(worker);
    for (auto& t : threads) t.join();
    if (failed.load()) { errOut = errMsg; return false; }
    return true;
}

struct MetaData {
    std::string name = "ProjectName";
    std::string version = "1.0.0";
    std::string companyName = "unknown";
    std::string companyUrl = "unknown";
    std::string icon = "";
    std::string note = "project";
    std::vector<std::string> developers;
    std::string targetSystem = "";
};

struct ProjectConfig {
    MetaData meta;
    fs::path rootDir;
};

static std::string getJsonStr(const std::string& content, const std::string& key) {
    std::regex re("\"" + key + "\"\\s*:\\s*\"([^\"]*)\"", std::regex_constants::icase);
    std::smatch match;
    if (std::regex_search(content, match, re)) {
        return match[1].str();
    }
    return "";
}

static std::vector<std::string> getJsonStrArray(const std::string& content, const std::string& key) {
    std::vector<std::string> res;
    std::regex re("\"" + key + "\"\\s*:\\s*\\[([^\\]]*)\\]", std::regex_constants::icase);
    std::smatch match;
    if (std::regex_search(content, match, re)) {
        std::string arrayContent = match[1].str();
        std::regex strRe("\"([^\"]*)\"");
        auto begin = std::sregex_iterator(arrayContent.begin(), arrayContent.end(), strRe);
        auto end = std::sregex_iterator();
        for (auto it = begin; it != end; ++it) {
            res.push_back((*it)[1].str());
        }
    }
    return res;
}

static std::string getJsonObjectText(const std::string& content, const std::string& key) {
    std::regex re("\"" + key + "\"\\s*:\\s*\\{", std::regex_constants::icase);
    std::smatch match;
    if (!std::regex_search(content, match, re)) return "";
    std::size_t open = static_cast<std::size_t>(match.position() + match.length() - 1);
    int depth = 0;
    bool inString = false;
    bool escape = false;
    for (std::size_t i = open; i < content.size(); ++i) {
        char c = content[i];
        if (inString) {
            if (escape) escape = false;
            else if (c == '\\') escape = true;
            else if (c == '"') inString = false;
            continue;
        }
        if (c == '"') { inString = true; continue; }
        if (c == '{') { ++depth; continue; }
        if (c == '}') {
            --depth;
            if (depth == 0) return content.substr(open + 1, i - open - 1);
        }
    }
    return "";
}

static std::string currentPlatformKey() {
#if defined(_WIN32)
    return "windows";
#elif defined(__APPLE__)
    return "macos";
#else
    return "linux";
#endif
}

static int getJsonInt(const std::string& content, const std::string& key, int fallback = 0) {
    std::regex re("\"" + key + "\"\\s*:\\s*(-?[0-9]+)", std::regex_constants::icase);
    std::smatch match;
    if (std::regex_search(content, match, re)) {
        try { return std::stoi(match[1].str()); } catch (...) {}
    }
    return fallback;
}

static bool versionAtLeast(const std::string& required, const std::string& actual) {
    auto parse = [](std::string s) {
        std::vector<int> parts;
        if (!s.empty() && s[0] == 'v') s.erase(s.begin());
        std::stringstream ss(s);
        std::string part;
        while (std::getline(ss, part, '.')) {
            try { parts.push_back(std::stoi(part)); }
            catch (...) { parts.push_back(0); }
        }
        return parts;
    };
    auto req = parse(required);
    auto act = parse(actual);
    std::size_t n = std::max(req.size(), act.size());
    for (std::size_t i = 0; i < n; ++i) {
        int r = i < req.size() ? req[i] : 0;
        int a = i < act.size() ? act[i] : 0;
        if (a > r) return true;
        if (a < r) return false;
    }
    return true;
}

static std::vector<std::string> getManifestArray(const std::string& manifest,
                                                 const std::string& key,
                                                 const std::string& platform) {
    std::vector<std::string> result = getJsonStrArray(manifest, key);
    std::string platformObject = getJsonObjectText(manifest, "platform");
    if (!platformObject.empty()) {
        std::string platformSection = getJsonObjectText(platformObject, platform);
        if (!platformSection.empty()) {
            auto extra = getJsonStrArray(platformSection, key);
            result.insert(result.end(), extra.begin(), extra.end());
        }
    }
    return result;
}

struct ExtensionManifest {
    fs::path root;
    std::vector<std::string> include;
    std::vector<std::string> lib;
    std::vector<std::string> link;
    std::vector<std::string> sources;
};

static void scanExtensionVendor(const fs::path& vendorDir,
                                std::set<fs::path>& includePaths,
                                std::set<fs::path>& libPaths,
                                std::set<std::string>& libNames) {
    std::error_code ec;
    if (!fs::is_directory(vendorDir, ec)) return;
    auto addLib = [&](const fs::path& dir) {
        if (!fs::is_directory(dir, ec)) return;
        libPaths.insert(dir);
        for (const auto& f : fs::directory_iterator(dir, ec)) {
            if (!f.is_regular_file(ec)) continue;
            std::string name = to_str(f.path().filename());
            if (name.size() > 2 && name.rfind("lib", 0) == 0 &&
                name.size() > 6 && name.substr(name.size() - 2) == ".a") {
                libNames.insert(name.substr(3, name.size() - 5));
            }
        }
    };
    auto addInclude = [&](const fs::path& dir) {
        if (fs::is_directory(dir, ec)) includePaths.insert(dir);
    };
    addInclude(vendorDir / "include");
    addLib(vendorDir / "lib");
    for (const auto& child : fs::directory_iterator(vendorDir, ec)) {
        if (!child.is_directory(ec)) continue;
        addInclude(child.path() / "include");
        addLib(child.path() / "lib");
    }
}

static bool scanExtensionManifests(const fs::path& runtimeDir,
                                   std::set<fs::path>& includePaths,
                                   std::set<fs::path>& libPaths,
                                   std::set<std::string>& libNames,
                                   std::vector<fs::path>& extensionSources,
                                   std::string& error) {
    // Lib/Code -> Lib/extension
    fs::path extRoot = runtimeDir.parent_path() / "extension";
    std::error_code ec;
    if (!fs::is_directory(extRoot, ec)) return true;

    std::set<std::string> seenSources;
    for (const auto& entry : fs::directory_iterator(extRoot, ec)) {
        if (ec) break;
        if (!entry.is_directory(ec)) continue;
        fs::path root = entry.path();
        fs::path manifestPath = root / "vox.json";
        if (!fs::is_regular_file(manifestPath, ec)) continue;

        std::string manifest = readFileText(manifestPath);
        if (manifest.empty()) continue;

        ExtensionManifest m;
        m.root = root;
        std::string platform = currentPlatformKey();

        std::string requiredVox = getJsonStr(manifest, "vox");
        if (!requiredVox.empty()) {
            while (!requiredVox.empty() && std::isspace(static_cast<unsigned char>(requiredVox[0]))) {
                requiredVox.erase(requiredVox.begin());
            }
            if (requiredVox.rfind(">=", 0) == 0) {
                requiredVox.erase(0, 2);
                while (!requiredVox.empty() && std::isspace(static_cast<unsigned char>(requiredVox[0]))) {
                    requiredVox.erase(requiredVox.begin());
                }
            }
            if (!versionAtLeast(requiredVox, VOX_VERSION)) {
                error = "extension '" + to_str(root.filename()) + "' requires Vox >= " +
                        requiredVox + " (current " + VOX_VERSION + ")";
                return false;
            }
        }
        int abi = getJsonInt(manifest, "abi", VOX_EXTENSION_ABI);
        if (abi != VOX_EXTENSION_ABI) {
            error = "extension '" + to_str(root.filename()) + "' ABI " + std::to_string(abi) +
                    " is incompatible with compiler ABI " + std::to_string(VOX_EXTENSION_ABI);
            return false;
        }

        m.include = getManifestArray(manifest, "include", platform);
        m.lib = getManifestArray(manifest, "lib", platform);
        m.link = getManifestArray(manifest, "link", platform);
        m.sources = getManifestArray(manifest, "sources", platform);

        // 111?include/ ?lib/ ?
        if (m.include.empty() && fs::is_directory(root / "include", ec)) {
            m.include.push_back("include");
        }
        if (m.lib.empty() && fs::is_directory(root / "lib", ec)) {
            m.lib.push_back("lib");
        }

        for (const auto& rel : m.include) {
            fs::path p = root / u8Path(rel);
            if (fs::is_directory(p, ec)) includePaths.insert(p);
        }
        for (const auto& rel : m.lib) {
            fs::path p = root / u8Path(rel);
            if (fs::is_directory(p, ec)) libPaths.insert(p);
        }
        for (const auto& name : m.link) libNames.insert(name);
        for (const auto& rel : m.sources) {
            fs::path p = root / u8Path(rel);
            if (!fs::is_regular_file(p, ec)) continue;
            std::string key = p.string();
            if (seenSources.insert(key).second) extensionSources.push_back(p);
        }

        //  + ?vendor ?
        scanExtensionVendor(root / "vendor", includePaths, libPaths, libNames);
        scanExtensionVendor(root / "vendor" / platform, includePaths, libPaths, libNames);
    }
    return true;
}

static ProjectConfig loadProjectConfig(const fs::path& sourceDir) {
    ProjectConfig pc;
    
    // 1. ?
    fs::path current = sourceDir;
    while (!current.empty() && current != current.root_path()) {
        if (fs::exists(current / "vox.json") || fs::exists(current / "vox.toml")) {
            pc.rootDir = current;
            break;
        }
        current = current.parent_path();
    }

    // 2. 
    if (pc.rootDir.empty()) {
        current = fs::current_path();
        while (!current.empty() && current != current.root_path()) {
            if (fs::exists(current / "vox.json") || fs::exists(current / "vox.toml")) {
                pc.rootDir = current;
                break;
            }
            current = current.parent_path();
        }
    }

    // 3. 117?root
    if (pc.rootDir.empty()) {
        pc.rootDir = fs::current_path();
    }

    // 1. 1?config ?
    auto gConfig = readConfig();
    if (gConfig.count("company-name")) pc.meta.companyName = gConfig["company-name"];
    if (gConfig.count("company-url")) pc.meta.companyUrl = gConfig["company-url"];
    if (gConfig.count("developers")) {
        for (const auto& item : voxSplitDeveloperNames(gConfig["developers"])) {
            if (!item.empty()) pc.meta.developers.push_back(item);
        }
    }

    // 2. ?vox.json ?
    fs::path jsonPath = pc.rootDir / "vox.json";
    if (fs::exists(jsonPath)) {
        std::string content = readFileText(jsonPath);
        std::string name = getJsonStr(content, "name");
        if (!name.empty()) pc.meta.name = name;
        std::string version = getJsonStr(content, "version");
        if (!version.empty()) pc.meta.version = version;
        std::string comp = getJsonStr(content, "companyName");
        if (!comp.empty()) pc.meta.companyName = comp;
        std::string url = getJsonStr(content, "companyUrl");
        if (!url.empty()) pc.meta.companyUrl = url;
        std::string icon = getJsonStr(content, "icon");
        if (!icon.empty()) pc.meta.icon = icon;
        std::string note = getJsonStr(content, "Note");
        if (!note.empty()) pc.meta.note = note;
        auto devs = getJsonStrArray(content, "Developers");
        if (!devs.empty()) pc.meta.developers = devs;
    }

    // 3. ?vox.toml ?
    fs::path tomlPath = pc.rootDir / "vox.toml";
    if (fs::exists(tomlPath)) {
        std::string content = readFileText(tomlPath);
        auto getTomlStr = [&](const std::string& key) -> std::string {
            std::regex re(key + "\\s*=\\s*\"([^\"]*)\"");
            std::smatch match;
            if (std::regex_search(content, match, re)) return match[1].str();
            return "";
        };
        std::string name = getTomlStr("name");
        if (!name.empty()) pc.meta.name = name;
        std::string comp = getTomlStr("companyName");
        if (!comp.empty()) pc.meta.companyName = comp;
        std::string note = getTomlStr("Note");
        if (!note.empty()) pc.meta.note = note;
    }

    return pc;
}

// ============================================================
// ?PCH
// ============================================================
static fs::path vox_split_dir(const fs::path& fallback) {
    const char* d = std::getenv("VOX_SPLIT_DIR");
    return (d && *d) ? fs::path(d) : fallback;
}

static unsigned long long vox_fnv1a(const std::string& s,
                                   unsigned long long h = 1469598103934665603ull) {
    for (unsigned char c : s) {
        h ^= (unsigned long long)c;
        h *= 1099511628211ull;
    }
    return h;
}

static unsigned long long vox_fnv1a_u64(unsigned long long v,
                                        unsigned long long h) {
    for (int i = 0; i < 8; ++i) {
        h ^= (v >> (i * 8)) & 0xffull;
        h *= 1099511628211ull;
    }
    return h;
}

static std::string vox_hex64(unsigned long long v) {
    char buf[32];
    std::snprintf(buf, sizeof(buf), "%016llx", v);
    return std::string(buf);
}

// ?Lib "??.v / .h S?PCH ?
static unsigned long long vox_lib_stamp_hash(const fs::path& runtimeDir) {
    unsigned long long h = 1469598103934665603ull;
    std::error_code ec;
    fs::recursive_directory_iterator it(runtimeDir, ec), end;
    if (ec) return h;

    for (; it != end; it.increment(ec)) {
        if (ec) break;
        const fs::path& p = it->path();
        std::string ps = p.string();
        if (ps.find("vendor") != std::string::npos) continue;
        if (!it->is_regular_file(ec)) continue;

        h = vox_fnv1a(ps, h);
        h = vox_fnv1a_u64((unsigned long long)fs::file_size(p, ec), h);
        auto t = fs::last_write_time(p, ec);
        h = vox_fnv1a_u64((unsigned long long)t.time_since_epoch().count(), h);
    }
    return h;
}

// ?PCH 1V?
static void vox_prune_pch_dir(const fs::path& dir, std::size_t keep) {
    std::error_code ec;
    std::vector<fs::directory_entry> files;
    for (auto& e : fs::directory_iterator(dir, ec)) {
        if (ec) return;
        if (e.is_regular_file(ec)) files.push_back(e);
    }
    if (files.size() <= keep) return;

    std::sort(files.begin(), files.end(),
              [](const fs::directory_entry& a, const fs::directory_entry& b) {
                  std::error_code e1, e2;
                  return fs::last_write_time(a, e1) < fs::last_write_time(b, e2);
              });
    for (std::size_t i = 0; i + keep < files.size(); ++i) {
        fs::remove(files[i].path(), ec);
    }
}

// ?VOX_TIMING=1 ?--hot 
static bool vox_timing_on() {
    const char* e = std::getenv("VOX_TIMING");
    return e && *e && e[0] != '0';
}
static double vox_lap(std::chrono::steady_clock::time_point& t) {
    auto now = std::chrono::steady_clock::now();
    double s = std::chrono::duration<double>(now - t).count();
    t = now;
    return s;
}

// ============================================================
// compileToExe
// ============================================================
static bool g_vox_build_progress = false;
static std::chrono::steady_clock::time_point g_vox_build_progress_start;
static void voxBuildProgress(const std::string& step) {
    if (!g_vox_build_progress) return;
    double secs = std::chrono::duration<double>(
        std::chrono::steady_clock::now() - g_vox_build_progress_start).count();
    char elapsed[48];
    std::snprintf(elapsed, sizeof(elapsed), "%.2fs", secs);
    std::cout << "[vox build] " << step << " (" << elapsed << ")\n" << std::flush;
}

static bool compileToExe(const std::string& generated,
                         const fs::path& outExe,
                         const fs::path& includeDir,
                         const std::vector<std::string>& searchDirs,
                         std::string& errOut,
                         bool verbose,
                         bool copyDlls,
                         bool guiMode,
                         bool optimize,
                         bool standalone,
                         const ProjectConfig& pc,
                         bool debug,
                         bool copyRuntimeDlls) {
    voxBuildProgress("  Checking build cache");

    // 1. 
    fs::path cacheExe;
    bool skipCompile = false;
    if (!debug) {
        std::string hashData = generated;
        hashData += (optimize ? "|opt=O2" : "|opt=O0");
        hashData += (guiMode ? "|gui" : "|console");
        hashData += "|v1.8.0";
        hashData += "|" + pc.meta.companyName + pc.meta.version + pc.meta.icon + pc.meta.note + pc.meta.targetSystem;

        std::hash<std::string> hasher;
        size_t codeHash = hasher(hashData);

        fs::path cacheDir = vox_cache_root();
        fs::create_directories(cacheDir);
        cacheExe = cacheDir / (std::to_string(codeHash) + exeSuffix());

        if (fs::exists(cacheExe)) {
            std::error_code ec;
            fs::copy_file(cacheExe, outExe, fs::copy_options::overwrite_existing, ec);
            if (!ec) {
                if (verbose) std::cout << "[Cache hit] Using cached binary for Hash " << codeHash << std::endl;
                voxBuildProgress("  Using cached executable");
                skipCompile = true;
            }
        }
    }

    // 2.  cpp
    std::srand(static_cast<unsigned>(std::time(nullptr)));
    fs::path tmpDir = fs::temp_directory_path();
    fs::path tmpCpp = tmpDir / ("vox_" + std::to_string(std::rand()) + ".cpp");

    if (!skipCompile) {
        voxBuildProgress("  Writing generated C++ source");
        std::ofstream out(tmpCpp);
        if (!out){
            errOut = "Cannot write " + to_str(tmpCpp);
            return false;
        }
        out << generated;
    }

    // 3. ?g++ ?runtime
    fs::path gxx = gxxPath();
    if (gxx.empty() || !fs::exists(gxx)){
        errOut = "Error: g++ compiler not found.";
        std::error_code ec; fs::remove(tmpCpp, ec);
        return false;
    }

    auto findCodeDir = [](const fs::path& base) -> fs::path {
        fs::path candidate = base / "Code";
        if (fs::exists(candidate / "vox_runtime.h")) return candidate;
        return fs::path();
    };

    fs::path runtimeDir;
    for (const auto& d : searchDirs){
        fs::path r = findCodeDir(fs::path(d));
        if (!r.empty()){ runtimeDir = r; break; }
    }
    if (runtimeDir.empty()) runtimeDir = findCodeDir(exeDir());
    if (runtimeDir.empty()) runtimeDir = findCodeDir(fs::current_path());
    g_vox_runtime_dir = runtimeDir;

    if (runtimeDir.empty()){
        errOut = "Cannot find 'Code/' directory (vox_runtime.h not found).";
        std::error_code ec; fs::remove(tmpCpp, ec);
        return false;
    }

    voxBuildProgress("  Preparing runtime and dependencies");
    // Lib/Code ??UI ABI ?
    {
        fs::path stampFile = vox_cache_root() / ".libstamp";
        std::string stamp = vox_hex64(vox_lib_stamp_hash(runtimeDir));
        std::string oldStamp;
        if (fs::exists(stampFile)) oldStamp = readFileText(stampFile);
        if (oldStamp != stamp) {
            std::error_code ec;
            fs::remove_all(vox_cache_root() / "modules", ec);
            fs::remove_all(vox_cache_root() / "pch", ec);
            fs::create_directories(vox_cache_root(), ec);
            std::ofstream sf(stampFile, std::ios::binary);
            sf << stamp;
        }
    }

    // ?1String ?size()/substr() 1?
    //   vox_runtime.h ?/ PCH / DLL ?
    unsigned long long rtHash = vox_fnv1a(
        readFileText(runtimeDir / "vox_runtime.h"), 1469598103934665603ull);
    // ?Lib/Code  voxWindowFor.h?
    //   ?
    for (const char* rel : { "fileFor.h", "window/voxWindowFor.h", "voxWindowFor.h", "debugFor.cpp" }) {
        fs::path hp = runtimeDir / rel;
        if (fs::exists(hp)) rtHash = vox_fnv1a(readFileText(hp), rtHash);
    }

    // 4. 
    std::string opFalg = optimize ? "-O2" : "-O0";
    if (!optimize) {
        opFalg += " -fno-stack-protector -fno-omit-frame-pointer -fno-threadsafe-statics";
    }
    
    // ?PCH flags?PCH D?
    std::string pchFlags = opFalg;
#if defined(_WIN32) || defined(__linux__) || defined(__APPLE__)
    pchFlags += " -pthread";
#endif
#if defined(_WIN32)
    if (guiMode) pchFlags += " -mwindows";
#endif

    // 5. 
    std::set<fs::path> includePaths;
    std::set<fs::path> libPaths;
    std::set<std::string> libNames;
    std::set<fs::path> dllDirs;
    std::vector<fs::path> extensionSources;

    auto scanVendorDir = [&](const fs::path& vendorDir) {
        if (!fs::exists(vendorDir)) return;
        bool is64Bit = (sizeof(void*) == 8);
        auto isValidArch = [&](const fs::path& p) {
            std::string pathStr = to_str(p);
            if (is64Bit) {
                if (pathStr.find("i686") != std::string::npos || pathStr.find("x86-w64") != std::string::npos) return false;
            } else {
                if (pathStr.find("x86_64") != std::string::npos || pathStr.find("x64") != std::string::npos) return false;
            }
            return true;
        };

        includePaths.insert(vendorDir);
        for (const auto& entry : fs::directory_iterator(vendorDir)) {
            if (!entry.is_directory()) continue;
            fs::path libRoot = entry.path();
            includePaths.insert(libRoot);

            auto processLibDir = [&](const fs::path& dir) {
                if (!isValidArch(dir)) return;
                libPaths.insert(dir);
                for (const auto& lfile : fs::directory_iterator(dir)) {
                    std::string fname = to_str(lfile.path().filename());
                    if (fname.size() > 2 && fname.rfind("lib", 0) == 0 && (fname.size() > 6 && fname.substr(fname.size()-2) == ".a")) {
                        libNames.insert(fname.substr(3, fname.size() - 5));
                    } else if (fname.size() > 4 && fname.substr(fname.size()-4) == ".lib") {
                        libNames.insert(fname.substr(0, fname.size() - 4));
                    } else if (fname.size() > 6 && fname.substr(fname.size()-6) == ".dll.a") {
                        libNames.insert(fname.substr(3, fname.size() - 9));
                    }
                }
            };
            auto processBinDir = [&](const fs::path& dir) {
                if (!isValidArch(dir)) return;
                dllDirs.insert(dir);
            };

            if (fs::exists(libRoot / "include") && fs::is_directory(libRoot / "include")) {
                includePaths.insert(libRoot / "include");
            } else {
                for (const auto& sub : fs::directory_iterator(libRoot)) {
                    if (sub.is_directory() && fs::exists(sub.path() / "include") && isValidArch(sub.path())) {
                        includePaths.insert(sub.path() / "include");
                    }
                }
            }
            if (fs::exists(libRoot / "lib") && fs::is_directory(libRoot / "lib")) {
                processLibDir(libRoot / "lib");
            } else {
                for (const auto& sub : fs::directory_iterator(libRoot)) {
                    if (sub.is_directory() && fs::exists(sub.path() / "lib")) processLibDir(sub.path() / "lib");
                }
            }
            if (fs::exists(libRoot / "bin") && fs::is_directory(libRoot / "bin")) {
                processBinDir(libRoot / "bin");
            } else {
                for (const auto& sub : fs::directory_iterator(libRoot)) {
                    if (sub.is_directory() && fs::exists(sub.path() / "bin")) processBinDir(sub.path() / "bin");
                }
            }
            fs::path conf = libRoot / "vox.json";
            if (fs::exists(conf)) {
                std::string content = readFileText(conf);
                auto links = getJsonStrArray(content, "link");
                for (const auto& l : links) libNames.insert(l);
            }
        }
    };

    scanVendorDir(runtimeDir / "vendor");
    scanVendorDir(includeDir / "vendor");
    std::string extensionError;
    if (!scanExtensionManifests(runtimeDir, includePaths, libPaths, libNames,
                                extensionSources, extensionError)) {
        errOut = extensionError;
        return false;
    }

    // 6. ?include ?PCH D?
    std::string includeFlags;
    includeFlags += " -I " + quoteArg(to_str(includeDir));
    includeFlags += " -I " + quoteArg(to_str(runtimeDir));
    includeFlags += " -Wno-invalid-pch";
    {
        std::set<std::string> already;
        already.insert(to_str(includeDir));
        already.insert(to_str(runtimeDir));
        for (const auto& d : searchDirs){
            if (!d.empty() && already.insert(d).second) includeFlags += " -I " + quoteArg(d);
        }
    }
    for (const auto& inc : includePaths) includeFlags += " -I " + quoteArg(to_str(inc));

    // ??split 17vox run ?
    //   7.5 ?useModulePCH=false?PCH 111?
    //   ?~180MB ?.gch?10s + ?
    bool willSplitBuild = false;
    if (std::getenv("VOX_MODULE_OBJECTS")) {
        // ?vox run / 111?vox build ?split vox_modules.cpp + vox_app.cpp
        //   ?doBuild ?
        //    false ??~180MB ?PCH?8~15s?
        willSplitBuild = true;
    }

    // 7. ?17?PCH ?
    //    ProgramNode::toC() ?namespace ?/ 1?
    //    ?Lib?.gch ?
    //    1?

    voxBuildProgress("  Preparing module cache");
    bool useModulePCH = false;
    fs::path moduleHpp, moduleGch;
    {
        std::size_t programSplit = vox_codegen_program_split();
        if (!willSplitBuild && !optimize && !skipCompile && programSplit > 0 && programSplit < generated.size()
            && std::getenv("VOX_NO_PCH") == nullptr) {
            std::string modulePart  = generated.substr(0, programSplit);
            std::string programPart = generated.substr(programSplit);

            unsigned long long h = 1469598103934665603ull;
            h = vox_fnv1a(modulePart, h);
            h = vox_fnv1a(pchFlags, h);
            h = vox_fnv1a(includeFlags, h);
            h = vox_fnv1a_u64(vox_lib_stamp_hash(runtimeDir), h);

            fs::path pchDir = vox_cache_root() / "pch";
            std::error_code ecPchDir;
            fs::create_directories(pchDir, ecPchDir);

            std::string key = vox_hex64(h);
            moduleHpp = pchDir / (key + ".hpp");
            moduleGch = pchDir / (key + ".hpp.gch");

            if (!fs::exists(moduleGch)) {
                std::ofstream mout(moduleHpp, std::ios::binary);
                if (mout) {
                    mout << modulePart;
                    mout.close();

                    // ?rename?.gch
                    fs::path tmpGch = moduleGch;
                    tmpGch += ".tmp";
                    std::error_code eTmp;
                    fs::remove(tmpGch, eTmp);

                    std::string pchCmd = "\"" + to_str(gxx) + "\" -std=c++20 "
                        + pchFlags + includeFlags
                        + " -x c++-header \"" + to_str(moduleHpp) + "\""
                        + " -o \"" + to_str(tmpGch) + "\"";

                    if (verbose) std::cout << "[PCH] building module cache ...\n";
                    voxBuildProgress("  Building precompiled header");
                    if (run_process(pchCmd) != 0) {
                        std::error_code e2;
                        fs::remove(tmpGch, e2);
                        fs::remove(moduleHpp, e2);
                    } else {
                        std::error_code e2;
                        fs::remove(moduleGch, e2);
                        fs::rename(tmpGch, moduleGch, e2);
                        if (e2) fs::remove(tmpGch, e2);
                        vox_prune_pch_dir(pchDir, 32);
                    }
                }
            }

            useModulePCH = fs::exists(moduleGch);
            if (useModulePCH) {
                // ?cpp 
                std::ofstream out(tmpCpp, std::ios::binary);
                if (out) {
                    out << programPart;
                    out.close();
                } else {
                    useModulePCH = false;
                }
            }
            if (useModulePCH && verbose) std::cout << "[PCH] using module cache " << key << "\n";
        }
    }

    // 7.5 1717vox_modules.cpp -> cache .ovox_app.cpp ?TU
    bool splitBuild = false;
    bool modulesHaveLua = false;
    fs::path cachedAppObj;
    if (std::getenv("VOX_MODULE_OBJECTS")) {
        fs::path modCpp = vox_split_dir(includeDir) / "vox_modules.cpp";
        fs::path appCpp = vox_split_dir(includeDir) / "vox_app.cpp";
        if (fs::exists(modCpp) && fs::exists(appCpp)) {
            splitBuild = true;
            useModulePCH = false;
            moduleHpp.clear();
            tmpCpp = appCpp;
            {
                std::string mh = readFileText(vox_split_dir(includeDir) / "vox_modules.hpp");
                if (mh.find("vox_lua_exec") != std::string::npos ||
                    mh.find("luaFor.cpp") != std::string::npos) {
                    modulesHaveLua = true;
                }
            }
        }
    }

    // 8. ?C/C++ ?
    // ?split ?PCHox_modules.hpp SDL/ffmpeg/freetype ?
    //   g++  vox_modules.hpp.gch -include?
    bool hasPrebuiltModules = false;
    {
        fs::path pbd = g_vox_runtime_dir / "prebuilt" / "modules";
        std::error_code pe;
        if (fs::exists(pbd, pe)) {
            for (auto& e : fs::directory_iterator(pbd, pe)) {
                if (e.path().extension() == ".o") { hasPrebuiltModules = true; break; }
            }
        }
    }
    //  prebuilt ?200MB ?
    // vox_modules.hpp.gch?
    if (splitBuild && !hasPrebuiltModules) {
        fs::path splitHdr = vox_split_dir(includeDir) / "vox_modules.hpp";
        if (fs::exists(splitHdr)) {
            std::string hsrc = readFileText(splitHdr);
            unsigned long long ph = vox_fnv1a(hsrc, 1469598103934665603ull);
            ph = vox_fnv1a(pchFlags, ph);
            ph = vox_fnv1a_u64(rtHash, ph);
            fs::path pgch = splitHdr; pgch += ".gch";
            fs::path phash = splitHdr; phash += ".gch.hash";
            bool need = !fs::exists(pgch) || readFileText(phash) != vox_hex64(ph);
            if (need) {
                std::error_code er; fs::remove(pgch, er);
                std::string pcmd = "\"" + to_str(gxx) + "\" -std=c++20 " + pchFlags + includeFlags
                                 + " -DVOX_NO_STB_IMPL -x c++-header \"" + to_str(splitHdr) + "\" -o \"" + to_str(pgch) + "\"";
                if (verbose) std::cout << "[PCH] building split module cache ...\n";
                if (run_process(pcmd) == 0) {
                    std::ofstream hf(phash, std::ios::binary); hf << vox_hex64(ph);
                } else {
                    std::error_code e2; fs::remove(pgch, e2);
                }
            }
        }
    }

    std::vector<fs::path> extensionObjects;
    for (const auto& src : extensionSources) {
        std::string ext = to_str(src.extension());
        std::transform(ext.begin(), ext.end(), ext.begin(),
                       [](unsigned char c){ return (char)std::tolower(c); });
        bool isC = (ext == ".c");
        fs::path compiler = gxx;
        std::string stdFlag = "-std=c++20";
        if (isC) {
            fs::path gcc = gxx.parent_path() / ("gcc" + std::string(exeSuffix()));
            if (fs::exists(gcc)) compiler = gcc;
            stdFlag = "-std=c11";
        }
        fs::path obj = tmpDir / ("vox_ext_" + std::to_string(extensionObjects.size()) + ".o");
        std::string extCmd = "\"" + to_str(compiler) + "\" " + stdFlag + " "
                           + pchFlags + includeFlags + " -c \"" + to_str(src) + "\""
                           + " -o \"" + to_str(obj) + "\"";
        if (verbose) std::cout << "[Extension] compiling " << to_str(src) << "\n";
        voxBuildProgress("  Compiling extension source: " + to_str(src));
        if (run_process(extCmd) != 0) {
            errOut = "Failed to compile extension source: " + to_str(src);
            return false;
        }
        extensionObjects.push_back(obj);
    }

    // ?17app DLL  modules.o?Lib 17?
    //   ?app DLL D?appSrc ?DLL?
    unsigned long long splitModHash = 0;

    if (splitBuild) {
        auto tMod = std::chrono::steady_clock::now();
        fs::path splitHdr = vox_split_dir(includeDir) / "vox_modules.hpp";
        fs::path splitGch = splitHdr; splitGch += ".gch";
        fs::path bundleDir = fs::path(runtimeDir) / ".voxcache" / "run" / "_shared";
        if (!fs::exists(splitGch) && fs::exists(bundleDir / "vox_modules.hpp.gch") &&
            readFileText(splitHdr) == readFileText(bundleDir / "vox_modules.hpp")) {
            std::error_code eb;
            fs::copy_file(bundleDir / "vox_modules.hpp.gch", splitGch, fs::copy_options::overwrite_existing, eb);
            fs::copy_file(bundleDir / "vox_modules.hpp.gch.hash", fs::path(splitGch.string() + ".hash"), fs::copy_options::overwrite_existing, eb);
        }
        std::string hdrSrc = readFileText(splitHdr);
        unsigned long long hh = vox_fnv1a(hdrSrc, 1469598103934665603ull);
        hh = vox_fnv1a(pchFlags, hh);
        hh = vox_fnv1a_u64(rtHash, hh);
        fs::path hhFile = splitGch; hhFile += ".hash";
        std::string oldHh = readFileText(hhFile);
        bool needPch = !hasPrebuiltModules &&
                       (!fs::exists(splitGch) || oldHh != vox_hex64(hh));
        if (needPch) {
            std::error_code erg; fs::remove(splitGch, erg);
            std::string pchCmd2 = "\"" + to_str(gxx) + "\" -std=c++20 " + pchFlags + includeFlags
                                + " -x c++-header \"" + to_str(splitHdr) + "\" -o \"" + to_str(splitGch) + "\"";
            if (verbose) std::cout << "[ModulePCH] building " << to_str(splitGch) << "\n";
            if (run_process(pchCmd2) == 0) {
                std::ofstream hhOut(hhFile, std::ios::binary); hhOut << vox_hex64(hh);
            }
        } else {
            // header  gch ?header g++ 
            std::error_code et; fs::last_write_time(splitGch, fs::file_time_type::clock::now(), et);
        }
        fs::path modCpp = vox_split_dir(includeDir) / "vox_modules.cpp";
        std::string modSrc = readFileText(modCpp);
        std::string modHdr = readFileText(vox_split_dir(includeDir) / "vox_modules.hpp");
        unsigned long long mh = vox_fnv1a(modHdr, 1469598103934665603ull);
        mh = vox_fnv1a(modSrc, mh);
        // 17?header/1?
        // t691?
        mh = vox_fnv1a(pchFlags, mh);
        mh = vox_fnv1a_u64(rtHash, mh);
        fs::path modCacheDir = vox_cache_root() / "modules";
        std::error_code em; fs::create_directories(modCacheDir, em);
        splitModHash = mh;

        // ? namespace?
        // ? namespace1?
        //    TU 1?
        auto modChunks = vox_split_module_chunks(modSrc);
        std::vector<VoxCompileJob> compileJobs;
        for (std::size_t ci = 0; ci < modChunks.size(); ++ci) {
            unsigned long long ch = vox_fnv1a(modChunks[ci], 1469598103934665603ull);
            ch = vox_fnv1a(pchFlags, ch);
            ch = vox_fnv1a_u64(rtHash, ch);
            fs::path chunkObj = modCacheDir / (vox_hex64(ch) + ".o");
            fs::path prebuiltObj = g_vox_runtime_dir / "prebuilt" / "modules" / (vox_hex64(ch) + ".o");
            if (fs::exists(prebuiltObj)) {
                extensionObjects.push_back(prebuiltObj);
                continue;
            }
            if (!fs::exists(chunkObj)) {
                fs::path chunkCpp = vox_split_dir(includeDir) / ("vox_modchunk_" + vox_hex64(ch) + ".cpp");
                { std::ofstream co(chunkCpp, std::ios::binary); co << modChunks[ci]; }
                bool isWindowChunk = modChunks[ci].find("namespace vox_mod_Code_window") != std::string::npos;
                if (modChunks[ci].find("namespace vox_mod_Code_lua") != std::string::npos ||
                    modChunks[ci].find("namespace vox_mod_lua") != std::string::npos) modulesHaveLua = true;
                compileJobs.push_back({chunkCpp, chunkObj, " -DVOX_NO_STB_IMPL"});
                if (verbose) std::cout << "[ModuleCache] building " << to_str(chunkObj) << "\n";
            } else if (verbose) {
                std::cout << "[ModuleCache] hit " << to_str(chunkObj) << "\n";
            }
            extensionObjects.push_back(chunkObj);
        }
        // ?STB/FreeType ?TU PCH?
        if (modSrc.find("vox_mod_Code_window") != std::string::npos) {
            fs::path implSrc = vox_split_dir(includeDir) / "vox_stb_impl.cpp";
            if (!fs::exists(implSrc)) {
                std::ofstream is(implSrc, std::ios::binary);
                is << "#include \"window/voxWindowFor.h\"\n";
            }
            unsigned long long ih = vox_fnv1a(readFileText(implSrc), 1469598103934665603ull);
            ih = vox_fnv1a(pchFlags, ih);
            ih = vox_fnv1a_u64(rtHash, ih);
            fs::path implObj = modCacheDir / ("stb_" + vox_hex64(ih) + ".o");
            fs::path prebuiltStb = g_vox_runtime_dir / "prebuilt" / "modules" / ("stb_" + vox_hex64(ih) + ".o");
            if (!fs::exists(prebuiltStb)) {
                // stb /flags
                //  prebuilt  stb  7s 
                fs::path pbd = g_vox_runtime_dir / "prebuilt" / "modules";
                std::error_code se;
                if (fs::exists(pbd, se)) {
                    for (auto& e : fs::directory_iterator(pbd, se)) {
                        std::string fn = to_str(e.path().filename());
                        if (fn.rfind("stb_", 0) == 0 && e.path().extension() == ".o") {
                            prebuiltStb = e.path(); break;
                        }
                    }
                }
            }
            if (fs::exists(prebuiltStb)) {
                extensionObjects.push_back(prebuiltStb);
            } else {
                if (!fs::exists(implObj)) {
                    compileJobs.push_back({implSrc, implObj, ""});
                }
                extensionObjects.push_back(implObj);
            }
        }
        // app ?TU 1?
        if (std::getenv("VOX_RUN_MODE") == nullptr) {
            std::string appSrc = readFileText(tmpCpp);
            unsigned long long ah = vox_fnv1a(appSrc, 1469598103934665603ull);
            ah = vox_fnv1a(pchFlags, ah);
            ah = vox_fnv1a_u64(rtHash, ah);
            cachedAppObj = modCacheDir / ("app_" + vox_hex64(ah) + ".o");
            if (!fs::exists(cachedAppObj)) {
                compileJobs.push_back({tmpCpp, cachedAppObj, " -DVOX_NO_STB_IMPL"});
            }
            extensionObjects.push_back(cachedAppObj);
        }
        if (!compileJobs.empty())
            voxBuildProgress("  Compiling " + std::to_string(compileJobs.size()) + " module unit(s)");
        if (!vox_compile_jobs_parallel(compileJobs, gxx, pchFlags, includeFlags,
                                       vox_compile_workers(), "Failed to compile module implementation", errOut)) {
            return false;
        }
        // ?stb ?prebuilt?
        {
            fs::path pbd = g_vox_runtime_dir / "prebuilt" / "modules";
            std::error_code pe; fs::create_directories(pbd, pe);
            for (const auto& job : compileJobs) {
                std::string fn = to_str(job.obj.filename());
                if (fn.find("app_") == 0) continue;   // app 
                std::error_code ce;
                fs::copy_file(job.obj, pbd / fn, fs::copy_options::overwrite_existing, ce);
            }
        }
        if (vox_timing_on()) {
            std::fprintf(stderr, "[timing] modbuild=%.2fs\n", vox_lap(tMod));
        }
    }

    // 9. ?
    std::string cmd = "\"" + to_str(gxx) + "\" -std=c++20 " + pchFlags + includeFlags;

    cmd += vox_lld_link_flags(gxx);
    if (splitBuild) cmd += " -DVOX_NO_STB_IMPL";

    if (useModulePCH) {
        cmd += " -include \"" + to_str(moduleHpp) + "\"";
        cmd += " -Winvalid-pch";
    }

    if (!cachedAppObj.empty()) cmd += " \"" + to_str(cachedAppObj) + "\"";
    else                      cmd += " \"" + to_str(tmpCpp) + "\"";
    for (const auto& obj : extensionObjects) {
        cmd += " \"" + to_str(obj) + "\"";
    }

    if (generated.find("ziplib.cpp") != std::string::npos){
        fs::path minizC = runtimeDir / "vendor" / "miniz" / "miniz.c";
        if (fs::exists(minizC)) cmd += " \"" + to_str(minizC) + "\"";
    }

    // 7. 
    std::string targetSys = pc.meta.targetSystem;
    if (targetSys.empty()) {
#ifdef _WIN32
        targetSys = "windows";
#elif __APPLE__
        targetSys = "macos";
#else
        targetSys = "linux";
#endif
    }

    fs::path tmpRes;
    fs::path tmpRc;
    bool resCached = false;

    if (!debug && targetSys == "windows") {
        tmpRc = tmpDir / ("vox_" + std::to_string(std::rand()) + ".rc");
        // ?.o ?RC D?windres?
        std::string verComma = "1,0,0,0";
        std::string v = pc.meta.version;
        std::replace(v.begin(), v.end(), '.', ',');
        verComma = v + ",0";

        auto escapeRcStr = [](std::string s) {
            std::string r;
            for (char c : s) { if (c == '\\') r += "\\\\"; else if (c == '"') r += "\\\""; else r += c; }
            return r;
        };

        std::string rcContent = 
            "1 VERSIONINFO\nFILEVERSION " + verComma + "\nPRODUCTVERSION " + verComma + "\n"
            "FILEFLAGSMASK 0x3fL\nFILEFLAGS 0x0L\nFILEOS 0x40004L\nFILETYPE 0x1L\nFILESUBTYPE 0x0L\nBEGIN\n"
            "    BLOCK \"StringFileInfo\"\n    BEGIN\n        BLOCK \"040904b0\"\n        BEGIN\n"
            "            VALUE \"CompanyName\", \"" + escapeRcStr(pc.meta.companyName) + "\"\n"
            "            VALUE \"FileDescription\", \"" + escapeRcStr(pc.meta.note) + "\"\n"
            "            VALUE \"FileVersion\", \"" + escapeRcStr(pc.meta.version) + "\"\n"
            "            VALUE \"LegalCopyright\", \"Copyright (C) 2024\"\n"
            "            VALUE \"ProductName\", \"" + escapeRcStr(pc.meta.name) + "\"\n"
            "            VALUE \"ProductVersion\", \"" + escapeRcStr(pc.meta.version) + "\"\n";

        if (!pc.meta.developers.empty()) {
            std::string devs;
            for (size_t i = 0; i < pc.meta.developers.size(); ++i) { if (i > 0) devs += ", "; devs += pc.meta.developers[i]; }
            rcContent += "            VALUE \"Comments\", \"" + escapeRcStr(devs) + "\"\n";
        }
        rcContent += "        END\n    END\n    BLOCK \"VarFileInfo\"\n    BEGIN\n        VALUE \"Translation\", 0x409, 1200\n    END\nEND\n";

        if (!pc.meta.icon.empty()) {
            fs::path iconPath = fs::path(pc.meta.icon);
            if (iconPath.is_relative()) iconPath = pc.rootDir / iconPath;
            if (fs::exists(iconPath)) {
                std::string winIconPath = to_str(iconPath);
                for (char& c : winIconPath) if (c == '/') c = '\\';
                rcContent += "IDI_ICON1 ICON \"" + escapeRcStr(winIconPath) + "\"\n";
            }
        }

        // ?.o ?RC D?windres?
        fs::path resCacheDir = vox_cache_root() / "res";
        std::error_code ecResDir;
        fs::create_directories(resCacheDir, ecResDir);
        unsigned long long rh = vox_fnv1a(rcContent, 1469598103934665603ull);
        fs::path resCache = resCacheDir / (vox_hex64(rh) + ".o");
        resCached = fs::exists(resCache);
        tmpRes = resCached ? resCache : (tmpDir / ("vox_" + std::to_string(std::rand()) + ".o"));

        if (!resCached) {
            std::ofstream out(tmpRc, std::ios::binary);
            out << rcContent;
        }

        fs::path windres = gxx.parent_path() / "windres.exe";
        if (resCached) {
            cmd += " \"" + to_str(tmpRes) + "\"";
        } else if (fs::exists(windres)) {
            voxBuildProgress("  Embedding Windows resources");
            fs::path errFile = tmpDir / ("vox_windres_" + std::to_string(std::rand()) + ".txt");

            fs::path gcc = gxx.parent_path() / "gcc.exe";
            fs::path cc1Dir = gxx.parent_path().parent_path() / "libexec" / "gcc" / "x86_64-w64-mingw32";

            std::string preCmd = "\"" + to_str(gxx) + "\" -E -xc++ -DRC_INVOKED";
            if (!cc1Dir.empty()) {
                preCmd += " -B\"" + to_str(cc1Dir) + "\"";
            }

            std::string resCmd = "\"" + to_str(windres) + "\" "
                + "--preprocessor=\"" + preCmd + "\" "
                + "--codepage=65001 -O coff -i \"" + to_str(tmpRc) + "\" -o \"" + to_str(tmpRes) + "\""
                + " >\"" + to_str(errFile) + "\" 2>&1";

            std::string wrapCmd = "cmd /c \"" + resCmd + "\"";

            if (run_process(wrapCmd) == 0) {
                cmd += " \"" + to_str(tmpRes) + "\"";
            } else {
                std::cerr << "Warning: windres failed.\n";
                std::string errText = readFileText(errFile);
                if (!errText.empty()) {
                    std::cerr << "Details:\n" << errText << "\n";
                }
            }
            std::error_code ec2;
            fs::remove(errFile, ec2);
        }
    }

    // 8. 
    for (const auto& lib : libPaths) cmd += " -L \"" + to_str(lib) + "\"";
    
    if (!libNames.empty()) {
        cmd += " -Wl,--start-group";
        for (const auto& name : libNames) cmd += " -l" + name;
        cmd += " -Wl,--end-group";
    }

    cmd += " -o \"" + to_str(outExe) + "\"";

    #ifdef _WIN32
        cmd += " -lopengl32 -lgdi32 -luser32 -lshell32 -lcomdlg32 -lkernel32";
        cmd += " -lole32 -loleaut32 -limm32 -lwinmm -lversion -luuid -ladvapi32 -lsetupapi -lwinhttp";
        if (guiMode) cmd += " -mwindows";
    #else
        cmd += " -pthread -lm -ldl";
    #endif

    auto runCompileCmd = [&](const std::string& command) -> int {
    #ifdef _WIN32
        int wlen = MultiByteToWideChar(CP_UTF8, 0, command.c_str(), -1, NULL, 0);
        std::wstring wcmd(wlen, 0);
        MultiByteToWideChar(CP_UTF8, 0, command.c_str(), -1, &wcmd[0], wlen);
        STARTUPINFOW si = {0}; si.cb = sizeof(si);
        PROCESS_INFORMATION pi = {0};
        if (CreateProcessW(NULL, &wcmd[0], NULL, NULL, 0, 0, NULL, NULL, &si, &pi)) {
            WaitForSingleObject(pi.hProcess, (unsigned long)-1);
            unsigned long exitCode = 0; GetExitCodeProcess(pi.hProcess, &exitCode);
            CloseHandle(pi.hProcess); CloseHandle(pi.hThread);
            return (int)exitCode;
        }
        return -1;
    #else
        return std::system(command.c_str());
    #endif
    };

    if (std::getenv("VOX_RUN_MODE") && splitBuild) {
        auto tRunSplit = std::chrono::steady_clock::now();
        fs::path appMainSrc = vox_split_dir(includeDir) / "vox_app_main.cpp";
        fs::path appPrefix = vox_split_dir(includeDir) / "vox_app_prefix.hpp";
        fs::path appPrefixCpp = vox_split_dir(includeDir) / "vox_app_prefix.cpp";
        fs::path appDllCpp = vox_split_dir(includeDir) / "vox_app_dll.cpp";
        std::string prefix = readFileText(appPrefix);
        bool noFullApp = std::getenv("VOX_NO_FULL_APP") != nullptr;
        bool fullApp = !noFullApp && (std::getenv("VOX_APP_FULL") != nullptr ||
                       prefix.find("\nclass ") != std::string::npos ||
                       prefix.find("\nstruct ") != std::string::npos ||
                       prefix.find("Exception") != std::string::npos);
        //  ??app TU?8 ?240MB PCH?
        if (!fullApp && !noFullApp) {
            std::string ul = readFileText(vox_split_dir(includeDir) / "vox_app_units.txt");
            std::istringstream us2(ul);
            std::string ln2; int unitCount = 0;
            while (std::getline(us2, ln2)) if (!ln2.empty()) unitCount++;
            // app.cpp split==0 ullApp  app?
            //  Lua  app ?modules ?unit ?
            std::string appProbe = readFileText(vox_split_dir(includeDir) / "vox_app.cpp");
            // 16 ?app TU?
            // TU ?DLL ?I18N/Widow ?
            if (unitCount > 0 && unitCount <= 16 && !modulesHaveLua &&
                std::getenv("VOX_NO_APP_UNITY") != nullptr) {
                fullApp = true;
            }
        }
        // fullApp  TU ?generated  vox build ?
        //  split app?
        std::string appSrc = fullApp ? generated : readFileText(appMainSrc);
        std::string needle = "int main(int argc, char** argv) {";
        std::string repl =
#if defined(_WIN32)
            "extern \"C\" __declspec(dllexport) int vox_user_main(int argc, char** argv) {";
#else
            "extern \"C\" __attribute__((visibility(\"default\"))) int vox_user_main(int argc, char** argv) {";
#endif
        auto mp = appSrc.find(needle);
        if (mp == std::string::npos) { errOut = "vox run: cannot find generated main"; return false; }
        std::string mainPart = appSrc.substr(mp);
        mainPart.replace(0, needle.size(), repl);
        std::string fixedApp = appSrc;
        fixedApp.replace(mp, needle.size(), repl);
        if (fullApp) {
            std::ofstream o(appDllCpp, std::ios::binary); o << fixedApp;
        } else {
            std::ofstream o(appDllCpp, std::ios::binary); o << "#include \"vox_app_prefix.hpp\"\n" << mainPart;

        }
        std::vector<fs::path> appUnits;
        std::vector<VoxCompileJob> unitJobs;
        bool appUnity = !fullApp && std::getenv("VOX_NO_APP_UNITY") == nullptr;
        std::string unityUnits;
        if (!fullApp) {
            std::string unitList = readFileText(vox_split_dir(includeDir) / "vox_app_units.txt");
            std::istringstream us(unitList);
            std::string un;
            while (std::getline(us, un)) {
                if (un.empty()) continue;
                if (appUnity) {
                    fs::path uf = vox_split_dir(includeDir) / un;
                    std::string usrc = readFileText(uf);
                    auto inc = usrc.find("#include \"vox_app_prefix.hpp\"");
                    if (inc != std::string::npos) {
                        auto eol = usrc.find('\n', inc);
                        usrc.erase(inc, (eol == std::string::npos ? usrc.size() : eol + 1) - inc);
                    }
                    unityUnits += usrc + "\n";
                    continue;
                }
                fs::path uf = vox_split_dir(includeDir) / un;
                std::string usrc = readFileText(uf);
                unsigned long long uh = vox_fnv1a(prefix, 1469598103934665603ull);
                uh = vox_fnv1a(usrc, uh);
                uh = vox_fnv1a(pchFlags, uh);
                uh = vox_fnv1a_u64(rtHash, uh);
                uh = vox_fnv1a(" -DVOX_NO_STB_IMPL -Winvalid-pch", uh);
                fs::path uo = vox_split_dir(includeDir) / ("vox_app_unit_" + vox_hex64(uh) + ".o");
                if (!fs::exists(uo)) {
                    unitJobs.push_back({uf, uo, " -DVOX_NO_STB_IMPL -Winvalid-pch"});
                }
                appUnits.push_back(uo);
            }
        }
        if (!vox_compile_jobs_parallel(unitJobs, gxx, pchFlags, includeFlags,
                                       vox_compile_workers(), "vox run: app unit failed", errOut)) {
            return false;
        }
        if (appUnity) {
            std::string unity = "#include \"vox_app_prefix.hpp\"\n";
            unity += unityUnits;
            unity += mainPart;
            std::ofstream o(appDllCpp, std::ios::binary); o << unity;
        }

        double tUnits = vox_lap(tRunSplit);

        unsigned long long appH = vox_fnv1a(appSrc, 1469598103934665603ull);
        appH = vox_fnv1a(pchFlags, appH);
        appH = vox_fnv1a_u64(rtHash, appH);
        appH = vox_fnv1a_u64(splitModHash, appH);
        {
            const char* md = std::getenv("VOX_MODULE_DLL");
            bool dllMode = md && std::string(md) == "1";
            appH = vox_fnv1a(dllMode ? "moddll=1" : "moddll=0", appH);
            appH = vox_fnv1a(fullApp ? "app=full" : "app=units", appH);
            appH = vox_fnv1a(modulesHaveLua ? "lua=1" : "lua=0", appH);
            appH = vox_fnv1a("appcache=4", appH);
        }
        fs::path appDll = vox_split_dir(includeDir) / ("vox_app_" + vox_hex64(appH) + ".dll");
        fs::path appDllTmp = appDll; appDllTmp += ".tmp";
        bool dllReady = fs::exists(appDll);

        // ?17S??DLL ?
        //   ?DLL ?runner remove/rename ?
        //   "cannot replace DLL"?
        if (!dllReady) {
            // ? DLL?+ vendor app ?import lib?
            fs::path modDll = vox_split_dir(includeDir) / ("vox_modules_" + vox_hex64(splitModHash) + ".dll");
            fs::path modImp = modDll; modImp += ".a";
            bool moduleDllOk = false;
            // indow  g_fonts / g_images ?inline static ?
            // ?app/modules DLL 17117?
            // ?VOX_MODULE_DLL=1 1?
            bool wantModuleDll = false;
            if (const char* md = std::getenv("VOX_MODULE_DLL")) {
                if (std::string(md) == "1") wantModuleDll = true;
            }
            if (modulesHaveLua) wantModuleDll = false;
            if (wantModuleDll) {
                if (!fs::exists(modDll) || !fs::exists(modImp)) {
                    std::string modCmd = cmd;
                    auto tp = modCmd.find("\"" + to_str(tmpCpp) + "\"");
                    if (tp != std::string::npos) modCmd.erase(tp, ("\"" + to_str(tmpCpp) + "\"").size());
                    auto op = modCmd.find(" -o \"" + to_str(outExe) + "\"");
                    if (op != std::string::npos) {
                        modCmd.replace(op, (" -o \"" + to_str(outExe) + "\"").size(),
                            " -shared -Wl,--export-all-symbols -Wl,--out-implib=\"" + to_str(modImp)
                            + "\" -o \"" + to_str(modDll) + "\"");
                    }
                    if (verbose) std::cout << "\nCompiling modules DLL: " << modCmd << std::endl;
                    if (runCompileCmd(modCmd) == 0) moduleDllOk = true;
                } else {
                    moduleDllOk = true;
                }
            }

            std::string dllCmd;
            bool usedModuleDll = false;
            if (fullApp) {
                // ?TU app DLLtandalone ?cmd  modules/*.o?TU 
                // ?.o?
                auto stripObjArgs = [](const std::string& command) {
                    std::string out;
                    std::size_t i = 0;
                    while (i < command.size()) {
                        bool quoted = false;
                        std::size_t start = i;
                        if (command[i] == '"') { quoted = true; ++i; }
                        while (i < command.size()) {
                            if (quoted) {
                                if (command[i] == '"') { ++i; break; }
                            } else if (command[i] == ' ') {
                                break;
                            }
                            ++i;
                        }
                        std::string tok = command.substr(start, i - start);
                        std::string plain = tok;
                        if (plain.size() >= 2 && plain.front() == '"' && plain.back() == '"')
                            plain = plain.substr(1, plain.size() - 2);
                        bool isObj = plain.size() > 2 &&
                                     plain.compare(plain.size() - 2, 2, ".o") == 0;
                        bool isStbObj = plain.find("stb_") != std::string::npos;
                        bool isDuplicateModuleObj = isObj &&
                            (plain.find("modules") != std::string::npos ||
                             plain.find("vox_app_unit_") != std::string::npos);
                        if (!isDuplicateModuleObj || isStbObj) {
                            if (!out.empty()) out += " ";
                            out += tok;
                        }
                        while (i < command.size() && command[i] == ' ') ++i;
                    }
                    return out;
                };
                dllCmd = stripObjArgs(cmd) + " -s";
                fs::path rtPch = g_vox_runtime_dir / "prebuilt" / "vox_runtime_pch.hpp";
                if (fs::exists(rtPch) && fs::exists(rtPch.string() + ".gch")) {
                    dllCmd += " -include \"" + to_str(rtPch) + "\" -Winvalid-pch";
                }
                auto tp = dllCmd.find("\"" + to_str(tmpCpp) + "\"");
                if (tp != std::string::npos) dllCmd.replace(tp, ("\"" + to_str(tmpCpp) + "\"").size(), "\"" + to_str(appDllCpp) + "\"");
                auto op = dllCmd.find(" -o \"" + to_str(outExe) + "\"");
                if (op != std::string::npos) dllCmd.replace(op, (" -o \"" + to_str(outExe) + "\"").size(), " -DVOX_NO_STB_IMPL -shared -o \"" + to_str(appDllTmp) + "\"");
            } else if (moduleDllOk) {
                dllCmd = "\"" + to_str(gxx) + "\" -std=c++20 " + pchFlags + includeFlags
                       + vox_lld_link_flags(gxx)
                       + " -DVOX_NO_STB_IMPL -shared -o \"" + to_str(appDllTmp) + "\""
                       + " \"" + to_str(appDllCpp) + "\"";
                for (const auto& uo : appUnits) dllCmd += " \"" + to_str(uo) + "\"";
                dllCmd += " \"" + to_str(modImp) + "\"";
                usedModuleDll = true;
            } else {
                dllCmd = cmd;
                if (appUnity) {
                    dllCmd += " -fabi-version=0";
                    fs::path rtPch = g_vox_runtime_dir / "prebuilt" / "vox_runtime_pch.hpp";
                    if (fs::exists(rtPch) && fs::exists(rtPch.string() + ".gch"))
                        dllCmd += " -include \"" + to_str(rtPch) + "\" -Winvalid-pch";
                }
                auto tp = dllCmd.find("\"" + to_str(tmpCpp) + "\"");
                if (tp != std::string::npos) dllCmd.replace(tp, ("\"" + to_str(tmpCpp) + "\"").size(), "\"" + to_str(appDllCpp) + "\"");
                std::string src = "\"" + to_str(appDllCpp) + "\"";
                auto sp = dllCmd.find(src);
                if (sp != std::string::npos) {
                    std::string extra;
                    for (const auto& uo : appUnits) extra += " \"" + to_str(uo) + "\"";
                    dllCmd.insert(sp + src.size(), extra);
                }
                auto op = dllCmd.find(" -o \"" + to_str(outExe) + "\"");
                if (op != std::string::npos) dllCmd.replace(op, (" -o \"" + to_str(outExe) + "\"").size(), " -DVOX_NO_STB_IMPL -shared -o \"" + to_str(appDllTmp) + "\"");
            }
            if (verbose) std::cout << "\nCompiling run DLL: " << dllCmd << std::endl;
            auto tLink = std::chrono::steady_clock::now();
            int rc = runCompileCmd(dllCmd);
            if (rc != 0 && usedModuleDll) {
                //  DLL  app ?
                dllCmd = cmd;
                auto tp = dllCmd.find("\"" + to_str(tmpCpp) + "\"");
                if (tp != std::string::npos) dllCmd.replace(tp, ("\"" + to_str(tmpCpp) + "\"").size(), "\"" + to_str(appDllCpp) + "\"");
                std::string src = "\"" + to_str(appDllCpp) + "\"";
                auto sp = dllCmd.find(src);
                if (sp != std::string::npos) {
                    std::string extra;
                    for (const auto& uo : appUnits) extra += " \"" + to_str(uo) + "\"";
                    dllCmd.insert(sp + src.size(), extra);
                }
                auto op = dllCmd.find(" -o \"" + to_str(outExe) + "\"");
                if (op != std::string::npos) dllCmd.replace(op, (" -o \"" + to_str(outExe) + "\"").size(), " -DVOX_NO_STB_IMPL -shared -o \"" + to_str(appDllTmp) + "\"");
                rc = runCompileCmd(dllCmd);
            }
            if (rc != 0) { errOut = "vox run: DLL compile failed"; return false; }
            if (vox_timing_on()) {
                std::fprintf(stderr, "[timing] units=%.2fs link=%.2fs fullApp=%d\n",
                             tUnits, vox_lap(tLink), (int)fullApp);
            }
            { std::error_code er; fs::remove(appDll, er); fs::rename(appDllTmp, appDll, er); if (er) { errOut = "vox run: cannot replace DLL"; return false; } }
        } else if (vox_timing_on()) {
            std::fprintf(stderr, "[timing] units=0.00s link=0.00s fullApp=%d (reuse-dll)\n", (int)fullApp);
        }

        // manifest ?-hot t691
        // ??
        fs::path manifest = vox_split_dir(includeDir) / "vox_app.manifest";
        {
            std::string want = to_str(appDll);
            if (readFileText(manifest) != want) {
                fs::path manifestTmp = manifest; manifestTmp += ".tmp";
                { std::ofstream mf(manifestTmp, std::ios::binary); mf << want; }
                std::error_code er; fs::remove(manifest, er); fs::rename(manifestTmp, manifest, er);
            }
        }
        if (std::getenv("VOX_HOT_CHILD")) return true;

#if defined(_WIN32)
        _putenv_s("VOX_APP_DLL", to_str(appDll).c_str());
        _putenv_s("VOX_APP_MANIFEST", to_str(vox_split_dir(includeDir) / "vox_app.manifest").c_str());
        _putenv_s("VOX_APP_DIR", to_str(vox_split_dir(includeDir)).c_str());
        _putenv_s("VOX_HOT_HOLD", guiMode ? "1" : "0");
        {
            std::string dp;
            for (const auto& d : dllDirs) dp += to_str(d) + ";";
            dp += to_str(appDll.parent_path()) + ";" + to_str(gxx.parent_path());
            _putenv_s("VOX_DLL_PATH", dp.c_str());
        }
#else
        setenv("VOX_APP_DLL", to_str(appDll).c_str(), 1);
        setenv("VOX_APP_MANIFEST", to_str(vox_split_dir(includeDir) / "vox_app.manifest").c_str(), 1);
#endif
        fs::path hostCpp = vox_cache_root() / "vox_runner.cpp";
        fs::create_directories(hostCpp.parent_path());
        {
            std::ofstream h(hostCpp, std::ios::binary);
            h << R"CPP(
#include <cstdio>
#include <string>
#include <thread>
#include <fstream>
#include <sstream>
#include <iostream>
#include <chrono>
#ifdef _WIN32
#include <windows.h>
static void vox_hot_log(const char* msg) {
    const char* lp = getenv("VOX_HOT_LOG");
    if (!lp || !*lp) return;
    FILE* lf = fopen(lp, "a");
    if (!lf) return;
    fprintf(lf, "%s\n", msg);
    fclose(lf);
}
static void vox_read_manifest(const char* mp, char* path, int cap) {
    if (!mp || !*mp) return;
    FILE* f = fopen(mp, "rb");
    if (!f) return;
    char buf[2048] = {0};
    size_t n = fread(buf, 1, sizeof(buf) - 1, f);
    fclose(f);
    while (n > 0 && (buf[n-1] == '\n' || buf[n-1] == '\r' || buf[n-1] == ' ')) --n;
    buf[n] = 0;
    if (n > 0) { strncpy(path, buf, cap - 1); path[cap - 1] = 0; }
}
int main(int argc, char** argv) {
    if (const char* dp = getenv("VOX_DLL_PATH")) {
        std::string np = dp;
        const char* oldPath = getenv("PATH");
        if (oldPath && *oldPath) { np += ";"; np += oldPath; }
        _putenv_s("PATH", np.c_str());
    }
    char path[MAX_PATH] = {0};
    GetModuleFileNameA(nullptr, path, MAX_PATH);
    const char* e = getenv("VOX_APP_DLL");
    if (e && *e) { strncpy(path, e, MAX_PATH - 1); path[MAX_PATH - 1] = 0; }
    else {
        char* slash = strrchr(path, '\\');
        if (slash) *(slash + 1) = 0;
        strcat(path, "vox_app.dll");
    }
    const char* mp = getenv("VOX_APP_MANIFEST");
    if (const char* dd = getenv("VOX_APP_DIR")) SetDllDirectoryA(dd);
    const char* hotEnv = getenv("VOX_HOT");
    bool hot = hotEnv && hotEnv[0] == '1';
    DWORD parentPid = 0;
    if (const char* pp = getenv("VOX_PARENT_PID")) parentPid = (DWORD)atoi(pp);
    // ?闁活亜顑夊Λ顒勬偑濡ゅ绐楅柣鏍ㄥ劶缁绘绮欑€ｅ墎绀剉ox 缂傚倹鐗為惁?--hot 闁烩晜鍨奸～瀣闯椤帞绀嗛梺顐犲灩閸ゎ參宕ユ惔顖滅runner 闊洤鎳橀妴蹇曟崉閻旂儤绲婚梺顐犲灩閸?
    //   闁告熬绠戦崹顖炴偨閵婏箑鐓?Ctrl+C 濞戞柨顑呴幃妤€銆掗崨濠傜亞缂佹劖顨呰ぐ娑欐交濡粯銇熼柣顐緛缁辨繃绋夌€ｂ晜涓㈡繛?鐎点倝缂氱换鏇熷濮橆剚绀?
    //   "vox_runner_*.exe 婵繐绲藉﹢顏呮交閹邦垼鏀? ?copy 濠㈡儼绮剧憴锕傛晬閸у獰ror 13闁?
    if (parentPid) {
        std::thread([parentPid]() {
            for (;;) {
                std::this_thread::sleep_for(std::chrono::seconds(1));
                HANDLE ph = OpenProcess(SYNCHRONIZE | PROCESS_QUERY_LIMITED_INFORMATION, FALSE, parentPid);
                if (!ph) ExitProcess(0);
                DWORD w = WaitForSingleObject(ph, 0);
                CloseHandle(ph);
                if (w == 0) ExitProcess(0);
            }
        }).detach();
    }
    for (;;) {
        vox_read_manifest(mp, path, MAX_PATH);
        WIN32_FILE_ATTRIBUTE_DATA before;
        if (mp && *mp) GetFileAttributesExA(mp, GetFileExInfoStandard, &before);
        else GetFileAttributesExA(path, GetFileExInfoStandard, &before);
        vox_hot_log("load");
        std::string errLog = std::string(path) + ".err.txt";
        DeleteFileA(errLog.c_str());
        _putenv_s("VOX_GLOBAL_ERROR_LOG", errLog.c_str());
        HMODULE h = LoadLibraryA(path);
        if (!h) {
            DWORD err = GetLastError();
            vox_hot_log("load-failed");
            {
                std::ifstream ef(errLog.c_str(), std::ios::binary);
                if (ef) {
                    std::stringstream ss; ss << ef.rdbuf();
                    std::string txt = ss.str();
                    if (!txt.empty()) std::cerr << txt << std::endl;
                }
            }
            DeleteFileA(errLog.c_str());
            std::fprintf(stderr, "vox run: cannot load %s (error %lu)\n", path, err);
            return 1;
        }
        DeleteFileA(errLog.c_str());

        using Fn = int(*)(int, char**);
        Fn f = (Fn)GetProcAddress(h, "vox_user_main");
        vox_hot_log("run");
        int rc = f ? f(argc, argv) : 1;
        vox_hot_log("run-return");
        FreeLibrary(h);
        if (!hot) return rc;
        const char* holdEnv = getenv("VOX_HOT_HOLD");
        if (!holdEnv || holdEnv[0] != '1') { vox_hot_log("exit"); return rc; }
        bool changed = false;
        for (int tick = 0; tick < 50; ++tick) {
            Sleep(200);
            if (parentPid) {
                HANDLE ph = OpenProcess(SYNCHRONIZE | PROCESS_QUERY_LIMITED_INFORMATION, FALSE, parentPid);
                if (!ph) return rc;
                DWORD w = WaitForSingleObject(ph, 0);
                CloseHandle(ph);
                if (w == 0) return rc;
            }
            WIN32_FILE_ATTRIBUTE_DATA after;
            BOOL ok = (mp && *mp) ? GetFileAttributesExA(mp, GetFileExInfoStandard, &after)
                                  : GetFileAttributesExA(path, GetFileExInfoStandard, &after);
            if (ok && CompareFileTime(&before.ftLastWriteTime, &after.ftLastWriteTime) != 0) { changed = true; break; }
        }
        if (!changed) { vox_hot_log("exit"); return rc; }
        vox_hot_log("reload");
    }
}
#else
#include <dlfcn.h>
#include <cstring>
int main(int argc, char** argv) {
    Dl_info info; dladdr((void*)&main, &info);
    char path[4096]; std::snprintf(path, sizeof(path), "%s/vox_app.so", info.dli_fname);
    void* h = dlopen(path, RTLD_NOW);
    if (!h) { std::fprintf(stderr, "vox run: %s\n", dlerror()); return 1; }
    using Fn = int(*)(int, char**);
    Fn f = (Fn)dlsym(h, "vox_user_main");
    int rc = f ? f(argc, argv) : 1;
    dlclose(h);
    return rc;
}
#endif
)CPP";
        }
        std::string hostSrc = readFileText(hostCpp);
        unsigned long long hh = vox_fnv1a(hostSrc, 1469598103934665603ull);
        fs::path hostCacheDir = vox_cache_root() / "host";
        std::error_code eh; fs::create_directories(hostCacheDir, eh);
        fs::path hostExe = hostCacheDir / (vox_hex64(hh) + exeSuffix());
        if (!fs::exists(hostExe)) {
            std::string hostCmd = "\"" + to_str(gxx) + "\" -std=c++20 -O0 " + vox_lld_link_flags(gxx) + " \"" + to_str(hostCpp) + "\" -o \"" + to_str(hostExe) + "\"";
#ifdef _WIN32
            hostCmd += " -luser32 -pthread";
#else
            hostCmd += " -ldl";
#endif
            if (runCompileCmd(hostCmd) != 0) { errOut = "vox run: runner compile failed"; return false; }
        } else if (verbose) {
            std::cout << "[RunMode] host cache hit " << to_str(hostExe) << "\n";
        }
        std::error_code ecHost;
        fs::copy_file(hostExe, outExe, fs::copy_options::overwrite_existing, ecHost);
        if (ecHost) { errOut = "vox run: cannot copy runner from " + to_str(hostExe) + " to " + to_str(outExe) + " (" + std::to_string(ecHost.value()) + ")"; return false; }
        if (verbose) std::cout << "[RunMode] host + " << to_str(appDll) << "\n";
        return true;
    }

    int ret = 0;
    if (!skipCompile) {
        if (verbose) std::cout << "\nCompiling: " << cmd << std::endl;
        voxBuildProgress("  Compiling and linking with g++");
        ret = runCompileCmd(cmd);

        // ?17 PCH ?g++ ?flags ?
        if (ret != 0 && useModulePCH) {
            std::ofstream fb(tmpCpp, std::ios::binary);
            if (fb) { fb << generated; fb.close(); }

            std::string fallbackCmd = cmd;
            const std::string incFlag = " -include \"" + to_str(moduleHpp) + "\"";
            auto p = fallbackCmd.find(incFlag);
            if (p != std::string::npos) fallbackCmd.erase(p, incFlag.size());
            const std::string invalidFlag = " -Winvalid-pch";
            p = fallbackCmd.find(invalidFlag);
            if (p != std::string::npos) fallbackCmd.erase(p, invalidFlag.size());

            if (verbose) std::cout << "[PCH] fallback: compiling without module cache\n";
            voxBuildProgress("  Retrying without precompiled header");
            ret = runCompileCmd(fallbackCmd);

            //  .gch?
            if (ret == 0) {
                std::error_code e;
                fs::remove(moduleGch, e);
            }
        }
    }

    std::error_code ec;
    if (!std::getenv("VOX_KEEP_TMP")) fs::remove(tmpCpp, ec);
    if (!tmpRc.empty()) fs::remove(tmpRc, ec);
    if (!tmpRes.empty() && !resCached) fs::remove(tmpRes, ec);

    if (ret != 0){
        errOut = "Compilation failed (exit code " + std::to_string(ret) + ")";
        return false;
    }

    // 9. ?
    if (!debug && targetSys == "macos" && guiMode) {
        fs::path appDir = outExe.parent_path() / (pc.meta.name + ".app");
        fs::path contentsDir = appDir / "Contents";
        fs::path macosDir = contentsDir / "MacOS";
        fs::path resourcesDir = contentsDir / "Resources";

        fs::create_directories(macosDir, ec);
        fs::create_directories(resourcesDir, ec);

        fs::path appExe = macosDir / outExe.stem();
        fs::copy_file(outExe, appExe, fs::copy_options::overwrite_existing, ec);
        fs::remove(outExe, ec);

        if (!pc.meta.icon.empty()) {
            fs::path iconPath = fs::path(pc.meta.icon);
            if (iconPath.is_relative()) iconPath = pc.rootDir / iconPath;
            if (fs::exists(iconPath)) {
                std::string ext = to_str(iconPath.extension());
                for (auto& c : ext) c = std::tolower(c);

                if (ext == ".icns") {
                    fs::copy_file(iconPath, resourcesDir / "AppIcon.icns", fs::copy_options::overwrite_existing, ec);
                } else {
                    fs::copy_file(iconPath, resourcesDir / iconPath.filename(), fs::copy_options::overwrite_existing, ec);
                    if (verbose) std::cout << "Note: macOS prefers .icns icons. Copied raw file: " << to_str(iconPath.filename()) << "\n";
                }
            }
        }
        std::string plist = "<?xml version=\"1.0\" encoding=\"UTF-8\"?>\n<!DOCTYPE plist PUBLIC \"-//Apple//DTD PLIST 1.0//EN\" \"http://www.apple.com/DTDs/PropertyList-1.0.dtd\">\n<plist version=\"1.0\">\n<dict>\n"
            "    <key>CFBundleExecutable</key>\n    <string>" + to_str(appExe.filename()) + "</string>\n"
            "    <key>CFBundleIdentifier</key>\n    <string>" + pc.meta.companyName + "." + pc.meta.name + "</string>\n"
            "    <key>CFBundleName</key>\n    <string>" + pc.meta.name + "</string>\n"
            "    <key>CFBundleVersion</key>\n    <string>" + pc.meta.version + "</string>\n"
            "    <key>CFBundleShortVersionString</key>\n    <string>" + pc.meta.version + "</string>\n"
            "    <key>CFBundleIconFile</key>\n    <string>AppIcon</string>\n</dict>\n</plist>\n";
        std::ofstream out(contentsDir / "Info.plist"); out << plist;
    }

    if (!debug && targetSys == "linux" && guiMode) {
        fs::path linuxExe = outExe.parent_path() / outExe.stem();
        fs::rename(outExe, linuxExe, ec);
        if (ec) {
            fs::copy_file(outExe, linuxExe, fs::copy_options::overwrite_existing, ec);
            fs::remove(outExe, ec);
        }

        std::string desktopContent = 
            "[Desktop Entry]\nType=Application\n"
            "Name=" + pc.meta.name + "\nComment=" + pc.meta.note + "\n"
            "Exec=" + to_str(linuxExe) + "\nVersion=" + pc.meta.version + "\nTerminal=false\n";
        if (!pc.meta.icon.empty()) {
            fs::path iconPath = fs::path(pc.meta.icon);
            if (iconPath.is_relative()) iconPath = pc.rootDir / iconPath;
            if (fs::exists(iconPath)) {
                fs::path dstIcon = outExe.parent_path() / iconPath.filename();
                fs::copy_file(iconPath, dstIcon, fs::copy_options::overwrite_existing, ec);
                std::string iconPathStr = to_str(dstIcon);
                for (char& c : iconPathStr) if (c == '\\') c = '/';
                desktopContent += "Icon=" + iconPathStr + "\n";
            }
        }
        fs::path desktopFile = outExe.parent_path() / (pc.meta.name + ".desktop");
        std::ofstream out(desktopFile); out << desktopContent;
    }

    // 10. ?DLL
    if (copyDlls || copyRuntimeDlls)
        voxBuildProgress("  Copying runtime DLLs");
    if (copyDlls) {
        for (const auto& binDir : dllDirs) {
            for (const auto& entry : fs::directory_iterator(binDir)){
                if (entry.path().extension() == ".dll") {
                    fs::copy_file(entry.path(), outExe.parent_path() / entry.path().filename(), fs::copy_options::overwrite_existing, ec);
                }
            }
        }
    }

    if (copyRuntimeDlls) {
        for (const char* dllName : {"libgcc_s_seh-1.dll", "libstdc++-6.dll", "libwinpthread-1.dll"}) {
            fs::path srcDll = gxx.parent_path() / dllName;
            std::error_code dec;
            if (!fs::exists(srcDll, dec)) continue;
            fs::copy_file(srcDll, outExe.parent_path() / dllName,
                          fs::copy_options::overwrite_existing, dec);
            if (dec) {
                std::cerr << "[vox] warning: cannot copy " << dllName << ": "
                          << dec.message() << "\n";
            }
        }
    }

    // 11. 
    if (!debug) voxBuildProgress("  Updating build cache");
    if (!debug && ret == 0 && fs::exists(outExe) && !cacheExe.empty()) {
        fs::copy_file(outExe, cacheExe, fs::copy_options::overwrite_existing, ec);
    }
    return true;
}

// ============================================================
// ?
// ============================================================
static int cmdHelp(){
    std::cout <<
        "Vox compiler CLI (v" << VOX_VERSION << ")\n\n"
        "Usage:\n"
        "  vox run <file.vox> [options]    Compile and run immediately\n"
        "    -v, --verbose [mode]  Print detailed logs (modes: source, ast, c, all)\n"
        "    -g, --gui                     Build as GUI app\n"
        "    -O, --op                      Enable O2 optimization\n\n"
        "    -d, --debug                   Fast debug build: skip cache, resource embedding,\n"
        "                                  packaging; add -fno-stack-protector for faster iteration\n"
        "    --hot                         Run through a persistent DLL runner and watch changes\n"
        "    --nowarning                   suppress all warnings\n"
        "    -k, --keepgoing               List all type errors at once\n\n"
        "  vox build <file.vox|exe> [options] Compile into a distributable package\n"
        "    -O, --op                      Use O2 optimization (default for build)\n"
        "    -v, --verbose                 Print detailed logs\n"
        "    -g, --gui                     Build as GUI app (no console window)\n"
        "    -w, --window                  Copy dependency DLLs next to exe\n"
        "    -s, --standalone              Static link (single executable if possible)\n"
        "    --folder <dir>                Bundle an entire folder into the exe\n"
        "    --file <path>                 Bundle a single file into the exe\n"
        "    -o <name>                     Output file name\n"
        "    --system <os>                 Target OS: windows, linux, macos\n"
        "    --company <name>              Set company name metadata\n"
        "    --url <url>                   Set company URL metadata\n"
        "    --icon <path>                 Set exe icon\n"
        "    --version <ver>               Set product version\n"
        "    --note <text>                 Set description/note\n"
        "    --dev <name>                  Add a developer\n\n"
        "    --nowarning                   suppress all warnings\n\n"
        "  vox template <tmpl> <name>      Create a new project from template\n"
        "  vox fmt <file.v> [--check] [--stdout]  Format a Vox source file\n"
        "  vox lint <file.v> [--fix]       Check/fix naming (camelCase/PascalCase)\n"
        "  vox install-extension [path]    Install Vox VSCode extension (.vsix)\n"
        "  vox config <key> [value]        Set or view config (e.g. cpp <path>)\n"
        "  vox cpp <MinGW-root>            Alias for config cpp\n"
        "  vox warm                        Prebuild standard module objects/PCH\n"
        "  vox clean                       Clear compilation cache\n"
        "  vox -V | -version               Print version\n";
    return 0;
}

static int cmdConfig(const std::string& key, const std::string& val) {
    auto config = readConfig();
    if (val.empty()) {
        if (config.count(key)) std::cout << config[key] << "\n";
        else std::cout << "Not set.\n";
        return 0;
    }
    std::string stored = val;
    if (key == "developers") {
        auto names = voxSplitDeveloperNames(val);
        if (names.empty()) {
            std::cerr << "Invalid developers list: " << val << "\n";
            return 1;
        }
        stored = voxJoinDeveloperNames(names);
    }
    if (key == "cpp") config["mingw"] = stored;
    else config[key] = stored;
    if (writeConfig(config)) {
        std::cout << "Config updated: " << key << " = " << stored << "\n";
        return 0;
    }
    return 1;
}

static int cmdTemplate(const std::string& tmplName, const std::string& projName) {
    fs::path tmplDir = exeDir() / "Template" / tmplName;
    if (!fs::exists(tmplDir) || !fs::is_directory(tmplDir)) {
        std::cerr << "Template not found: " << tmplName << " (Looked in " << to_str(tmplDir) << ")\n";
        return 1;
    }
    fs::path targetDir = fs::current_path() / projName;
    if (fs::exists(targetDir)) {
        std::cerr << "Target directory already exists: " << to_str(targetDir) << "\n";
        return 1;
    }
    
    // 1. ?
    std::error_code ec;
    fs::copy(tmplDir, targetDir, fs::copy_options::recursive, ec);
    if (ec) { std::cerr << "Copy failed: " << ec.message() << "\n"; return 1; }
    
    // 2. ?__PROJECT_NAME__
    for (auto& p : fs::recursive_directory_iterator(targetDir)) {
        if (p.is_regular_file()) {
            std::string content = readFileText(p.path());
            if (content.find("__PROJECT_NAME__") != std::string::npos) {
                size_t pos = 0;
                while ((pos = content.find("__PROJECT_NAME__", pos)) != std::string::npos) {
                    content.replace(pos, 16, projName);
                    pos += projName.length();
                }
                // ??std::ios::binary?Windows ?\r\n ?\r\r\n
                std::ofstream out(p.path(), std::ios::binary);
                out << content;
            }
        }
    }

    // 3.  vox.json
    fs::path targetJson = targetDir / "vox.json";
    fs::path targetToml = targetDir / "vox.toml";
    if (!fs::exists(targetJson) && !fs::exists(targetToml)) {
        auto gConfig = readConfig();
        std::string company = gConfig.count("company-name") ? gConfig["company-name"] : "unknown";
        std::string url = gConfig.count("company-url") ? gConfig["company-url"] : "unknown";
        std::string devs = gConfig.count("developers") ? gConfig["developers"] : "Your Name";
        
        // ?
        std::string devJson = "[";
        bool first = true;
        for (const auto& dev : voxSplitDeveloperNames(devs)) {
            if (dev.empty()) continue;
            if (!first) devJson += ", ";
            first = false;
            devJson += "\"" + dev + "\"";
        }
        devJson += "]";

        // ? > exe > ?
        std::string finalIconJson = "\"\""; // 
        fs::path srcIcon;
        
        // 1. 
        if (gConfig.count("icon")) {
            srcIcon = fs::path(gConfig["icon"]);
            if (!srcIcon.is_absolute()) srcIcon = exeDir() / srcIcon;
        }
        
        // 2. ?exe ?"Vox Logo.ico"
        if (!fs::exists(srcIcon)) {
            std::vector<std::string> defaultNames = {"Vox Logo.ico", "vox logo.ico", "Vox Logo.png", "vox logo.png", "icon.ico"};
            for (const auto& name : defaultNames) {
                if (fs::exists(exeDir() / name)) {
                    srcIcon = exeDir() / name;
                    break;
                }
            }
        }
        
        // 3. ?exe 1?
        if (!fs::exists(srcIcon)) {
            std::vector<std::string> tmplNames = {"Vox Logo.ico", "vox logo.ico", "Vox Logo.png", "vox logo.png"};
            for (const auto& name : tmplNames) {
                if (fs::exists(targetDir / name)) {
                    srcIcon = targetDir / name;
                    break;
                }
            }
        }
        
        // ?JSON
        if (fs::exists(srcIcon)) {
            std::string iconName = to_str(srcIcon.filename());
            fs::path dstIcon = targetDir / iconName;
            if (srcIcon != dstIcon) {
                fs::copy_file(srcIcon, dstIcon, fs::copy_options::overwrite_existing, ec);
            }
            if (!ec) finalIconJson = "\"./" + iconName + "\"";
        }

        std::string jsonContent = 
            "{\n"
            "    \"vox\": {\n"
            "        \"name\": \"" + projName + "\",\n"
            "        \"version\": \"1.0.0\",\n"
            "        \"companyName\": \"" + company + "\",\n"
            "        \"companyUrl\": \"" + url + "\",\n"
            "        \"icon\": " + finalIconJson + ",\n"
            "        \"Note\": \"project\",\n"
            "        \"Developers\": " + devJson + "\n"
            "    }\n"
            "}\n";
            
        std::ofstream out(targetJson);
        out << jsonContent;
    }

    std::cout << "Project '" << projName << "' created from template '" << tmplName << "'.\n";
    return 0;
}

// ?
static int doBuild(const std::string& fileStr, bool verbose, bool showSource, bool showAst, bool showC, bool window, bool gui, bool optimize, bool standalone, const MetaData& cliMeta, bool doRun, bool debug) {
    // Avox build ?TU?
    if (!optimize && !standalone && std::getenv("VOX_HOT") &&
        std::getenv("VOX_MODULE_OBJECTS") == nullptr) {
#if defined(_WIN32)
        _putenv_s("VOX_MODULE_OBJECTS", "1");
#else
        setenv("VOX_MODULE_OBJECTS", "1", 1);
#endif
    }
    if (doRun && std::getenv("VOX_HOT")) {
#if defined(_WIN32)
        _putenv_s("VOX_RUN_MODE", "1");
#else
        setenv("VOX_RUN_MODE", "1", 1);
#endif
        if (std::getenv("VOX_SPLIT_DIR") == nullptr) {
            std::string abs = to_str(fs::absolute(fileStr));
            fs::path dir = vox_cache_root() / "run" / "_shared";
            std::error_code de; fs::create_directories(dir, de);
            std::string ds = to_str(dir);
#if defined(_WIN32)
            _putenv_s("VOX_SPLIT_DIR", ds.c_str());
#else
            setenv("VOX_SPLIT_DIR", ds.c_str(), 1);
#endif
        }
        // ?t6917??VOX_SPLIT_DIR ?
        //   "cannot open output file ... No such file or directory"?
        {
            const char* sd = std::getenv("VOX_SPLIT_DIR");
            if (sd && *sd) {
                std::error_code de;
                fs::create_directories(fs::path(sd), de);
            }
        }
    }
    // --window ?`vox build` `vox run` ?runner?
    // ?DLL ?PATH ?Lib/Code/vendor ?
    if (doRun && window && std::getenv("VOX_HOT_CHILD") == nullptr) {
        std::cout << "[vox] note: 'vox run' loads dependency DLLs from Lib/Code/vendor via PATH, "
                     "so --window copies nothing. Use 'vox build --window' to copy them next to the exe.\n";
    }


    fs::path src = fs::path(fileStr);
    if (!fs::exists(src)){ std::cerr << "File not found: " << to_str(src) << "\n"; return 1; }
    fs::path srcAbs = fs::absolute(src);
    fs::path includeDir = srcAbs.parent_path();
    std::string code = readFileText(srcAbs);

    if (code.empty()){
        std::cerr << "[vox] Empty file or cannot open file.\n";
        return 1;
    }

    std::vector<std::string> searchDirs;
    searchDirs.push_back(to_str(includeDir));
    for (const auto& d : g_extraSearchDirs) searchDirs.push_back(d);
    searchDirs.push_back(to_str(exeDir()));
    searchDirs.push_back(to_str(exeDir() / "Lib"));
    searchDirs.push_back(to_str(fs::current_path()));

    std::string generated;
    try {
        if (showSource) {
            std::cout << "\nSource Code:\n" << code << std::endl;
        }

        auto stageStart = std::chrono::steady_clock::now();

        Lexer lexer(code, to_str(src));
        std::vector<Token> tokens = lexer.tokenize();

        auto afterLex = std::chrono::steady_clock::now();

        Parser parser(tokens, code, to_str(srcAbs),
                      to_str(includeDir), nullptr, searchDirs);
        voxApplyParserFlags(parser, /*allowKeepGoing=*/doRun);

        AstNodePtr ast = parser.parse();

        if (std::getenv("VOX_DUMP_SPLIT") || std::getenv("VOX_MODULE_OBJECTS")) {
            if (auto prog = std::dynamic_pointer_cast<ProgramNode>(ast)) {
                std::ofstream h(vox_split_dir(includeDir) / "vox_modules.hpp", std::ios::binary);
                std::ofstream c(vox_split_dir(includeDir) / "vox_modules.cpp", std::ios::binary);
                h << prog->toCModuleHeader();
                c << prog->toCModuleImpl();
            }
        }

        auto afterParse = std::chrono::steady_clock::now();

        // ?-k S?warning ?error?
        if (doRun && !parser.errors().empty()){
            // ?
            auto emit = [](const std::string& s){
                if (s.empty()) return;
                std::cerr << s;
                if (s.back() != '\n') std::cerr << "\n";
            };

            struct Item {
                int line, col;
                bool isError;
                const std::string* text;
            };
            std::vector<Item> all;
            all.reserve(parser.warnings().size() + parser.errors().size());

            for (size_t i = 0; i < parser.warnings().size(); ++i){
                auto loc = (i < parser.warningLocs().size())
                         ? parser.warningLocs()[i] : std::make_pair(0, 0);
                all.push_back({loc.first, loc.second, false, &parser.warnings()[i]});
            }
            for (size_t i = 0; i < parser.errors().size(); ++i){
                auto loc = (i < parser.errorLocs().size())
                         ? parser.errorLocs()[i] : std::make_pair(0, 0);
                all.push_back({loc.first, loc.second, true, &parser.errors()[i]});
            }
            std::stable_sort(all.begin(), all.end(),
                [](const Item& a, const Item& b){
                    if (a.line != b.line) return a.line < b.line;
                    return a.col < b.col;
                });

            int shown = 0;
            for (const auto& it : all){
                if (g_errorLimit > 0 && shown >= g_errorLimit){
                    std::cerr << "... " << (all.size() - shown) << " more diagnostic(s) not shown\n";
                    break;
                }
                emit(*it.text);
                ++shown;
            }

            if (!parser.warnings().empty())
                std::cerr << parser.warnings().size() << " warning(s) generated.\n";
            std::cerr << parser.errors().size() << " error(s) generated.\n";
            return 1;
        }

        if (showAst) {
            std::cout << "\nAST:\n" << ast->toString() << std::endl;
        }

        // ??try?k 1?
        try {
            parser.typeCheckProgram(ast);
        } catch (const CompileError& e){
            if (!(doRun && g_keepGoing)) throw;
            std::ostringstream os;
            os << e.path() << ":" << e.line() << ":"
               << (e.caretCol() >= 0 ? e.caretCol() : 1) << ": error: "
               << e.message() << "\n"
               << "    " << e.code() << "\n";
            if (e.caretCol() >= 0){
                std::string cl(e.caretCol(), ' '); cl += '^';
                for (int i = 1; i < e.caretLen(); ++i) cl += '~';

                os << "    " << cl << "\n";
            }
            std::cerr << os.str();
            std::cerr << "1 error(s) generated.\n";
            return 1;
        }

        auto afterType = std::chrono::steady_clock::now();
        generated = ast->toC();
        auto afterCodegen = std::chrono::steady_clock::now();

        // ?vox build ?modules + app ?TU17
        if (std::getenv("VOX_MODULE_OBJECTS") && std::getenv("VOX_RUN_MODE") == nullptr) {
            if (auto prog = std::dynamic_pointer_cast<ProgramNode>(ast)) {
                std::size_t split = vox_codegen_program_split();
                if (split >= generated.size()) {
                    std::ofstream h(vox_split_dir(includeDir) / "vox_modules.hpp", std::ios::binary);
                    std::ofstream c(vox_split_dir(includeDir) / "vox_modules.cpp", std::ios::binary);
                    if (h && c) {
                        h << prog->toCModuleHeader();
                        c << prog->toCModuleImpl();
                        std::ofstream app(vox_split_dir(includeDir) / "vox_app.cpp", std::ios::binary);
                        app << "#include \"vox_modules.hpp\"\n\n";
                        app << prog->toCRootEnums() << "\n";
                        app << prog->toCRootExceptionClasses() << "\n";
                        app << prog->toCRootForwardDecls() << "\n";
                        app << prog->toCRootSignals() << "\n";
                        app << prog->toCRootUsings() << "\n";
                        app << prog->toCRootNamespaces() << "\n";
                    }
                }
            }
        }

        if (std::getenv("VOX_DUMP_SPLIT") || std::getenv("VOX_MODULE_OBJECTS")) {
            std::size_t split = vox_codegen_program_split();
            if (split < generated.size()) {
                std::ofstream app(vox_split_dir(includeDir) / "vox_app.cpp", std::ios::binary);
                app << "#include \"vox_modules.hpp\"\n\n";
                if (split == 0) {
                    app << generated;
                } else {
                    if (auto prog = std::dynamic_pointer_cast<ProgramNode>(ast)) {
                        app << prog->toCRootEnums() << "\n";
                        app << prog->toCRootExceptionClasses() << "\n";
                        app << prog->toCRootForwardDecls() << "\n";
                        app << prog->toCRootSignals() << "\n";
                        app << prog->toCRootUsings() << "\n";
                        app << prog->toCRootNamespaces() << "\n";
                    }
                    app << generated.substr(split);
                }

                if (std::getenv("VOX_RUN_MODE")) {
                    if (auto prog = std::dynamic_pointer_cast<ProgramNode>(ast)) {
                        fs::path ph = vox_split_dir(includeDir) / "vox_app_prefix.hpp";
                        fs::path pc = vox_split_dir(includeDir) / "vox_app_prefix.cpp";
                        fs::path pm = vox_split_dir(includeDir) / "vox_app_main.cpp";
                        { std::ofstream h(ph, std::ios::binary); h << prog->toCRootHeader(); }
                        { std::ofstream c(pc, std::ios::binary); c << "#include \"vox_app_prefix.hpp\"\n\n" << prog->toCRootImpl(); }
                        std::ofstream um(vox_split_dir(includeDir) / "vox_app_units.txt", std::ios::binary);
                        int ui = 0;
                        // ??const 1?
                        const std::set<std::string> constFieldClasses = prog->constFieldClassNames();
                        for (const auto& stmt : prog->statements){
                            std::string code; std::string cn;
                            if (stmt->isClassLike(cn)) code = stmt->toCImpl();
                            else if (auto fn = std::dynamic_pointer_cast<FunctionDeclNode>(stmt)){
                                bool variadicFn = false;
                                for (const auto& p : fn->params) if (p.isVariadic) variadicFn = true;
                                if (!fn->isExtern && fn->body && fn->templateParams.empty() && !variadicFn) code = fn->toC();
                            } else if (auto var = std::dynamic_pointer_cast<VariableDeclNode>(stmt)){
                                // ?E?main ?
                                //   ?`Window c = init();` vox run ?DLL ?
                                //   DllMainloader lockSDL ?
                                //   loader lock???
                                if (var->isGlobal) {
                                    code = prog->globalStorageToC(*var, constFieldClasses, "");
                                } else {
                                    code = var->toC();
                                }
                                for (std::size_t p = 0; (p = code.find("[=]", p)) != std::string::npos; ) code.replace(p, 3, "[]");
                                for (std::size_t p = 0; (p = code.find("[&]", p)) != std::string::npos; ) code.replace(p, 3, "[]");
                            } else if (auto ns = std::dynamic_pointer_cast<NamespaceNode>(stmt)){
                                if (ns->name.rfind("vox_mod_", 0) != 0) code = ns->toCImpl();
                            }
                            if (code.empty()) continue;
                            if (code.find("co_await") != std::string::npos ||
                                code.find("co_return") != std::string::npos ||
                                code.find("vox_task") != std::string::npos ||
                                code.find("vox::Task") != std::string::npos ||
                                code.find("vox::Signal") != std::string::npos ||
                                code.find("vox::Reactive") != std::string::npos ||
                                code.find("vox::Dynamic") != std::string::npos) {
#if defined(_WIN32)
                                _putenv_s("VOX_APP_FULL", "1");
#else
                                setenv("VOX_APP_FULL", "1", 1);
#endif
                            }
                            std::string first = code.substr(0, code.find('\n'));
                            if (first.rfind("vox_g_", 0) == 0 && first.find('=') != std::string::npos) {
#if defined(_WIN32)
                                _putenv_s("VOX_APP_FULL", "1");
#else
                                setenv("VOX_APP_FULL", "1", 1);
#endif
                            }
                            fs::path uf = vox_split_dir(includeDir) / ("vox_app_unit_" + std::to_string(ui++) + ".cpp");
                            { std::ofstream u(uf, std::ios::binary); u << "#include \"vox_app_prefix.hpp\"\n\n" << code; }
                            um << to_str(uf.filename()) << "\n";
                        }
                        auto mp = generated.find("int main(");
                        if (mp != std::string::npos) {
                            std::ofstream m(pm, std::ios::binary);
                            m << "#include \"vox_app_prefix.hpp\"\n" << generated.substr(mp);
                        }
                    }
                }
            }
        }

        if (showC) {
            std::cout << "\nGenerated C Code:\n" << generated << std::endl;
        }

        for (const auto& w : parser.warnings()) {
            std::cerr << (g_color_enabled ? "\033[33m" : "") << w << (g_color_enabled ? "\033[0m" : "") << "\n";
        }

        if (vox_timing_on()) {
            auto ms = [](std::chrono::steady_clock::time_point a, std::chrono::steady_clock::time_point b){
                return std::chrono::duration<double>(b - a).count();
            };
            std::fprintf(stderr, "[timing] lex=%.2f parse=%.2f type=%.2f codegen=%.2f files=%.2f\n",
                         ms(stageStart, afterLex), ms(afterLex, afterParse),
                         ms(afterParse, afterType), ms(afterType, afterCodegen),
                         ms(afterCodegen, std::chrono::steady_clock::now()));
        }
    } catch (const CompileError& e){
        std::string typeName = (e.kind() >= 0 && e.kind() < (int)exceptions.size()) ? exceptions[e.kind()] : "UnknownException";
        std::cout << (g_color_enabled ? "\033[1;31m" : "") << "Traceback:\n  File <" << e.path() << "> line " << e.line() << "\033[0m\n";
        std::cout << "    " << e.code() << "\n";
        if (e.caretCol() >= 0) {
            std::string cl(e.caretCol(), ' '); cl += '^';
            for (int i = 1; i < e.caretLen(); ++i) cl += '~';
            std::cout << "    \033[1;31m" << cl << "\033[0m\n";
        }
        std::cout << "\033[1;31m" << typeName << "\033[0m: " << e.message() << "\n";
        return 1;
    } catch (const std::exception& e) { std::cerr << "Fatal: " << e.what() << "\n"; return 1; }

    ProjectConfig pc;
    if (!debug) {
        pc = loadProjectConfig(includeDir);
        if (!cliMeta.companyName.empty() && cliMeta.companyName != "unknown") pc.meta.companyName = cliMeta.companyName;
        if (!cliMeta.companyUrl.empty() && cliMeta.companyUrl != "unknown") pc.meta.companyUrl = cliMeta.companyUrl;
        if (!cliMeta.icon.empty()) pc.meta.icon = cliMeta.icon;
        if (!cliMeta.version.empty() && cliMeta.version != "1.0.0") pc.meta.version = cliMeta.version;
        if (!cliMeta.note.empty() && cliMeta.note != "project") pc.meta.note = cliMeta.note;
        if (!cliMeta.developers.empty()) pc.meta.developers = cliMeta.developers;
        if (!cliMeta.targetSystem.empty()) pc.meta.targetSystem = cliMeta.targetSystem;
    }

    fs::path outExe = srcAbs;
    outExe.replace_extension(exeSuffix());
    if (std::getenv("VOX_RUN_MODE")) {
        unsigned long long rh = vox_fnv1a(to_str(srcAbs), 1469598103934665603ull);
        outExe = vox_split_dir(includeDir) / ("vox_runner_" + vox_hex64(rh) + exeSuffix());
    }

    std::string err;
    auto tCompile = std::chrono::steady_clock::now();
    if (!compileToExe(generated, outExe, includeDir, searchDirs, err, verbose, window, gui, optimize, standalone, pc, debug, !doRun)){
        std::cerr << err << "\n"; return 1;
    }
    if (vox_timing_on()) {
        std::fprintf(stderr, "[timing] compile=%.2fs\n", vox_lap(tCompile));
    }

    if (doRun && std::getenv("VOX_HOT") && !std::getenv("VOX_HOT_CHILD")) {
        std::string hotLog = to_str(vox_split_dir(includeDir) / "hot.log");
#if defined(_WIN32)
        _putenv_s("VOX_HOT_LOG", hotLog.c_str());
#else
        setenv("VOX_HOT_LOG", hotLog.c_str(), 1);
#endif
        std::ofstream hl(hotLog, std::ios::binary); hl << "start\n"; hl.close();
        auto hotAppend = [&](const std::string& s) {
            std::ofstream f(hotLog, std::ios::app);
            if (f) f << s << "\n";
        };
        void* hotHost = nullptr;
        auto launchHost = [&]() -> void* {
#if defined(_WIN32)
            std::string hs = "\"" + to_str(outExe) + "\"" + vox_program_args_cmdline();
            int wlen = MultiByteToWideChar(CP_UTF8, 0, hs.c_str(), -1, NULL, 0);
            std::wstring wcmd(wlen, 0);
            MultiByteToWideChar(CP_UTF8, 0, hs.c_str(), -1, &wcmd[0], wlen);
            STARTUPINFOW si = {0}; si.cb = sizeof(si);
            PROCESS_INFORMATION pi = {0};
            if (CreateProcessW(NULL, &wcmd[0], NULL, NULL, 1, 0, NULL, NULL, &si, &pi)) {
                CloseHandle(pi.hThread);
                return pi.hProcess;
            }
            return nullptr;
#else
            std::string launch = "\"" + to_str(outExe) + "\" &";
            std::system(launch.c_str());
            return nullptr;
#endif
        };
#if defined(_WIN32)
        _putenv_s("VOX_PARENT_PID", std::to_string(GetCurrentProcessId()).c_str());
#endif
        hotHost = launchHost();
        std::error_code te;
        auto last = fs::last_write_time(srcAbs, te);
        fs::path manifestPath = vox_split_dir(includeDir) / "vox_app.manifest";
        std::cout << "[vox hot] watching " << fileStr << "\n" << std::flush;
        for (;;) {
#if defined(_WIN32)
            if (hotHost && WaitForSingleObject(hotHost, 0) == 0) return 0;
#endif
            std::this_thread::sleep_for(std::chrono::milliseconds(400));
            std::error_code ce;
            auto now = fs::last_write_time(srcAbs, ce);
            if (ce || now == last) continue;
            last = now;
            hotAppend("watch-trigger");

            std::error_code me;
            auto manifestBefore = fs::last_write_time(manifestPath, me);
            auto tRebuild = std::chrono::steady_clock::now();

#if defined(_WIN32)
            _putenv_s("VOX_HOT_CHILD", "1");
#else
            setenv("VOX_HOT_CHILD", "1", 1);
#endif
            hotAppend("rebuild-start");
            int rc = doBuild(fileStr, verbose, showSource, showAst, showC, window, gui,
                             optimize, standalone, cliMeta, true, debug);
            hotAppend(rc == 0 ? "rebuild-done" : "rebuild-failed");
#if defined(_WIN32)
            _putenv_s("VOX_HOT_CHILD", "");
#else
            unsetenv("VOX_HOT_CHILD");
#endif
            if (rc != 0) {
                std::cerr << "[vox hot] rebuild failed\n";
                continue;
            }
            double secs = std::chrono::duration<double>(
                std::chrono::steady_clock::now() - tRebuild).count();
            char secBuf[64];
            std::snprintf(secBuf, sizeof(secBuf), "%.1f", secs);

            // ??manifest ??
            std::error_code me2;
            auto manifestAfter = fs::last_write_time(manifestPath, me2);
            if (!me2 && !me && manifestAfter == manifestBefore) {
                std::cout << "[vox hot] no code change (" << secBuf << "s), app kept running\n"
                          << std::flush;
                continue;
            }

#if defined(_WIN32)
            // ??vox_user_main ?
            //   ?runner?DLL ?
            if (hotHost) {
                TerminateProcess(hotHost, 0);
                WaitForSingleObject(hotHost, 5000);
                CloseHandle(hotHost);
                hotHost = nullptr;
            }
            // ??DLL?DLL ?manifest ?--hot ?MB
            {
                std::ifstream mf(manifestPath);
                std::string keep;
                std::getline(mf, keep);
                std::error_code re;
                fs::path sd = vox_split_dir(includeDir);
                for (auto& e : fs::directory_iterator(sd, re)) {
                    std::string fn = to_str(e.path().filename());
                    if (fn.rfind("vox_app_", 0) == 0 && fn.size() > 4 &&
                        fn.substr(fn.size() - 4) == ".dll" &&
                        to_str(e.path()) != keep) {
                        std::error_code r2;
                        fs::remove(e.path(), r2);
                    }
                }
            }
            hotHost = launchHost();
            std::cout << "[vox hot] rebuilt in " << secBuf << "s, restarted\n" << std::flush;
#else
            std::cout << "[vox hot] rebuilt in " << secBuf << "s\n" << std::flush;
#endif
        }
    }

    if (doRun && !std::getenv("VOX_HOT_CHILD")) {
        std::string currentSys = "unknown";
#ifdef _WIN32
        currentSys = "windows";
#elif __APPLE__
        currentSys = "macos";
#else
        currentSys = "linux";
#endif
        std::string target = pc.meta.targetSystem.empty() ? currentSys : pc.meta.targetSystem;
        if (target == currentSys) {
            if (verbose) std::cout << "Running...\n";
            std::string runCommand = "\"" + to_str(outExe) + "\"" + vox_program_args_cmdline();

#if defined(_WIN32)
            // ?exe  vendor ?DLL  PATH
            {
                std::string dp;
                auto add = [&](const fs::path& p) {
                    std::error_code ec;
                    if (fs::exists(p, ec)) dp += to_str(p) + ";";
                };
                add(g_vox_runtime_dir / "vendor" / "SDL3" / "install" / "bin");
                add(g_vox_runtime_dir / "vendor" / "SDL3" / "x86_64-w64-mingw32" / "bin");
                add(g_vox_runtime_dir / "vendor" / "ffmpeg" / "bin");
                if (const char* oldPath = std::getenv("PATH")) dp += oldPath;
                _putenv_s("PATH", dp.c_str());
            }
#endif
            int runResult = run_process(runCommand,
                fs::path(fileStr).parent_path(),
                gxxPath().parent_path());

            std::cerr << "[vox] executable exit code: " << runResult << "\n";

            return runResult;
        } else {
            std::cout << "Cross-compiled to " << target << ". Cannot run on " << currentSys << ".\n";
        }
    } else {
        // ?--hot ?"Build succeeded"?rebuild ?
        if (std::getenv("VOX_HOT_CHILD") == nullptr)
            std::cout << "Build succeeded: " << to_str(outExe) << "\n";
    }
    return 0;
}

static int cmdBuildBundle(const fs::path& outFile, const fs::path& exePath, 
                          const std::vector<fs::path>& folders, const std::vector<fs::path>& files) {
    std::cout << "Bundling resources into standalone executable...\n";
    voxBuildProgress("  Reading executable for bundling");
    
    std::ifstream inExe(exePath, std::ios::binary);
    if (!inExe) { std::cerr << "Cannot open input executable: " << to_str(exePath) << "\n"; return 1; }
    std::vector<char> exeData((std::istreambuf_iterator<char>(inExe)), std::istreambuf_iterator<char>());
    inExe.close();

    std::ofstream out(outFile, std::ios::binary);
    if (!out) { std::cerr << "Cannot create output file.\n"; return 1; }
    
    out.write(exeData.data(), exeData.size());

    struct BundleEntry { std::string path; uint64_t offset; uint64_t size; };
    std::vector<BundleEntry> index;
    uint64_t currentOffset = exeData.size(); 

    auto wildcardToRegex = [](const std::string& wildcard) {
        std::string regexStr;
        for (char c : wildcard) {
            if (c == '*') regexStr += ".*";
            else if (c == '?') regexStr += ".";
            else if (std::string(".^$|()[]{}*+?\\").find(c) != std::string::npos) {
                regexStr += "\\";
                regexStr += c;
            } else {
                regexStr += c;
            }
        }
        return std::regex(regexStr, std::regex_constants::icase);
    };

    auto addRes = [&](const fs::path& realPath, const std::string& virtualPath) {
        std::ifstream f(realPath, std::ios::binary);
        if (!f) return;
        f.seekg(0, std::ios::end);
        uint64_t sz = f.tellg();
        f.seekg(0, std::ios::beg);
        
        BundleEntry entry;
        entry.path = virtualPath;
        entry.offset = currentOffset;
        entry.size = sz;
        index.push_back(entry);
        
        if (sz > 0) {
            std::vector<char> buf(sz);
            f.read(buf.data(), sz);
            out.write(buf.data(), sz);
            currentOffset += sz;
        }
    };

    voxBuildProgress("  Collecting resource folders");
    for (const auto& folder : folders) {
        std::string folderStr = to_str(folder);
        if (folderStr.find('*') != std::string::npos || folderStr.find('?') != std::string::npos) {
            fs::path parent = folder.parent_path();
            if (parent.empty()) parent = fs::current_path();
            std::string pattern = to_str(folder.filename());
            std::regex reg = wildcardToRegex(pattern);
            
            if (fs::exists(parent) && fs::is_directory(parent)) {
                for (const auto& entry : fs::directory_iterator(parent)) {
                    if (entry.is_directory() && std::regex_match(to_str(entry.path().filename()), reg)) {
                        std::string baseFolder = to_str(entry.path().filename());
                        for (const auto& p : fs::recursive_directory_iterator(entry.path())) {
                            if (p.is_regular_file()) {
                                std::string relPath = baseFolder + "/" + to_str(fs::relative(p.path(), entry.path()));
                                addRes(p.path(), relPath);
                            }
                        }
                    }
                }
            }
        } else {
            if (!fs::exists(folder) || !fs::is_directory(folder)) continue;
            std::string baseFolder = to_str(folder.filename());
            for (const auto& p : fs::recursive_directory_iterator(folder)) {
                if (p.is_regular_file()) {
                    std::string relPath = baseFolder + "/" + to_str(fs::relative(p.path(), folder));
                    addRes(p.path(), relPath);
                }
            }
        }
    }

    voxBuildProgress("  Collecting resource files");
    for (const auto& file : files) {
        std::string fileStr = to_str(file);
        if (fileStr.find('*') != std::string::npos || fileStr.find('?') != std::string::npos) {
            fs::path parent = file.parent_path();
            if (parent.empty()) parent = fs::current_path();
            std::string pattern = to_str(file.filename());
            std::regex reg = wildcardToRegex(pattern);
            
            if (fs::exists(parent) && fs::is_directory(parent)) {
                for (const auto& entry : fs::directory_iterator(parent)) {
                    if (entry.is_regular_file() && std::regex_match(to_str(entry.path().filename()), reg)) {
                        addRes(entry.path(), to_str(entry.path().filename()));
                    }
                }
            }
        } else {
            if (fs::exists(file) && fs::is_regular_file(file)) {
                addRes(file, to_str(file.filename()));
            }
        }
    }

    voxBuildProgress("  Writing bundle index");
    std::string json = "{\n";
    for (size_t i = 0; i < index.size(); ++i) {
        json += "  \"" + index[i].path + "\": {\"offset\": " + std::to_string(index[i].offset) 
             + ", \"size\": " + std::to_string(index[i].size) + "}";
        if (i < index.size() - 1) json += ",";
        json += "\n";
    }
    json += "}";

    out.write(json.data(), json.size());

    uint64_t jsonSize = json.size();
    out.write(reinterpret_cast<const char*>(&jsonSize), sizeof(jsonSize));
    const char magic[8] = {'V','O','X','P','A','C','K','\0'};
    out.write(magic, 8);
    
    out.close();
    voxBuildProgress("  Bundle complete");
    std::cout << "?Standalone executable created: " << to_str(outFile) << "\n";
    std::cout << "   Bundled " << index.size() << " resources.\n";
    return 0;
}

static int cmdWarm(bool verbose);

static int cmdRun(const std::string& fileStr, bool verbose, bool showSource, bool showAst, bool showC, bool window, bool gui, bool optimize, bool debug) {
    fs::path warmCache = exeDir() / "Lib" / "Code" / ".voxcache" / "modules";
    if (!fs::exists(warmCache)) {
        if (verbose) std::cout << "[warm] prebuilding standard module cache...\n";
        cmdWarm(false);
    }
    return doBuild(fileStr, verbose, showSource, showAst, showC, window, gui, optimize, false, MetaData(), true, debug);
}

static int cmdWarm(bool verbose) {
    fs::path dir = vox_cache_root() / "warm";
    std::error_code ec; fs::create_directories(dir, ec);
    fs::path src = dir / "warm.v";
    { std::ofstream o(src, std::ios::binary); o << "using Code;\nDebug.log(\"warm\");\n"; }
    int rc = doBuild(to_str(src), verbose, false, false, false, false, false, false, false, MetaData(), false, true);
    if (rc != 0) return rc;

    fs::path split = vox_cache_root() / "run" / "_shared";
    fs::path bundle = exeDir() / "Lib" / "Code" / ".voxcache";
    std::error_code ce; fs::create_directories(bundle / "modules", ce); fs::create_directories(bundle / "run" / "_shared", ce);
    for (const auto& name : {"vox_modules.hpp", "vox_modules.hpp.gch", "vox_modules.hpp.gch.hash"}) {
        fs::path f = split / name;
        if (fs::exists(f)) fs::copy_file(f, bundle / "run" / "_shared" / name, fs::copy_options::overwrite_existing, ce);
    }
    fs::path modSrc = vox_cache_root() / "modules";
    std::size_t n = 0;
    if (fs::exists(modSrc)) for (const auto& e : fs::directory_iterator(modSrc)) {
        if (!e.is_regular_file() || e.path().extension() != ".o") continue;
        fs::copy_file(e.path(), bundle / "modules" / e.path().filename(), fs::copy_options::overwrite_existing, ce);
        ++n;
    }
    std::cout << "[warm] cached " << n << " module object(s) into " << to_str(bundle) << "\n";
    return 0;
}

static int cmdBuild(const std::string& fileStr, bool verbose, bool showSource, bool showAst, bool showC, bool window, bool gui, bool optimize, bool standalone, const MetaData& cliMeta) {
    return doBuild(fileStr, verbose, showSource, showAst, showC, window, gui, optimize, standalone, cliMeta, false, false);
}

// ============================================================
// vox fmt?
// ============================================================
static bool voxWriteTextFile(const fs::path& p, const std::string& text){
    std::ofstream out(p, std::ios::binary | std::ios::trunc);
    if (!out) return false;
    out << text;
    return true;
}

static std::string voxFmtTokText(const Token& t){
    return t.raw.empty() ? t.value : t.raw;
}

static std::vector<Token> voxFmtLexForCompare(const std::string& src){
    Lexer lx(src, "<fmt-verify>");
    lx.emitComments(true);
    std::vector<Token> v = lx.tokenize();
    if (!v.empty() && v.back().type == TokenType::END) v.pop_back();
    // ?ref const ?const ref?
    std::vector<Token> out;
    out.reserve(v.size());
    for (std::size_t i = 0; i < v.size();){
        if (v[i].type == TokenType::KwRef && i + 1 < v.size() &&
            v[i + 1].type == TokenType::KwConst){
            out.push_back(v[i + 1]);
            out.push_back(v[i]);
            i += 2;
        } else {
            out.push_back(v[i]);
            i++;
        }
    }
    return out;
}

static std::string voxFmtNormComment(const std::string& raw){
    if (raw.rfind("//", 0) == 0){
        std::string body = raw.size() > 2 ? raw.substr(2) : "";
        while (!body.empty() && (body.back() == ' ' || body.back() == '\t')) body.pop_back();
        if (!body.empty() && body[0] != ' ') body = " " + body;
        return "//" + body;
    }
    // ?trim
    std::string out, line;
    for (char ch : raw){
        if (ch == '\n'){
            while (!line.empty() && (line.back() == ' ' || line.back() == '\t')) line.pop_back();
            out += line; out += '\n'; line.clear();
        } else line += ch;
    }
    while (!line.empty() && (line.back() == ' ' || line.back() == '\t')) line.pop_back();
    out += line;
    return out;
}

// ??token 17??
static bool voxFmtTokensEqual(const std::string& a, const std::string& b, bool allowBraces = false){
    auto A = voxFmtLexForCompare(a);
    auto B = voxFmtLexForCompare(b);
    if (allowBraces){
        auto strip = [](std::vector<Token>& v){
            v.erase(std::remove_if(v.begin(), v.end(), [](const Token& t){
                return t.type == TokenType::LBrace || t.type == TokenType::RBrace;
            }), v.end());
        };
        strip(A);
        strip(B);
    }
    if (A.size() != B.size()) return false;
    for (std::size_t i = 0; i < A.size(); ++i){
        if (A[i].type != B[i].type) return false;
        if (A[i].type == TokenType::Comment){
            if (voxFmtNormComment(voxFmtTokText(A[i])) !=
                voxFmtNormComment(voxFmtTokText(B[i]))) return false;
        } else if (voxFmtTokText(A[i]) != voxFmtTokText(B[i])){
            return false;
        }
    }
    return true;
}

// ?--check / --diff ?
static std::vector<std::string> voxFmtReasons(const std::string& src, const std::string& out){
    std::vector<std::string> reasons;
    bool srcNL = !src.empty() && src.back() == '\n';
    bool outNL = !out.empty() && out.back() == '\n';
    if (!srcNL && outNL) reasons.push_back("missing trailing newline");
    if (src.find('\r') != std::string::npos) reasons.push_back("CRLF line endings");

    auto split = [](const std::string& s){
        std::vector<std::string> v;
        std::string cur;
        for (char c : s){
            if (c == '\n'){ v.push_back(cur); cur.clear(); }
            else if (c != '\r') cur += c;
        }
        if (!cur.empty()) v.push_back(cur);
        return v;
    };
    auto A = split(src), B = split(out);
    std::size_t n = std::max(A.size(), B.size());
    int changed = 0;
    for (std::size_t k = 0; k < n; ++k){
        std::string a = k < A.size() ? A[k] : "";
        std::string b = k < B.size() ? B[k] : "";
        if (a != b) changed++;
    }
    if (changed > 0) reasons.push_back(std::to_string(changed) + " line(s) changed");
    return reasons;
}

static void voxFmtPrintDiff(const std::string& file, const std::string& src, const std::string& out){
    auto split = [](const std::string& s){
        std::vector<std::string> v;
        std::string cur;
        for (char c : s){
            if (c == '\n'){ v.push_back(cur); cur.clear(); }
            else if (c != '\r') cur += c;
        }
        if (!cur.empty()) v.push_back(cur);
        return v;
    };
    auto A = split(src), B = split(out);
    std::size_t n = std::max(A.size(), B.size());
    int shown = 0;
    for (std::size_t k = 0; k < n; ++k){
        std::string a = k < A.size() ? A[k] : "";
        std::string b = k < B.size() ? B[k] : "";
        if (a == b) continue;
        if (shown == 0) std::cout << "--- " << file << " ---\n";
        if (shown >= 40){
            std::cout << "... (diff truncated)\n";
            break;
        }
        if (!a.empty()) std::cout << "- " << a << "\n";
        if (!b.empty()) std::cout << "+ " << b << "\n";
        ++shown;
    }
    bool srcNL = !src.empty() && src.back() == '\n';
    bool outNL = !out.empty() && out.back() == '\n';
    if (!srcNL && outNL){
        if (shown == 0) std::cout << "--- " << file << " ---\n";
        std::cout << "+ (add trailing newline)\n";
    }
}

static int cmdFmt(const std::vector<std::string>& files, bool checkOnly, bool toStdout, bool verifyOnly, bool braces, bool diffMode){
    int rc = 0;
    bool anyChanged = false;
    for (const auto& f : files){
        fs::path p = u8Path(ansiToUtf8(f));
        if (!fs::exists(p)){
            std::cerr << "vox fmt: file not found: " << f << "\n";
            rc = 1;
            continue;
        }
        std::string src = readFileText(p);
        std::string out;
        try {
            out = VoxFormatter::format(src, braces);
        } catch (const CompileError& e){
            std::cout << "Traceback:\n  File <" << e.path() << "> line " << e.line() << "\n";
            std::cout << "    " << e.code() << "\n";
            std::cout << e.message() << "\n";
            rc = 1;
            continue;
        }
        // ?1 token
        if (!voxFmtTokensEqual(src, out, braces)){
            std::cerr << "vox fmt: internal check failed (tokens changed): " << f << "\n";
            rc = 1;
            continue;
        }
        if (toStdout){
            std::cout << out;
            continue;
        }
        if (out == src){
            std::cout << (verifyOnly ? "ok: " : "unchanged: ") << f << "\n";
            continue;
        }
        anyChanged = true;
        auto reasons = voxFmtReasons(src, out);
        std::string suffix;
        for (const auto& r : reasons){
            suffix += suffix.empty() ? " (" : ", ";
            suffix += r;
        }
        if (!suffix.empty()) suffix += ")";
        if (verifyOnly){
            std::cout << "format ok: " << f << suffix << "\n";
        } else if (diffMode){
            voxFmtPrintDiff(f, src, out);
            std::cout << "would format: " << f << suffix << "\n";
        } else if (checkOnly){
            std::cout << "would format: " << f << suffix << "\n";
        } else if (!voxWriteTextFile(p, out)){
            std::cerr << "vox fmt: cannot write " << f << "\n";
            rc = 1;
        } else {
            std::cout << "formatted: " << f << suffix << "\n";
        }
    }
    if ((checkOnly || diffMode) && anyChanged && rc == 0) rc = 1;
    return rc;
}

// ============================================================
// vox lint?/ ?
// ============================================================
static std::string voxLintSplitPart(const std::string& p){
    std::string out;
    for (char c : p) out += (char)std::tolower((unsigned char)c);
    return out;
}

static std::string voxLintCamel(const std::string& s){
    std::vector<std::string> parts;
    std::string cur;
    for (char c : s){
        if (c == '_'){ parts.push_back(cur); cur.clear(); }
        else cur += c;
    }
    parts.push_back(cur);
    std::string out;
    for (std::size_t k = 0; k < parts.size(); ++k){
        if (parts[k].empty()) continue;
        std::string p = voxLintSplitPart(parts[k]);
        if (k > 0 && out.empty()){ p[0] = (char)std::toupper((unsigned char)p[0]); }
        else if (k > 0){ p[0] = (char)std::toupper((unsigned char)p[0]); }
        out += p;
    }
    return out.empty() ? s : out;
}

static std::string voxLintPascal(const std::string& s){
    std::vector<std::string> parts;
    std::string cur;
    for (char c : s){
        if (c == '_'){ parts.push_back(cur); cur.clear(); }
        else cur += c;
    }
    parts.push_back(cur);
    std::string out;
    for (auto& part : parts){
        if (part.empty()) continue;
        std::string p = voxLintSplitPart(part);
        p[0] = (char)std::toupper((unsigned char)p[0]);
        out += p;
    }
    return out.empty() ? s : out;
}

static bool voxLintNeedsRename(const std::string& s){
    if (s.size() < 2) return false;
    if (s[0] == '_') return false;
    bool hasUnderscore = s.find('_') != std::string::npos;
    bool hasAlpha = false, allUpper = true;
    for (char c : s){
        if (!std::isalpha((unsigned char)c)) continue;
        hasAlpha = true;
        if (std::islower((unsigned char)c)) allUpper = false;
    }
    if (hasUnderscore) return true;
    if (hasAlpha && allUpper && s.size() >= 4) return true;
    return false;
}

static bool voxLintIsKeywordName(const std::string& name){
    try {
        Lexer lx(name, "<lint>");
        auto t = lx.tokenize();
        return t.empty() || t[0].type != TokenType::Identifier;
    } catch (...){
        return true;
    }
}

struct VoxLintId {
    std::string name;
    int line;
    int col;
    std::size_t offset;
};

static int cmdLint(const std::vector<std::string>& files, bool fix){
    int rc = 0;
    for (const auto& f : files){
        fs::path p = u8Path(ansiToUtf8(f));
        if (!fs::exists(p)){
            std::cerr << "vox lint: file not found: " << f << "\n";
            rc = 1;
            continue;
        }
        std::string src = readFileText(p);
        std::vector<Token> toks;
        try {
            Lexer lx(src, "<lint>");
            lx.emitComments(true);
            toks = lx.tokenize();
        } catch (const CompileError& e){
            std::cout << "Traceback:\n  File <" << e.path() << "> line " << e.line() << "\n";
            std::cout << "    " << e.code() << "\n" << e.message() << "\n";
            rc = 1;
            continue;
        }

        // ?
        std::vector<std::size_t> lineStart{0};
        for (std::size_t k = 0; k < src.size(); ++k){
            if (src[k] == '\n') lineStart.push_back(k + 1);
        }
        auto offsetOf = [&](int line, int col) -> std::size_t {
            if (line <= 0 || (std::size_t)line > lineStart.size()) return std::string::npos;
            return lineStart[(std::size_t)line - 1] + (std::size_t)std::max(0, col);
        };

        // class / interface / enum / struct ?
        std::set<std::string> typeNames;
        for (std::size_t i = 0; i + 1 < toks.size(); ++i){
            TokenType t = toks[i].type;
            if ((t == TokenType::KwClass || t == TokenType::KwInterface ||
                 t == TokenType::KwEnum || t == TokenType::KwStruct) &&
                toks[i + 1].type == TokenType::Identifier){
                typeNames.insert(toks[i + 1].value);
            }
        }

        // S?using / from ?
        std::vector<VoxLintId> ids;
        std::set<std::string> names;
        bool stmtStart = true;
        bool inImport = false;
        int parenDepth = 0;
        for (std::size_t i = 0; i < toks.size(); ++i){
            const Token& t = toks[i];
            if (t.type == TokenType::Comment) continue;
            if (t.type == TokenType::END) break;
            if (t.type == TokenType::Semicolon && parenDepth == 0){
                stmtStart = true;
                inImport = false;
                continue;
            }
            if (t.type == TokenType::LParen) parenDepth++;
            if (t.type == TokenType::RParen) parenDepth = std::max(0, parenDepth - 1);
            if (stmtStart && (t.type == TokenType::Using || t.type == TokenType::KwFrom)){
                inImport = true;
            }
            if (t.type == TokenType::Identifier){
                if (!inImport){
                    std::size_t off = offsetOf(t.line, t.col);
                    if (off != std::string::npos){
                        ids.push_back({t.value, t.line, t.col, off});
                        names.insert(t.value);
                    }
                }
                stmtStart = false;
                continue;
            }
            if (t.type == TokenType::LBrace || t.type == TokenType::RBrace){
                stmtStart = true;
                continue;
            }
            stmtStart = false;
        }

        std::map<std::string, std::string> rename;
        bool conflict = false;
        std::set<std::string> seen;
        for (const auto& id : ids){
            if (!seen.insert(id.name).second) continue;
            if (rename.count(id.name)) continue;
            if (!voxLintNeedsRename(id.name)) continue;
            bool isType = typeNames.count(id.name) > 0;
            std::string proposed = isType ? voxLintPascal(id.name) : voxLintCamel(id.name);
            if (proposed == id.name) continue;
            if (voxLintIsKeywordName(proposed)){
                std::cout << f << ":" << id.line << ": error: cannot rename '" << id.name
                          << "' to '" << proposed << "' (reserved word)\n";
                conflict = true;
                continue;
            }
            if (names.count(proposed) && proposed != id.name){
                std::cout << f << ":" << id.line << ": error: cannot rename '" << id.name
                          << "' to '" << proposed << "': name already used\n";
                conflict = true;
                continue;
            }
            rename[id.name] = proposed;
        }

        for (const auto& id : ids){
            auto it = rename.find(id.name);
            if (it == rename.end()) continue;
            std::cout << f << ":" << id.line << ": warning: '" << id.name
                      << "' should be '" << it->second << "'\n";
        }

        if (fix && !conflict && !rename.empty()){
            // ?token 
            std::vector<std::pair<std::size_t, std::pair<std::string, std::string>>> reps;
            for (const auto& id : ids){
                auto it = rename.find(id.name);
                if (it == rename.end()) continue;
                reps.push_back({id.offset, {id.name, it->second}});
            }
            std::sort(reps.begin(), reps.end(),
                      [](const auto& a, const auto& b){ return a.first > b.first; });
            for (const auto& r : reps){
                if (r.first + r.second.first.size() > src.size()) continue;
                if (src.compare(r.first, r.second.first.size(), r.second.first) != 0) continue;
                src.replace(r.first, r.second.first.size(), r.second.second);
            }
            if (!voxWriteTextFile(p, src)){ std::cerr << "vox lint: cannot write " << f << "\n"; rc = 1; }
            else std::cout << "fixed: " << f << "\n";
        } else if (!rename.empty()){
            rc = 1;
        }
        if (conflict) rc = 1;
    }
    return rc;
}

int main(int argc, char** argv){
    g_color_enabled = init_console_color();
    if (argc < 2) return cmdHelp();

    std::string sub = argv[1];

    if (sub == "help" || sub == "-h" || sub == "--help") return cmdHelp();
    if (sub == "-V" || sub == "-version" || sub == "--version") { std::cout << VOX_VERSION << "\n"; return 0; }

    if (sub == "config") {
        if (argc == 3 && (std::string(argv[2]) == "-h" || std::string(argv[2]) == "--help")) {
            std::cout << "Usage: vox config <key> [value]\n"
                         "Available keys:\n"
                         "  cpp               Set MinGW root path (e.g. D:\\MinGW)\n"
                         "  company-name      Set company name metadata\n"
                         "  company-url       Set company URL metadata\n"
                         "  developers        Set developer names (comma separated or multiple values)\n"
                         "  icon              Set default icon path (e.g. C:\\logo.ico)\n";
            return 0;
        }
        if (argc < 3) { std::cerr << "Usage: vox config <key> [value]\n"; return 1; }
        const std::string cfgKey = ansiToUtf8(argv[2]);
        std::string cfgVal;
        for (int ci = 3; ci < argc; ++ci) {
            if (!cfgVal.empty()) cfgVal += (cfgKey == "developers" ? ", " : " ");
            cfgVal += ansiToUtf8(argv[ci]);
        }
        return cmdConfig(cfgKey, cfgVal);
    }

    if (sub == "cpp") {
        return cmdConfig("cpp", (argc >= 3) ? ansiToUtf8(argv[2]) : "");
    }

    if (sub == "template") {
        if (argc < 3 || std::string(argv[2]) == "-h" || std::string(argv[2]) == "--help") {
            std::cout << "Usage: vox template <template-name> <project-name>\n\n"
                         "Available templates:\n";
            
            fs::path tmplRoot = exeDir() / "Template";
            if (fs::exists(tmplRoot) && fs::is_directory(tmplRoot)) {
                bool found = false;
                for (const auto& entry : fs::directory_iterator(tmplRoot)) {
                    if (entry.is_directory()) {
                        std::cout << "  " << to_str(entry.path().filename()) << "\n";
                        found = true;
                    }
                }
                if (!found) {
                    std::cout << "  (Template directory is empty: " << to_str(tmplRoot) << ")\n";
                }
            } else {
                std::cout << "  (Template directory not found: " << to_str(tmplRoot) << ")\n";
            }

            std::cout << "\nExample:\n"
                         "  vox template <template-name> MyGame\n";
            return 0;
        }
        
        if (argc < 4) {
            std::cerr << "Error: Missing project name.\n"
                         "Usage: vox template " << argv[2] << " <project-name>\n";
            return 1;
        }
        return cmdTemplate(ansiToUtf8(argv[2]), ansiToUtf8(argv[3]));
    }

    if (sub == "install-extension") {
        std::vector<fs::path> searchDirs;
        std::vector<fs::path> vsixFiles;

        auto addVsixDir = [&](const fs::path& dir) {
            searchDirs.push_back(dir);
            if (!fs::exists(dir) || !fs::is_directory(dir)) return;
            for (const auto& entry : fs::directory_iterator(dir)) {
                if (entry.is_regular_file() && entry.path().extension() == ".vsix") {
                    vsixFiles.push_back(entry.path());
                }
            }
        };

        // `vox install-extension`            ??./extensions ?exe ?extensions
        // `vox install-extension <dir>`      ?17?.vsix
        // `vox install-extension <file.vsix>`?1?
        if (argc >= 3) {
            fs::path p = u8Path(ansiToUtf8(argv[2]));
            if (fs::exists(p) && fs::is_regular_file(p) && p.extension() == ".vsix") {
                vsixFiles.push_back(p);
            } else if (fs::exists(p) && fs::is_directory(p)) {
                addVsixDir(p);
            } else {
                std::cerr << "Error: not a .vsix file or directory: "
                          << to_str(p) << "\n";
                return 1;
            }
        } else {
            std::error_code cwdEc;
            fs::path cwd = fs::current_path(cwdEc);
            if (!cwdEc) addVsixDir(cwd / "extensions");
            addVsixDir(exeDir() / "extensions");
        }

        if (vsixFiles.empty()) {
            std::cerr << "Error: no .vsix file found.\n"
                         "Searched:\n";
            for (const auto& dir : searchDirs) {
                std::cerr << "  " << to_str(dir) << "\n";
            }
            std::cerr << "Expected layout:\n"
                         "  <folder>/extensions/*.vsix\n"
                         "Examples:\n"
                         "  vox install-extension \"D:/path/to/vox.vsix\"\n"
                         "  vox install-extension \"D:/path/to/extensions\"\n";
            return 1;
        }

        #ifdef _WIN32
        if (std::system("code --version > nul 2>&1") != 0) {
        #else
        if (std::system("code --version > /dev/null 2>&1") != 0) {
        #endif
            std::cerr << "\n[Error] VSCode CLI ('code') is not installed or not in PATH.\n"
                         "How to fix:\n"
                         "  1. Open VSCode.\n"
                         "  2. Press Ctrl+Shift+P.\n"
                         "  3. Type and select: 'Shell Command: Install code command in PATH'.\n"
                         "  4. Restart your terminal and try again.\n";
            return 1;
        }

        for (const auto& vsix : vsixFiles) {
            std::cout << "Installing VSCode extension: " << to_str(vsix.filename()) << " ...\n";
            std::string cmd = "code --install-extension \"" + to_str(vsix) + "\"";
            int ret = std::system(cmd.c_str());
            
            if (ret == 0) {
                std::cout << "?Extension installed successfully!\n"
                             "   Please restart VSCode or reload the window to take effect.\n";
            } else {
                std::cerr << "?Failed to install extension.\n";
                return 1;
            }
        }
        return 0;
    }

    if (sub == "run" || sub == "build") {
        bool isBuild = (sub == "build");
        std::string file;
        bool verbose = false, window = false, gui = false, standalone = false;
        bool optimize = isBuild; // release builds use O2 by default
        bool debug = false;
        bool showSource = false, showAst = false, showC = false;
        g_extraSearchDirs.clear();
        g_programArgs.clear();
        MetaData cliMeta;
        
        fs::path bundleExeName;
        std::vector<fs::path> addFolders;
        std::vector<fs::path> addFiles;

        if (argc == 3 && (std::string(argv[2]) == "-h" || std::string(argv[2]) == "--help")) {
            if (isBuild) {
                std::cout << "Usage: vox build <file.vox | file.exe> [options]\n\n"
                             "Options:\n"
                             "  -g, --gui             Build as GUI app (no console window)\n"
                             "  -w, --window          Copy dependency DLLs next to exe\n"
                             "  -O, --op              Enable O2 optimization (default for build)\n"
                             "  -s, --standalone      Static link (single executable if possible)\n"
                             "  -v, --verbose         Print detailed logs\n\n"
                             "Bundling Options (Append to exe):\n"
                             "  --folder <dir>        Bundle an entire folder (e.g. resources)\n"
                             "  --file <path>         Bundle a single file\n"
                             "  -o <name>             Output file name (default: overwrite original)\n\n"
                             "Metadata Options:\n"
                             "  --system <os>         Target OS: windows, linux, macos\n"
                             "  --icon <path>         Set exe icon\n"
                             "  --version <ver>       Set product version\n"
                             "  --company <name>      Set company name\n"
                             "  --url <url>           Set company URL\n"
                             "  --note <text>         Set description/note\n"
                             "  --dev <name>          Add a developer\n\n"
                             "    --nowarning                   suppress all warnings\n\n"
                             "Examples:\n"
                             "  vox build main.v --gui --standalone\n"
                             "  vox build main.v --folder resources --file config.ini\n"
                             "  vox build main.exe --folder resources\n";
            } else {
                std::cout << "Usage: vox run <file.vox> [options] [--] [program args...]\n\n"
                            "Arguments after the source file that are not Vox options are passed to the program.\n\n"
                            "Options:\n"
                            "  -g, --gui             Build as GUI app\n"
                            "  -O, --op              Enable O2 optimization\n"
                            "  -d, --debug           Fast debug build (skip cache/resources/packaging)\n"
                            "  -v, --verbose [mode]  Print detailed logs (modes: source, ast, c, all)\n"
                            "  --nowarning                   suppress all warnings\n"
                            "  -k, --keepgoing       List all type errors at once\n\n";
            }
            return 0;
        }

        bool programArgsStarted = false;
        for (int i = 2; i < argc; ++i) {
            std::string a = ansiToUtf8(argv[i]);
            if (programArgsStarted) {
                g_programArgs.push_back(a);
                continue;
            }
            if (!isBuild && !file.empty() && a == "--") {
                programArgsStarted = true;
                continue;
            }
            if (a == "-v" || a == "--verbose") {
                verbose = true;
                showSource = true;
                showAst = true;
                showC = true;
                if (i + 1 < argc) {
                    std::string next = ansiToUtf8(argv[i + 1]);
                    if (next == "source") {
                        showAst = false; showC = false; i++;
                    } else if (next == "ast") {
                        showSource = false; showC = false; i++;
                    } else if (next == "c") {
                        showSource = false; showAst = false; i++;
                    } else if (next == "all") {
                        i++;
                    }
                }
            }
            else if (isBuild && (a == "--window" || a == "-w")) window = true;
            else if (a == "--gui" || a == "-g") gui = true;
            else if (a == "--op" || a == "-O" || a == "-O2" || a == "--O2") optimize = true;
            else if (!isBuild && (a == "--debug" || a == "-d")) debug = true;
            else if (!isBuild && a == "--hot") {
#if defined(_WIN32)
                _putenv_s("VOX_HOT", "1");
#else
                setenv("VOX_HOT", "1", 1);
#endif
            }
            else if (isBuild && (a == "--standalone" || a == "-s")) standalone = true;
            else if (isBuild && a == "--system" && i + 1 < argc) {
                std::string sys = ansiToUtf8(argv[++i]);
                for (auto& c : sys) c = std::tolower(c);
                if (sys == "win") sys = "windows";
                if (sys == "mac") sys = "macos";
                cliMeta.targetSystem = sys;
            }
            else if (isBuild && a == "--company" && i + 1 < argc) cliMeta.companyName = ansiToUtf8(argv[++i]);
            else if (isBuild && a == "--url" && i + 1 < argc) cliMeta.companyUrl = ansiToUtf8(argv[++i]);
            else if (isBuild && a == "--icon" && i + 1 < argc) cliMeta.icon = ansiToUtf8(argv[++i]);
            else if (isBuild && a == "--version" && i + 1 < argc) cliMeta.version = ansiToUtf8(argv[++i]);
            else if (isBuild && a == "--note" && i + 1 < argc) cliMeta.note = ansiToUtf8(argv[++i]);
            else if (isBuild && a == "--dev" && i + 1 < argc) {
                auto addDevs = [&](const std::string& value) {
                    for (const auto& dev : voxSplitDeveloperNames(value)) cliMeta.developers.push_back(dev);
                };
                addDevs(ansiToUtf8(argv[++i]));
                // Also accept `--dev Alice Bob` after the source file.
                while (!file.empty() && i + 1 < argc) {
                    std::string nextDev = ansiToUtf8(argv[i + 1]);
                    if (nextDev.empty() || nextDev[0] == '-') break;
                    ++i;
                    addDevs(nextDev);
                }
            }
            else if (isBuild && a == "--folder" && i + 1 < argc) addFolders.push_back(fs::path(ansiToUtf8(argv[++i])));
            else if (isBuild && a == "--file" && i + 1 < argc) addFiles.push_back(fs::path(ansiToUtf8(argv[++i])));
            else if (isBuild && a == "-o" && i + 1 < argc) bundleExeName = fs::path(ansiToUtf8(argv[++i]));
            else if (a == "-I" && i + 1 < argc) g_extraSearchDirs.push_back(ansiToUtf8(argv[++i]));
            else if (a.rfind("-I", 0) == 0 && a.size() > 2) g_extraSearchDirs.push_back(a.substr(2));
            else if (a == "--nowarning") g_noWarning = true;                        // ?
            else if (!isBuild && (a == "--keepgoing" || a == "-k" || a == "--keep-going"))
                g_keepGoing = true;                                                 // ?
            else if (file.empty()) file = a;
            else if (!isBuild) {
                // Python-style: arguments after the source file (once they are not
                // Vox options) belong to the Vox program, including subsequent flags.
                g_programArgs.push_back(a);
                programArgsStarted = true;
            }
            else { std::cerr << "Unexpected arg: " << a << "\n"; return 1; }
        }
        
        // Windows tools/terminals often leave a trailing space inside a quoted
        // source path (e.g. "main.v "). Windows ignores trailing spaces when
        // opening files, but std::filesystem::path::extension() keeps them, so
        // `vox build` would reject it as an unknown extension. Normalize it.
        while (!file.empty() && (file.back() == ' ' || file.back() == '\t')) file.pop_back();

        if (file.empty()) { 
            std::cerr << "Usage: vox " << sub << " <file.vox> [options]\n"; 
            return 1; 
        }

        if (!isBuild) {
            return cmdRun(file, verbose, showSource, showAst, showC, window, gui, optimize, debug);
        }

        fs::path targetFile = fs::path(file);
        std::string ext = to_str(targetFile.extension());
        for (auto& c : ext) c = std::tolower(c);

        if (ext == exeSuffix()) {
            if (!fs::exists(targetFile)) { std::cerr << "File not found: " << to_str(targetFile) << "\n"; return 1; }
            g_vox_build_progress = true;
            g_vox_build_progress_start = std::chrono::steady_clock::now();
            voxBuildProgress("Packaging executable: " + to_str(targetFile));
            fs::path bundleOut = (bundleExeName.empty() ? targetFile : fs::current_path() / bundleExeName);
            return cmdBuildBundle(bundleOut, targetFile, addFolders, addFiles);
        }
        
        if (ext != ".v" && ext != ".vox" && ext != ".voxs") {
            std::cerr << "Error: '" << file << "' is not a recognized source file (.v) or executable (.exe).\n";
            return 1;
        }

        fs::path src = fs::absolute(targetFile);
        fs::path srcDir = src.parent_path();
        fs::path srcAbs = fs::absolute(src);
        g_vox_build_progress = true;
        g_vox_build_progress_start = std::chrono::steady_clock::now();
        voxBuildProgress("[1/6] Reading source: " + to_str(targetFile));
        std::string code = readFileText(src);
        if (code.empty()) { std::cerr << "Empty file.\n"; return 1; }

        std::vector<std::string> searchDirs;
        searchDirs.push_back(to_str(srcDir));
        for (const auto& d : g_extraSearchDirs) searchDirs.push_back(d);
        searchDirs.push_back(to_str(exeDir()));
        searchDirs.push_back(to_str(exeDir() / "Lib"));
        searchDirs.push_back(to_str(fs::current_path()));

        std::string generated;
        try {
            if (showSource) {
                std::cout << "\nSource Code:\n" << code << std::endl;
            }

            voxBuildProgress("[2/6] Parsing source");
            Lexer lexer(code, to_str(srcAbs));
            std::vector<Token> tokens = lexer.tokenize();
            Parser parser(tokens, code, to_str(srcAbs), to_str(srcDir), nullptr, searchDirs);
            voxApplyParserFlags(parser, /*allowKeepGoing=*/false);  // ?build 
            AstNodePtr ast = parser.parse();

            // ??`vox run` ?
            //   E vox_g_xxx C++ ?
            //   'xxx was not declared in this scope'?
            voxBuildProgress("[3/6] Type checking");
            parser.typeCheckProgram(ast);

            if (showAst) {
                std::cout << "\nAST:\n" << ast->toString() << std::endl;
            }

            voxBuildProgress("[4/6] Generating C++");
            generated = ast->toC();
            
            if (showC) {
                std::cout << "\nGenerated C Code:\n" << generated << std::endl;
            }

            for (const auto& w : parser.warnings()) {
                std::cerr << (g_color_enabled ? "\033[33m" : "") << w << (g_color_enabled ? "\033[0m" : "") << "\n";
            }
        } catch (const CompileError& e) {
            std::string typeName = (e.kind() >= 0 && e.kind() < (int)exceptions.size()) ? exceptions[e.kind()] : "UnknownException";
            std::cout << (g_color_enabled ? "\033[1;31m" : "") << "Traceback:\n  File <" << e.path() << "> line " << e.line() << "\033[0m\n";
            // tab  4  caret 
            std::string codeLine = e.code();
            std::string expanded;
            int caretCol = e.caretCol() >= 0 ? e.caretCol() : 0;
            int visualCol = 0;
            for (int i = 0; i < (int)codeLine.size(); ++i){
                char ch = codeLine[i];
                if (ch == '\t'){
                    expanded += "    ";
                    if (i < caretCol) visualCol += 4;
                } else {
                    expanded += ch;
                    if (i < caretCol) visualCol += 1;
                }
            }
            // 
            //  tab/ caret 
            int quotedLen = 0;
            std::cout << "    " << expanded << "\n";
            if (e.caretCol() >= 0) {
                std::string cl(visualCol, ' '); cl += '^';
                int caretLen = e.caretLen() > 0 ? e.caretLen() : 1;
                for (int i = 1; i < caretLen; ++i) cl += '~';
                std::cout << "    \033[1;31m" << cl << "\033[0m\n";
            }
            std::cout << "\033[1;31m" << typeName << "\033[0m: " << e.message() << "\n";
            return 1;
        } catch (const std::exception& e) { std::cerr << "Fatal: " << e.what() << "\n"; return 1; }

        ProjectConfig pc = loadProjectConfig(srcDir);
        if (!cliMeta.companyName.empty() && cliMeta.companyName != "unknown") pc.meta.companyName = cliMeta.companyName;
        if (!cliMeta.companyUrl.empty() && cliMeta.companyUrl != "unknown") pc.meta.companyUrl = cliMeta.companyUrl;
        if (!cliMeta.icon.empty()) pc.meta.icon = cliMeta.icon;
        if (!cliMeta.version.empty() && cliMeta.version != "1.0.0") pc.meta.version = cliMeta.version;
        if (!cliMeta.note.empty() && cliMeta.note != "project") pc.meta.note = cliMeta.note;
        if (!cliMeta.developers.empty()) pc.meta.developers = cliMeta.developers;
        if (!cliMeta.targetSystem.empty()) pc.meta.targetSystem = cliMeta.targetSystem;

        fs::path outExe = src;
        outExe.replace_extension(exeSuffix());

        std::string err;
        voxBuildProgress("[5/6] Compiling C++");
        if (!compileToExe(generated, outExe, srcDir, searchDirs, err, verbose, window, gui, optimize, standalone, pc, false, true)) {
            std::cerr << err << "\n"; return 1;
        }
        voxBuildProgress("[6/6] Finalizing output");
        
        std::cout << "Build succeeded: " << to_str(outExe) << "\n";

        if (!addFolders.empty() || !addFiles.empty()) {
            fs::path bundleOut = (bundleExeName.empty() ? outExe : fs::current_path() / bundleExeName);
            return cmdBuildBundle(bundleOut, outExe, addFolders, addFiles);
        }
        return 0;
    }

    if (sub == "warm") {
        return cmdWarm(true);
    }

    if (sub == "lint") {
        bool fix = false;
        std::vector<std::string> files;
        for (int i = 2; i < argc; ++i){
            std::string a = argv[i];
            if (a == "-h" || a == "--help"){
                std::cout << "Usage: vox lint <file.v> [--fix]\n\n"
                             "Checks naming (camelCase for variables/functions, PascalCase for\n"
                             "class/interface/enum names).\n\n"
                             "Options:\n"
                             "  --fix    Rename offending identifiers in this file (file-local)\n";
                return 0;
            }
            else if (a == "--fix") fix = true;
            else if (!a.empty() && a[0] == '-'){
                std::cerr << "vox lint: unknown option " << a << "\n";
                return 1;
            }
            else files.push_back(a);
        }
        if (files.empty()){
            std::cerr << "Usage: vox lint <file.v> [--fix]\n";
            return 1;
        }
        return cmdLint(files, fix);
    }

    if (sub == "fmt") {
        bool checkOnly = false, toStdout = false, verifyOnly = false, braces = false, diffMode = false;
        std::vector<std::string> files;
        for (int i = 2; i < argc; ++i){
            std::string a = argv[i];
            if (a == "-h" || a == "--help"){
                std::cout << "Usage: vox fmt <file.v> [options]\n\n"
                             "Options:\n"
                             "  --check     Do not write; exit 1 when the file would change\n"
                             "  --diff      Show the changes that --check would apply\n"
                             "  --stdout    Print the formatted source to stdout\n"
                             "  --verify    Only check that formatting is token-safe\n"
                             "  --braces    Add braces around single-statement if/else/loop bodies\n\n"
                             "Examples:\n"
                             "  vox fmt main.v\n"
                             "  vox fmt game.v --check\n"
                             "  vox fmt game.v --diff\n"
                             "  vox fmt main.v --stdout > formatted.v\n";
                return 0;
            }
            else if (a == "--check") checkOnly = true;
            else if (a == "--diff") diffMode = true;
            else if (a == "--stdout") toStdout = true;
            else if (a == "--verify") verifyOnly = true;
            else if (a == "--braces") braces = true;
            else if (!a.empty() && a[0] == '-'){
                std::cerr << "vox fmt: unknown option " << a << "\n";
                return 1;
            }
            else files.push_back(a);
        }
        if (files.empty()){
            std::cerr << "Usage: vox fmt <file.v> [--check] [--diff] [--stdout] [--verify] [--braces]\n";
            return 1;
        }
        return cmdFmt(files, checkOnly, toStdout, verifyOnly, braces, diffMode);
    }

    if (sub == "clean") {
        std::error_code ec;
        fs::path cacheDir = vox_cache_root();
        fs::remove_all(cacheDir, ec);
        
        std::vector<fs::path> searchDirs = {
            exeDir() / "Lib" / "Code",
            exeDir() / "Code",
            fs::current_path() / "Code",
            fs::current_path() / "Lib" / "Code"
        };
        for (const auto& dir : searchDirs) {
            if (fs::exists(dir / "vox_runtime.h", ec)) {
                fs::remove(dir / "vox_runtime.h.gch", ec);
                fs::remove(dir / "vox_runtime.dbg.gch", ec);
                fs::remove(dir / "vox_runtime.gch.flags", ec);
            }
        }
        std::cout << "Cache cleared (including PCH).\n"; return 0;
    }

    std::cerr << "Unknown command: " << sub << "\n";
    return 1;
}
