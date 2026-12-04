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

#ifndef MAX_PATH
#define MAX_PATH 260
#endif

#include "lexer.h"
#include "token.h"
#include "Parser.h"
#include "AstNodes.h"
#include "exception.h"
#include "variables.h"

// ============================================================
// Windows API 声明（前置）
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
// 编码辅助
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
// 进程创建结构体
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
// 颜色开关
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
// 全局
// ============================================================
namespace fs = std::filesystem;

static const char* VOX_VERSION = "2.2.0";
// 扩展 ABI：manifest 的 "abi" 必须与此一致。
static const int VOX_EXTENSION_ABI = 1;
static std::vector<std::string> g_extraSearchDirs;
static int g_errorLimit = 50;

// ★ 兼容 C++20：把路径安全地转回普通 string 供输出或拼接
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

// Windows 命令行里，路径末尾的 '\' 会转义右引号（"E:\"）。
// 在引号内把末尾反斜杠写两次，才能得到真正的 "E:\" 参数。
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
//  全局开关：--nowarning 关闭所有 Parser 警告
// ============================================================================
static bool g_noWarning  = false;
static bool g_keepGoing  = false;    // ★ 只对 run 生效

// allowKeepGoing：只有 run 传 true
static void voxApplyParserFlags(Parser& p, bool allowKeepGoing){
    p.isWarning = !g_noWarning;
    if (allowKeepGoing) p.keepGoing = g_keepGoing;
}

// ============================================================
// 路径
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

// ---- 配置读写 ----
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
// 工具
// ============================================================
static std::string readFileText(const fs::path& p){
    std::ifstream in(p, std::ios::in | std::ios::binary);
    if (!in) return "";
    std::ostringstream ss;
    ss << in.rdbuf();
    return ss.str();
}

// 工具函数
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
// 元数据与项目配置
// ============================================================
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

        // 默认 include/ 和 lib/ 也自动加入，少写两行。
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

        // 平台无关 + 当前平台的 vendor 目录
        scanExtensionVendor(root / "vendor", includePaths, libPaths, libNames);
        scanExtensionVendor(root / "vendor" / platform, includePaths, libPaths, libNames);
    }
    return true;
}

static ProjectConfig loadProjectConfig(const fs::path& sourceDir) {
    ProjectConfig pc;
    
    // 1. 优先从【源码文件所在的目录】开始向上找
    fs::path current = sourceDir;
    while (!current.empty() && current != current.root_path()) {
        if (fs::exists(current / "vox.json") || fs::exists(current / "vox.toml")) {
            pc.rootDir = current;
            break;
        }
        current = current.parent_path();
    }

    // 2. 如果源码目录没找到，再从终端运行的当前目录向上找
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

    // 3. 如果实在找不到，就把当前工作目录作为 root
    if (pc.rootDir.empty()) {
        pc.rootDir = fs::current_path();
    }

    // 1. 从全局 config 读
    auto gConfig = readConfig();
    if (gConfig.count("company-name")) pc.meta.companyName = gConfig["company-name"];
    if (gConfig.count("company-url")) pc.meta.companyUrl = gConfig["company-url"];
    if (gConfig.count("developers")) {
        std::stringstream ss(gConfig["developers"]);
        std::string item;
        while (std::getline(ss, item, ',')) {
            while(!item.empty() && isspace((unsigned char)item.front())) item.erase(item.begin());
            while(!item.empty() && isspace((unsigned char)item.back())) item.pop_back();
            if (!item.empty()) pc.meta.developers.push_back(item);
        }
    }

    // 2. 从项目 vox.json 读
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

    // 3. 从项目 vox.toml 读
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
// 编译缓存辅助：模块部分 PCH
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

// ★ Lib 源文件的"指纹"：任何 .v / .h 改动都会让模块 PCH 失效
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

// 只保留最近的若干个 PCH 文件，避免缓存无限增长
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

// ============================================================
// compileToExe
// ============================================================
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
                         bool debug) {

    // 1. 缓存处理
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

        fs::path cacheDir = fs::temp_directory_path() / "vox_cache";
        fs::create_directories(cacheDir);
        cacheExe = cacheDir / (std::to_string(codeHash) + exeSuffix());

        if (fs::exists(cacheExe)) {
            std::error_code ec;
            fs::copy_file(cacheExe, outExe, fs::copy_options::overwrite_existing, ec);
            if (!ec) {
                if (verbose) std::cout << "[Cache hit] Using cached binary for Hash " << codeHash << std::endl;
                skipCompile = true;
            }
        }
    }

    // 2. 生成临时 cpp
    std::srand(static_cast<unsigned>(std::time(nullptr)));
    fs::path tmpDir = fs::temp_directory_path();
    fs::path tmpCpp = tmpDir / ("vox_" + std::to_string(std::rand()) + ".cpp");

    if (!skipCompile) {
        std::ofstream out(tmpCpp);
        if (!out){
            errOut = "Cannot write " + to_str(tmpCpp);
            return false;
        }
        out << generated;
    }

    // 3. 寻找 g++ 和 runtime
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

    if (runtimeDir.empty()){
        errOut = "Cannot find 'Code/' directory (vox_runtime.h not found).";
        std::error_code ec; fs::remove(tmpCpp, ec);
        return false;
    }

    // 4. 拼接基础编译参数
    std::string opFalg = optimize ? "-O2" : "-O0";
    if (!optimize) {
        opFalg += " -fno-stack-protector -fno-omit-frame-pointer -fno-threadsafe-statics";
    }
    
    // ★ PCH flags：模块 PCH 与最终编译必须完全一致
    std::string pchFlags = opFalg;
#if defined(_WIN32) || defined(__linux__) || defined(__APPLE__)
    pchFlags += " -pthread";
#endif
#if defined(_WIN32)
    if (guiMode) pchFlags += " -mwindows";
#endif

    // 5. 扫描依赖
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

    // 6. 公共 include 参数（模块 PCH 和最终编译必须用同一套）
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

    // 7. ★ 模块部分 PCH 缓存
    //    ProgramNode::toC() 在「模块 namespace 结束 / 程序主体开始」处记录了分界点。
    //    分界点之前的内容只依赖 Lib，可以预编译成 .gch 复用；
    //    每次构建只重新编译分界点之后的根文件代码。
    bool useModulePCH = false;
    fs::path moduleHpp, moduleGch;
    {
        std::size_t programSplit = vox_codegen_program_split();
        if (!optimize && !skipCompile && programSplit > 0 && programSplit < generated.size()
            && std::getenv("VOX_NO_PCH") == nullptr) {
            std::string modulePart  = generated.substr(0, programSplit);
            std::string programPart = generated.substr(programSplit);

            unsigned long long h = 1469598103934665603ull;
            h = vox_fnv1a(modulePart, h);
            h = vox_fnv1a(pchFlags, h);
            h = vox_fnv1a(includeFlags, h);
            h = vox_fnv1a_u64(vox_lib_stamp_hash(runtimeDir), h);

            fs::path pchDir = fs::temp_directory_path() / "vox_cache" / "pch";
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

                    // 先写临时文件再 rename，避免并发构建读到写了一半的 .gch
                    fs::path tmpGch = moduleGch;
                    tmpGch += ".tmp";
                    std::error_code eTmp;
                    fs::remove(tmpGch, eTmp);

                    std::string pchCmd = "\"" + to_str(gxx) + "\" -std=c++20 "
                        + pchFlags + includeFlags
                        + " -x c++-header \"" + to_str(moduleHpp) + "\""
                        + " -o \"" + to_str(tmpGch) + "\"";

                    if (verbose) std::cout << "[PCH] building module cache ...\n";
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
                // 临时 cpp 只写程序主体部分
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

    // 7.5 模块对象增量模式：vox_modules.cpp -> cache .o，vox_app.cpp 作为根 TU
    bool splitBuild = false;
    if (std::getenv("VOX_MODULE_OBJECTS")) {
        fs::path modCpp = vox_split_dir(includeDir) / "vox_modules.cpp";
        fs::path appCpp = vox_split_dir(includeDir) / "vox_app.cpp";
        if (fs::exists(modCpp) && fs::exists(appCpp)) {
            splitBuild = true;
            useModulePCH = false;
            moduleHpp.clear();
            tmpCpp = appCpp;
        }
    }

    // 8. 编译扩展自己的 C/C++ 源文件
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
        if (run_process(extCmd) != 0) {
            errOut = "Failed to compile extension source: " + to_str(src);
            return false;
        }
        extensionObjects.push_back(obj);
    }

    if (splitBuild) {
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
        fs::path hhFile = splitGch; hhFile += ".hash";
        std::string oldHh = readFileText(hhFile);
        bool needPch = !fs::exists(splitGch) || oldHh != vox_hex64(hh);
        if (needPch) {
            std::error_code erg; fs::remove(splitGch, erg);
            std::string pchCmd2 = "\"" + to_str(gxx) + "\" -std=c++20 " + pchFlags + includeFlags
                                + " -x c++-header \"" + to_str(splitHdr) + "\" -o \"" + to_str(splitGch) + "\"";
            if (verbose) std::cout << "[ModulePCH] building " << to_str(splitGch) << "\n";
            if (run_process(pchCmd2) == 0) {
                std::ofstream hhOut(hhFile, std::ios::binary); hhOut << vox_hex64(hh);
            }
        } else {
            // header 内容没变，但刚被重写；让 gch 比 header 新，g++ 才会复用
            std::error_code et; fs::last_write_time(splitGch, fs::file_time_type::clock::now(), et);
        }
        fs::path modCpp = vox_split_dir(includeDir) / "vox_modules.cpp";
        std::string modSrc = readFileText(modCpp);
        std::string modHdr = readFileText(vox_split_dir(includeDir) / "vox_modules.hpp");
        unsigned long long mh = vox_fnv1a(modHdr, 1469598103934665603ull);
        mh = vox_fnv1a(modSrc, mh);
        // 模块对象只依赖模块源码/header/编译选项，不依赖项目目录。
        // 这样不同项目可复用同一套标准库模块对象。
        mh = vox_fnv1a(pchFlags, mh);
        fs::path modCacheDir = fs::temp_directory_path() / "vox_cache" / "modules";
        std::error_code em; fs::create_directories(modCacheDir, em);
        fs::path modObj = modCacheDir / (vox_hex64(mh) + ".o");
        if (!fs::exists(modObj)) {
            fs::path bundled = fs::path(runtimeDir) / ".voxcache" / "modules" / (vox_hex64(mh) + ".o");
            std::error_code eb;
            if (fs::exists(bundled)) fs::copy_file(bundled, modObj, fs::copy_options::overwrite_existing, eb);
        }
        if (!fs::exists(modObj)) {
            std::string modCmd = "\"" + to_str(gxx) + "\" -std=c++20 " + pchFlags + includeFlags
                               + " -c \"" + to_str(modCpp) + "\" -o \"" + to_str(modObj) + "\"";
            if (verbose) std::cout << "[ModuleCache] building " << to_str(modObj) << "\n";
            if (run_process(modCmd) != 0) {
                errOut = "Failed to compile module implementation";
                return false;
            }
        } else if (verbose) {
            std::cout << "[ModuleCache] hit " << to_str(modObj) << "\n";
        }
        extensionObjects.push_back(modObj);
    }

    // 9. 拼接最终编译命令
    std::string cmd = "\"" + to_str(gxx) + "\" -std=c++20 " + pchFlags + includeFlags;

    if (fs::exists(gxx.parent_path() / ("ld.lld" + std::string(exeSuffix())))) {
        cmd += " -fuse-ld=lld";
    }

    if (useModulePCH) {
        cmd += " -include \"" + to_str(moduleHpp) + "\"";
        cmd += " -Winvalid-pch";
    }

    cmd += " \"" + to_str(tmpCpp) + "\"";
    for (const auto& obj : extensionObjects) {
        cmd += " \"" + to_str(obj) + "\"";
    }

    if (generated.find("ziplib.cpp") != std::string::npos){
        fs::path minizC = runtimeDir / "vendor" / "miniz" / "miniz.c";
        if (fs::exists(minizC)) cmd += " \"" + to_str(minizC) + "\"";
    }

    // 7. 资源文件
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
        // 资源 .o 按 RC 内容缓存；开发时反复构建不必每次跑 windres。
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

        // 资源 .o 按 RC 内容缓存；开发时反复构建不必每次跑 windres。
        fs::path resCacheDir = fs::temp_directory_path() / "vox_cache" / "res";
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

    // 8. 链接参数
    for (const auto& lib : libPaths) cmd += " -L \"" + to_str(lib) + "\"";
    
    if (!libNames.empty()) {
        cmd += " -Wl,--start-group";
        for (const auto& name : libNames) cmd += " -l" + name;
        cmd += " -Wl,--end-group";
    }

    cmd += " -o \"" + to_str(outExe) + "\"";

    #ifdef _WIN32
        cmd += " -lopengl32 -lgdi32 -luser32 -lshell32 -lkernel32";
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
        fs::path appMainSrc = vox_split_dir(includeDir) / "vox_app_main.cpp";
        fs::path appPrefix = vox_split_dir(includeDir) / "vox_app_prefix.hpp";
        fs::path appPrefixCpp = vox_split_dir(includeDir) / "vox_app_prefix.cpp";
        fs::path appDllCpp = vox_split_dir(includeDir) / "vox_app_dll.cpp";
        std::string prefix = readFileText(appPrefix);
        bool fullApp = std::getenv("VOX_APP_FULL") != nullptr ||
                       prefix.find("\nclass ") != std::string::npos ||
                       prefix.find("\nstruct ") != std::string::npos ||
                       prefix.find("Exception") != std::string::npos;
        std::string appSrc = readFileText(fullApp ? tmpCpp : appMainSrc);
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
        if (fullApp) {
            appSrc.replace(mp, needle.size(), repl);
            std::ofstream o(appDllCpp, std::ios::binary); o << appSrc;
        } else {
            std::ofstream o(appDllCpp, std::ios::binary); o << "#include \"vox_app_prefix.hpp\"\n" << mainPart;
        }

        std::vector<fs::path> appUnits;
        if (!fullApp) {
            std::string unitList = readFileText(vox_split_dir(includeDir) / "vox_app_units.txt");
            std::istringstream us(unitList);
            std::string un;
            while (std::getline(us, un)) {
                if (un.empty()) continue;
                fs::path uf = vox_split_dir(includeDir) / un;
                std::string usrc = readFileText(uf);
                unsigned long long uh = vox_fnv1a(prefix, 1469598103934665603ull);
                uh = vox_fnv1a(usrc, uh);
                uh = vox_fnv1a(pchFlags, uh);
                fs::path uo = vox_split_dir(includeDir) / ("vox_app_unit_" + vox_hex64(uh) + ".o");
                if (!fs::exists(uo)) {
                    std::string uc = "\"" + to_str(gxx) + "\" -std=c++20 " + pchFlags + includeFlags
                                   + " -DVOX_NO_STB_IMPL -c \"" + to_str(uf) + "\" -o \"" + to_str(uo) + "\"";
                    if (runCompileCmd(uc) != 0) { errOut = "vox run: app unit failed"; return false; }
                }
                appUnits.push_back(uo);
            }
        }

        unsigned long long appH = vox_fnv1a(appSrc, 1469598103934665603ull);
        appH = vox_fnv1a(pchFlags, appH);
        fs::path appDll = vox_split_dir(includeDir) / ("vox_app_" + vox_hex64(appH) + ".dll");
        fs::path appDllTmp = appDll; appDllTmp += ".tmp";
        std::string dllCmd = cmd;
        auto tp = dllCmd.find("\"" + to_str(tmpCpp) + "\"");
        if (tp != std::string::npos) dllCmd.replace(tp, ("\"" + to_str(tmpCpp) + "\"").size(), "\"" + to_str(appDllCpp) + "\"");
        {
            {
                std::string src = "\"" + to_str(appDllCpp) + "\"";
                auto sp = dllCmd.find(src);
                if (sp != std::string::npos) {
                    std::string extra;
                    for (const auto& uo : appUnits) extra += " \"" + to_str(uo) + "\"";
                    dllCmd.insert(sp + src.size(), extra);
                }
            }
        }
        auto op = dllCmd.find(" -o \"" + to_str(outExe) + "\"");
        if (op != std::string::npos) dllCmd.replace(op, (" -o \"" + to_str(outExe) + "\"").size(), " -DVOX_NO_STB_IMPL -shared -o \"" + to_str(appDllTmp) + "\"");
        if (verbose) std::cout << "\nCompiling run DLL: " << dllCmd << std::endl;
        if (runCompileCmd(dllCmd) != 0) { errOut = "vox run: DLL compile failed"; return false; }
        { std::error_code er; fs::remove(appDll, er); fs::rename(appDllTmp, appDll, er); if (er) { errOut = "vox run: cannot replace DLL"; return false; } }
        fs::path manifest = vox_split_dir(includeDir) / "vox_app.manifest";
        fs::path manifestTmp = manifest; manifestTmp += ".tmp";
        { std::ofstream mf(manifestTmp, std::ios::binary); mf << to_str(appDll); }
        { std::error_code er; fs::remove(manifest, er); fs::rename(manifestTmp, manifest, er); }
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
        fs::path hostCpp = fs::temp_directory_path() / "vox_cache" / "vox_runner.cpp";
        fs::create_directories(hostCpp.parent_path());
        {
            std::ofstream h(hostCpp, std::ios::binary);
            h << R"CPP(
#include <cstdio>
#include <string>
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
    for (;;) {
        vox_read_manifest(mp, path, MAX_PATH);
        WIN32_FILE_ATTRIBUTE_DATA before;
        if (mp && *mp) GetFileAttributesExA(mp, GetFileExInfoStandard, &before);
        else GetFileAttributesExA(path, GetFileExInfoStandard, &before);
        vox_hot_log("load");
        HMODULE h = LoadLibraryA(path);
        if (!h) { vox_hot_log("load-failed"); std::fprintf(stderr, "vox run: cannot load %s (error %lu)\n", path, GetLastError()); return 1; }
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
                HANDLE ph = OpenProcess(PROCESS_QUERY_LIMITED_INFORMATION, FALSE, parentPid);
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
        fs::path hostCacheDir = fs::temp_directory_path() / "vox_cache" / "host";
        std::error_code eh; fs::create_directories(hostCacheDir, eh);
        fs::path hostExe = hostCacheDir / (vox_hex64(hh) + exeSuffix());
        if (!fs::exists(hostExe)) {
            std::string hostCmd = "\"" + to_str(gxx) + "\" -std=c++20 -O0 \"" + to_str(hostCpp) + "\" -o \"" + to_str(hostExe) + "\"";
#ifdef _WIN32
            hostCmd += " -luser32";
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
        ret = runCompileCmd(cmd);

        // ★ 模块 PCH 万一失效（比如 g++ 版本/flags 变化）：回退到完整编译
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
            ret = runCompileCmd(fallbackCmd);

            // 回退成功说明缓存已损坏：删掉 .gch，下次重新生成
            if (ret == 0) {
                std::error_code e;
                fs::remove(moduleGch, e);
            }
        }
    }

    std::error_code ec;
    fs::remove(tmpCpp, ec);
    if (!tmpRc.empty()) fs::remove(tmpRc, ec);
    if (!tmpRes.empty() && !resCached) fs::remove(tmpRes, ec);

    if (ret != 0){
        errOut = "Compilation failed (exit code " + std::to_string(ret) + ")";
        return false;
    }

    // 9. 跨平台打包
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

    // 10. 拷贝 DLL
    if (copyDlls) {
        for (const auto& binDir : dllDirs) {
            for (const auto& entry : fs::directory_iterator(binDir)){
                if (entry.path().extension() == ".dll") {
                    fs::copy_file(entry.path(), outExe.parent_path() / entry.path().filename(), fs::copy_options::overwrite_existing, ec);
                }
            }
        }
    }

    // 11. 写入缓存
    if (!debug && ret == 0 && fs::exists(outExe) && !cacheExe.empty()) {
        fs::copy_file(outExe, cacheExe, fs::copy_options::overwrite_existing, ec);
    }
    return true;
}

// ============================================================
// 子命令
// ============================================================
static int cmdHelp(){
    std::cout <<
        "Vox compiler CLI (v" << VOX_VERSION << ")\n\n"
        "Usage:\n"
        "  vox run <file.vox> [options]    Compile and run immediately\n"
        "    -v, --verbose [mode]  Print detailed logs (modes: source, ast, c, all)\n"
        "    -w, --window                  Copy dependency DLLs\n"
        "    -g, --gui                     Build as GUI app\n"
        "    -O, --op                      Enable O2 optimization\n\n"
        "    -d, --debug                   Fast debug build: skip cache, resource embedding,\n"
        "                                  packaging; add -fno-stack-protector for faster iteration\n"
        "    --hot                         Run through a persistent DLL runner and watch changes\n"
    "    --nowarning                   suppress all warnings\n"
        "    -k, --keepgoing               List all type errors at once\n\n"
        "  vox build <file.vox|exe> [options] Compile into a distributable package\n"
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
        "  vox install-extension [path]  Install Vox VSCode extension (.vsix)\n"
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
    if (key == "cpp") config["mingw"] = val;
    else config[key] = val;
    if (writeConfig(config)) {
        std::cout << "Config updated: " << key << " = " << val << "\n";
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
    
    // 1. 复制模板目录
    std::error_code ec;
    fs::copy(tmplDir, targetDir, fs::copy_options::recursive, ec);
    if (ec) { std::cerr << "Copy failed: " << ec.message() << "\n"; return 1; }
    
    // 2. 替换代码里的占位符 __PROJECT_NAME__
    for (auto& p : fs::recursive_directory_iterator(targetDir)) {
        if (p.is_regular_file()) {
            std::string content = readFileText(p.path());
            if (content.find("__PROJECT_NAME__") != std::string::npos) {
                size_t pos = 0;
                while ((pos = content.find("__PROJECT_NAME__", pos)) != std::string::npos) {
                    content.replace(pos, 16, projName);
                    pos += projName.length();
                }
                // ★ 加上 std::ios::binary，防止 Windows 下 \r\n 变成 \r\r\n
                std::ofstream out(p.path(), std::ios::binary);
                out << content;
            }
        }
    }

    // 3. 自动生成 vox.json
    fs::path targetJson = targetDir / "vox.json";
    fs::path targetToml = targetDir / "vox.toml";
    if (!fs::exists(targetJson) && !fs::exists(targetToml)) {
        auto gConfig = readConfig();
        std::string company = gConfig.count("company-name") ? gConfig["company-name"] : "unknown";
        std::string url = gConfig.count("company-url") ? gConfig["company-url"] : "unknown";
        std::string devs = gConfig.count("developers") ? gConfig["developers"] : "Your Name";
        
        // 处理开发者列表
        std::string devJson = "[";
        std::stringstream ss(devs);
        std::string dev;
        bool first = true;
        while (std::getline(ss, dev, ',')) {
            while(!dev.empty() && isspace((unsigned char)dev.front())) dev.erase(dev.begin());
            while(!dev.empty() && isspace((unsigned char)dev.back())) dev.pop_back();
            if (!dev.empty()) {
                if (!first) devJson += ", ";
                first = false;
                devJson += "\"" + dev + "\"";
            }
        }
        devJson += "]";

        // ★ 处理图标：三级查找（全局配置 > exe目录默认 > 模板自带）
        std::string finalIconJson = "\"\""; // 默认为空
        fs::path srcIcon;
        
        // 1. 优先从全局配置读取
        if (gConfig.count("icon")) {
            srcIcon = fs::path(gConfig["icon"]);
            if (!srcIcon.is_absolute()) srcIcon = exeDir() / srcIcon;
        }
        
        // 2. 如果没配置，从 exe 目录下找默认的 "Vox Logo.ico"
        if (!fs::exists(srcIcon)) {
            std::vector<std::string> defaultNames = {"Vox Logo.ico", "vox logo.ico", "Vox Logo.png", "vox logo.png", "icon.ico"};
            for (const auto& name : defaultNames) {
                if (fs::exists(exeDir() / name)) {
                    srcIcon = exeDir() / name;
                    break;
                }
            }
        }
        
        // 3. 如果 exe 目录下也没有，看看模板里是不是自带了
        if (!fs::exists(srcIcon)) {
            std::vector<std::string> tmplNames = {"Vox Logo.ico", "vox logo.ico", "Vox Logo.png", "vox logo.png"};
            for (const auto& name : tmplNames) {
                if (fs::exists(targetDir / name)) {
                    srcIcon = targetDir / name;
                    break;
                }
            }
        }
        
        // 如果找到了图标，拷贝到新项目并写入 JSON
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

// 内部公共构建逻辑
static int doBuild(const std::string& fileStr, bool verbose, bool showSource, bool showAst, bool showC, bool window, bool gui, bool optimize, bool standalone, const MetaData& cliMeta, bool doRun, bool debug) {
    // 开发运行默认使用模块对象增量；vox build 仍走单 TU。
    if (!optimize && !standalone && std::getenv("VOX_MODULE_OBJECTS") == nullptr) {
#if defined(_WIN32)
        _putenv_s("VOX_MODULE_OBJECTS", "1");
#else
        setenv("VOX_MODULE_OBJECTS", "1", 1);
#endif
    }
    if (doRun) {
#if defined(_WIN32)
        _putenv_s("VOX_RUN_MODE", "1");
#else
        setenv("VOX_RUN_MODE", "1", 1);
#endif
        if (std::getenv("VOX_SPLIT_DIR") == nullptr) {
            std::string abs = to_str(fs::absolute(fileStr));
            fs::path dir = fs::temp_directory_path() / "vox_cache" / "run" / "_shared";
            std::error_code de; fs::create_directories(dir, de);
            std::string ds = to_str(dir);
#if defined(_WIN32)
            _putenv_s("VOX_SPLIT_DIR", ds.c_str());
#else
            setenv("VOX_SPLIT_DIR", ds.c_str(), 1);
#endif
        }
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

        // ★ -k 收集到的错误：先把 warning 倒出来，再倒 error，然后收工
        if (doRun && !parser.errors().empty()){
            // ★ 统一出口：不足一个换行就补，多出来的不管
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

        // ★ 这一步也套上 try：-k 时把它的错误并入同一批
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

        generated = ast->toC();
        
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
                        for (const auto& stmt : prog->statements){
                            std::string code; std::string cn;
                            if (stmt->isClassLike(cn)) code = stmt->toCImpl();
                            else if (auto fn = std::dynamic_pointer_cast<FunctionDeclNode>(stmt)){
                                bool variadicFn = false;
                                for (const auto& p : fn->params) if (p.isVariadic) variadicFn = true;
                                if (!fn->isExtern && fn->body && fn->templateParams.empty() && !variadicFn) code = fn->toC();
                            } else if (auto var = std::dynamic_pointer_cast<VariableDeclNode>(stmt)){
                                code = var->toC();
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
        outExe = vox_split_dir(includeDir) / ("vox_runner" + std::string(exeSuffix()));
    }

    std::string err;
    if (!compileToExe(generated, outExe, includeDir, searchDirs, err, verbose, window, gui, optimize, standalone, pc, debug)){
        std::cerr << err << "\n"; return 1;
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
#if defined(_WIN32)
        _putenv_s("VOX_PARENT_PID", std::to_string(GetCurrentProcessId()).c_str());
        {
            std::string hs = "\"" + to_str(outExe) + "\"";
            int wlen = MultiByteToWideChar(CP_UTF8, 0, hs.c_str(), -1, NULL, 0);
            std::wstring wcmd(wlen, 0);
            MultiByteToWideChar(CP_UTF8, 0, hs.c_str(), -1, &wcmd[0], wlen);
            STARTUPINFOW si = {0}; si.cb = sizeof(si);
            PROCESS_INFORMATION pi = {0};
            if (CreateProcessW(NULL, &wcmd[0], NULL, NULL, 1, 0, NULL, NULL, &si, &pi)) {
                hotHost = pi.hProcess;
                CloseHandle(pi.hThread);
            }
        }
#else
        std::string launch = "\"" + to_str(outExe) + "\" &";
        std::system(launch.c_str());
#endif
        std::error_code te;
        auto last = fs::last_write_time(srcAbs, te);
        std::cout << "[vox hot] watching " << fileStr << "\n";
        for (;;) {
#if defined(_WIN32)
            #if defined(_WIN32)
            if (hotHost && WaitForSingleObject(hotHost, 0) == 0) return 0;
#endif
#endif
            std::this_thread::sleep_for(std::chrono::milliseconds(400));
            std::error_code ce;
            auto now = fs::last_write_time(srcAbs, ce);
            if (ce || now == last) continue;
            last = now;
            hotAppend("watch-trigger");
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
            if (rc != 0) std::cerr << "[vox hot] rebuild failed\n";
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
            std::string runCommand = "\"" + to_str(outExe) + "\"";

            int runResult = run_process(runCommand, includeDir, gxxPath().parent_path());

            std::cerr << "[vox] executable exit code: " << runResult << "\n";

            return runResult;
        } else {
            std::cout << "Cross-compiled to " << target << ". Cannot run on " << currentSys << ".\n";
        }
    } else {
        std::cout << "Build succeeded: " << to_str(outExe) << "\n";
    }
    return 0;
}

static int cmdBuildBundle(const fs::path& outFile, const fs::path& exePath, 
                          const std::vector<fs::path>& folders, const std::vector<fs::path>& files) {
    std::cout << "Bundling resources into standalone executable...\n";
    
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
    std::cout << "✅ Standalone executable created: " << to_str(outFile) << "\n";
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
    fs::path dir = fs::temp_directory_path() / "vox_cache" / "warm";
    std::error_code ec; fs::create_directories(dir, ec);
    fs::path src = dir / "warm.v";
    { std::ofstream o(src, std::ios::binary); o << "using Code;\nDebug.log(\"warm\");\n"; }
    int rc = doBuild(to_str(src), verbose, false, false, false, false, false, false, false, MetaData(), false, true);
    if (rc != 0) return rc;

    fs::path split = fs::temp_directory_path() / "vox_cache" / "run" / "_shared";
    fs::path bundle = exeDir() / "Lib" / "Code" / ".voxcache";
    std::error_code ce; fs::create_directories(bundle / "modules", ce); fs::create_directories(bundle / "run" / "_shared", ce);
    for (const auto& name : {"vox_modules.hpp", "vox_modules.hpp.gch", "vox_modules.hpp.gch.hash"}) {
        fs::path f = split / name;
        if (fs::exists(f)) fs::copy_file(f, bundle / "run" / "_shared" / name, fs::copy_options::overwrite_existing, ce);
    }
    fs::path modSrc = fs::temp_directory_path() / "vox_cache" / "modules";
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
                         "  developers        Set developer names (comma separated)\n"
                         "  icon              Set default icon path (e.g. C:\\logo.ico)\n";
            return 0;
        }
        if (argc < 3) { std::cerr << "Usage: vox config <key> [value]\n"; return 1; }
        return cmdConfig(ansiToUtf8(argv[2]), (argc >= 4) ? ansiToUtf8(argv[3]) : "");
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

        // `vox install-extension`            → 查找 ./extensions 和 exe 同级的 extensions
        // `vox install-extension <dir>`      → 查找指定目录里的 .vsix
        // `vox install-extension <file.vsix>`→ 直接安装指定文件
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
                std::cout << "✅ Extension installed successfully!\n"
                             "   Please restart VSCode or reload the window to take effect.\n";
            } else {
                std::cerr << "❌ Failed to install extension.\n";
                return 1;
            }
        }
        return 0;
    }

    if (sub == "run" || sub == "build") {
        bool isBuild = (sub == "build");
        std::string file;
        bool verbose = false, window = false, gui = false, optimize = false, standalone = false;
        bool debug = false;
        bool showSource = false, showAst = false, showC = false;
        g_extraSearchDirs.clear();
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
                             "  -O, --op              Enable O2 optimization\n"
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
                std::cout << "Usage: vox run <file.vox> [options]\n\n"
                            "Options:\n"
                            "  -g, --gui             Build as GUI app\n"
                            "  -w, --window          Copy dependency DLLs\n"
                            "  -O, --op              Enable O2 optimization\n"
                            "  -d, --debug           Fast debug build (skip cache/resources/packaging)\n"
                            "  -v, --verbose [mode]  Print detailed logs (modes: source, ast, c, all)\n"
                            "  --nowarning                   suppress all warnings\n"
                            "  -k, --keepgoing       List all type errors at once\n\n";
            }
            return 0;
        }

        for (int i = 2; i < argc; ++i) {
            std::string a = ansiToUtf8(argv[i]);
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
            else if (a == "--window" || a == "-w") window = true;
            else if (a == "--gui" || a == "-g") gui = true;
            else if (a == "--op" || a == "-O") optimize = true;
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
            else if (isBuild && a == "--dev" && i + 1 < argc) cliMeta.developers.push_back(ansiToUtf8(argv[++i]));
            else if (isBuild && a == "--folder" && i + 1 < argc) addFolders.push_back(fs::path(ansiToUtf8(argv[++i])));
            else if (isBuild && a == "--file" && i + 1 < argc) addFiles.push_back(fs::path(ansiToUtf8(argv[++i])));
            else if (isBuild && a == "-o" && i + 1 < argc) bundleExeName = fs::path(ansiToUtf8(argv[++i]));
            else if (a == "-I" && i + 1 < argc) g_extraSearchDirs.push_back(ansiToUtf8(argv[++i]));
            else if (a.rfind("-I", 0) == 0 && a.size() > 2) g_extraSearchDirs.push_back(a.substr(2));
            else if (a == "--nowarning") g_noWarning = true;                        // ★
            else if (a == "--keepgoing" || a == "-k" || a == "--keep-going")
                g_keepGoing = true;                                                 // ★
            else if (file.empty()) file = a;
            else { std::cerr << "Unexpected arg: " << a << "\n"; return 1; }
        }
        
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

            Lexer lexer(code, to_str(srcAbs));
            std::vector<Token> tokens = lexer.tokenize();
            Parser parser(tokens, code, to_str(srcAbs), to_str(srcDir), nullptr, searchDirs);
            voxApplyParserFlags(parser, /*allowKeepGoing=*/false);  // ★ build 首错即停
            AstNodePtr ast = parser.parse();

            // ★ 和 `vox run` 保持一致：必须跑完整的语义检查。
            //   否则顶层全局变量不会被改名成 vox_g_xxx，生成的 C++ 会报
            //   'xxx was not declared in this scope'。
            parser.typeCheckProgram(ast);

            if (showAst) {
                std::cout << "\nAST:\n" << ast->toString() << std::endl;
            }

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
            std::cout << "    " << e.code() << "\n";
            if (e.caretCol() >= 0) {
                std::string cl(e.caretCol(), ' '); cl += '^';
                for (int i = 1; i < e.caretLen(); ++i) cl += '~';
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
        if (!compileToExe(generated, outExe, srcDir, searchDirs, err, verbose, window, gui, optimize, standalone, pc, false)) {
            std::cerr << err << "\n"; return 1;
        }
        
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

    if (sub == "clean") {
        std::error_code ec;
        fs::path cacheDir = fs::temp_directory_path() / "vox_cache";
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