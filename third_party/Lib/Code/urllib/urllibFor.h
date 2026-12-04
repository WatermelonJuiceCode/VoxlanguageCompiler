#ifndef VOX_URLLIB_FOR_H
#define VOX_URLLIB_FOR_H

#include <cstdint>
#include <string>
#include <map>
#include <vector>
#include <mutex>
#include <cstdio>
#include <cstring>
#include <cctype>
#include <cstdlib>

#include "vox_runtime.h"

// =================================================================
//  公共部分：Resp / 配置 / 工具
// =================================================================
namespace vox_urllib_detail {

struct Resp {
    int status = 0;
    std::string body;                  // UTF-8 文本（body.size() 是字节数）
    std::string error;
    std::map<std::string, std::string> headers;   // 键已转小写
};

// ---- 全局配置 ----
inline int&  g_connectTimeout() { static int  v = 5;          return v; }
inline int&  g_readTimeout()    { static int  v = 30;         return v; }
inline bool& g_insecure()       { static bool v = false;      return v; }
inline bool& g_followRedirects(){ static bool v = true;       return v; }
inline std::string& g_userAgent(){ static std::string v = "Vox/1.0"; return v; }
inline std::string& g_proxyHost(){ static std::string v = ""; return v; }
inline int&  g_proxyPort()      { static int  v = 0;          return v; }

// ---- 响应表 ----
inline std::vector<Resp*>& respTable() { static std::vector<Resp*> t; return t; }
inline std::mutex& respMutex() { static std::mutex m; return m; }

inline int64_t storeResp(Resp* r) {
    std::lock_guard<std::mutex> lk(respMutex());
    respTable().push_back(r);
    return (int64_t)respTable().size();   // 1-based
}

// ★ 安全访问：句柄越界 / 已销毁 → nullptr
inline Resp* getResp(int64_t h) {
    std::lock_guard<std::mutex> lk(respMutex());
    if (h < 1 || h > (int64_t)respTable().size()) return nullptr;
    return respTable()[(size_t)(h - 1)];
}

// ---- URL 编码 ----
inline std::string urlEncode(const std::string& s) {
    static const char* hex = "0123456789ABCDEF";
    std::string out;
    out.reserve(s.size() * 3);
    for (unsigned char c : s) {
        if ((c >= 'A' && c <= 'Z') || (c >= 'a' && c <= 'z') ||
            (c >= '0' && c <= '9') ||
            c == '-' || c == '_' || c == '.' || c == '~') {
            out += (char)c;
        } else {
            out += '%';
            out += hex[(c >> 4) & 0xF];
            out += hex[c & 0xF];
        }
    }
    return out;
}

// ★ 新增：URL 解码
inline std::string urlDecode(const std::string& s) {
    auto hv = [](char ch) -> int {
        if (ch >= '0' && ch <= '9') return ch - '0';
        if (ch >= 'a' && ch <= 'f') return ch - 'a' + 10;
        if (ch >= 'A' && ch <= 'F') return ch - 'A' + 10;
        return -1;
    };
    std::string out;
    out.reserve(s.size());
    size_t i = 0;
    while (i < s.size()) {
        char c = s[i];
        if (c == '%' && i + 2 < s.size()) {
            int hi = hv(s[i + 1]);
            int lo = hv(s[i + 2]);
            if (hi >= 0 && lo >= 0) {
                out += (char)((hi << 4) | lo);
                i += 3;
                continue;
            }
        }
        if (c == '+') { out += ' '; i++; continue; }
        out += c;
        i++;
    }
    return out;
}

// ---- base64 ----
inline std::string base64Encode(const std::string& s) {
    static const char* tbl =
        "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789+/";
    std::string out;
    out.reserve(((s.size() + 2) / 3) * 4);
    size_t i = 0;
    while (i + 2 < s.size()) {
        unsigned a = (unsigned char)s[i];
        unsigned b = (unsigned char)s[i + 1];
        unsigned c = (unsigned char)s[i + 2];
        out += tbl[(a >> 2) & 0x3F];
        out += tbl[((a & 0x03) << 4) | ((b >> 4) & 0x0F)];
        out += tbl[((b & 0x0F) << 2) | ((c >> 6) & 0x03)];
        out += tbl[c & 0x3F];
        i += 3;
    }
    size_t rest = s.size() - i;
    if (rest == 1) {
        unsigned a = (unsigned char)s[i];
        out += tbl[(a >> 2) & 0x3F];
        out += tbl[(a & 0x03) << 4];
        out += "==";
    } else if (rest == 2) {
        unsigned a = (unsigned char)s[i];
        unsigned b = (unsigned char)s[i + 1];
        out += tbl[(a >> 2) & 0x3F];
        out += tbl[((a & 0x03) << 4) | ((b >> 4) & 0x0F)];
        out += tbl[(b & 0x0F) << 2];
        out += "=";
    }
    return out;
}

// ---- 解析 header 块（重复头用 ", " 拼接） ----
inline void parseHeaderBlock(const std::string& block,
                             std::map<std::string, std::string>& out) {
    std::size_t i = 0;
    while (i < block.size()) {
        std::size_t eol = block.find('\n', i);
        if (eol == std::string::npos) eol = block.size();
        std::string line = block.substr(i, eol - i);
        while (!line.empty() &&
               (line.back() == '\r' || line.back() == '\n')) line.pop_back();
        i = (eol < block.size()) ? eol + 1 : block.size();

        if (line.empty()) continue;
        auto colon = line.find(':');
        if (colon == std::string::npos) continue;

        std::string name = line.substr(0, colon);
        std::string val  = line.substr(colon + 1);
        while (!val.empty() && (val.front() == ' ' || val.front() == '\t'))
            val.erase(val.begin());
        while (!val.empty() && (val.back()  == ' ' || val.back()  == '\t'))
            val.pop_back();

        for (char& c : name) c = (char)std::tolower((unsigned char)c);

        // ★ 重复 header（Set-Cookie 等）用 ", " 拼接
        auto it = out.find(name);
        if (it != out.end()) {
            it->second += ", " + val;
        } else {
            out[name] = val;
        }
    }
}

// ---- ParsedUrl + 完整 parseUrl ----
struct ParsedUrl {
    std::string scheme;     // 小写
    std::string userinfo;   // "user:pass" 或空
    std::string host;       // 不含方括号（WinHTTP 要这样）
    int         port = 80;
    std::string path;       // 含 query，以 / 开头
    std::string fragment;   // 请求不发
};

inline bool parseUrl(const std::string& url, ParsedUrl& out) {
    std::string s = url;

    // 1) scheme
    auto sp = s.find("://");
    if (sp != std::string::npos) {
        out.scheme = s.substr(0, sp);
        for (auto& c : out.scheme) c = (char)std::tolower((unsigned char)c);
        s = s.substr(sp + 3);
    } else {
        out.scheme = "http";
    }

    // 2) fragment（请求不发）
    auto fp = s.find('#');
    if (fp != std::string::npos) {
        out.fragment = s.substr(fp + 1);
        s = s.substr(0, fp);
    }

    // 3) authority / path
    std::string authority;
    auto pp = s.find('/');
    if (pp == std::string::npos) {
        authority = s;
        out.path = "/";
    } else {
        authority = s.substr(0, pp);
        out.path = s.substr(pp);
    }

    // 4) userinfo
    auto ap = authority.find('@');
    if (ap != std::string::npos) {
        out.userinfo = authority.substr(0, ap);
        authority = authority.substr(ap + 1);
    }

    // 5) host / port（IPv6 用 [..]）
    if (!authority.empty() && authority[0] == '[') {
        auto rb = authority.find(']');
        if (rb == std::string::npos) return false;
        out.host = authority.substr(1, rb - 1);   // 剥方括号
        if (rb + 1 < authority.size() && authority[rb + 1] == ':') {
            try { out.port = std::stoi(authority.substr(rb + 2)); }
            catch (...) { return false; }
        } else {
            out.port = (out.scheme == "https") ? 443 : 80;
        }
    } else {
        auto cp = authority.rfind(':');
        if (cp != std::string::npos) {
            out.host = authority.substr(0, cp);
            try { out.port = std::stoi(authority.substr(cp + 1)); }
            catch (...) { return false; }
        } else {
            out.host = authority;
            out.port = (out.scheme == "https") ? 443 : 80;
        }
    }

    if (out.host.empty()) return false;
    if (out.path.empty() || out.path[0] != '/') out.path = "/" + out.path;
    return true;
}

} // namespace vox_urllib_detail

// =================================================================
//  平台后端：doRequest
// =================================================================
#ifdef _WIN32

#ifndef NOMINMAX
#define NOMINMAX
#endif
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#ifndef _WIN32_WINNT
#define _WIN32_WINNT 0x0601   // Windows 7+ 才能用 WinHTTP
#endif

#include <windows.h>
#include <winhttp.h>

namespace vox_urllib_detail {

inline std::wstring toW(const std::string& s) {
    if (s.empty()) return L"";
    int len = MultiByteToWideChar(CP_UTF8, 0, s.c_str(), (int)s.size(), nullptr, 0);
    std::wstring w(len, 0);
    MultiByteToWideChar(CP_UTF8, 0, s.c_str(), (int)s.size(), &w[0], len);
    return w;
}

inline Resp doRequest(const std::string& method, const std::string& url,
                      const std::string& body,
                      const std::map<std::string, std::string>& headers) {
    Resp r;
    ParsedUrl pu;
    if (!parseUrl(url, pu)) {
        r.error = "invalid URL: " + url;
        return r;
    }

    std::wstring wHost   = toW(pu.host);
    std::wstring wPath   = toW(pu.path);   // 含 query
    std::wstring wMethod = toW(method);
    std::wstring wUA     = toW(g_userAgent());

    HINTERNET hSess = WinHttpOpen(wUA.c_str(),
                                   WINHTTP_ACCESS_TYPE_DEFAULT_PROXY,
                                   WINHTTP_NO_PROXY_NAME,
                                   WINHTTP_NO_PROXY_BYPASS, 0);
    if (!hSess) { r.error = "WinHttpOpen failed"; return r; }

    // ★ 代理
    std::wstring proxyW;
    if (!g_proxyHost().empty()) {
        int pp = g_proxyPort() > 0 ? g_proxyPort() : 8080;
        proxyW = toW(g_proxyHost() + ":" + std::to_string(pp));
        WINHTTP_PROXY_INFO pi = {};
        pi.dwAccessType = WINHTTP_ACCESS_TYPE_NAMED_PROXY;
        pi.lpszProxy = &proxyW[0];
        WinHttpSetOption(hSess, WINHTTP_OPTION_PROXY, &pi, sizeof(pi));
    }

    // ★ 超时
    int ct = g_connectTimeout() * 1000;
    int rt = g_readTimeout()    * 1000;
    if (ct < 0) ct = 0;
    if (rt < 0) rt = 0;
    WinHttpSetTimeouts(hSess, ct, ct, ct, rt);

    HINTERNET hConn = WinHttpConnect(hSess, wHost.c_str(),
                                      (INTERNET_PORT)pu.port, 0);
    if (!hConn) {
        WinHttpCloseHandle(hSess);
        r.error = "WinHttpConnect failed";
        return r;
    }

    DWORD flags = (pu.scheme == "https") ? WINHTTP_FLAG_SECURE : 0;
    HINTERNET hReq = WinHttpOpenRequest(hConn, wMethod.c_str(), wPath.c_str(),
                                         nullptr, WINHTTP_NO_REFERER,
                                         WINHTTP_DEFAULT_ACCEPT_TYPES, flags);
    if (!hReq) {
        WinHttpCloseHandle(hConn);
        WinHttpCloseHandle(hSess);
        r.error = "WinHttpOpenRequest failed";
        return r;
    }

    // ★ 重定向策略
    {
        DWORD policy = g_followRedirects()
            ? WINHTTP_OPTION_REDIRECT_POLICY_ALWAYS
            : WINHTTP_OPTION_REDIRECT_POLICY_NEVER;
        WinHttpSetOption(hReq, WINHTTP_OPTION_REDIRECT_POLICY,
                         &policy, sizeof(policy));
    }

    // ★ SSL 忽略（开发用）
    if (g_insecure()) {
        DWORD secFlags = SECURITY_FLAG_IGNORE_UNKNOWN_CA
                       | SECURITY_FLAG_IGNORE_CERT_DATE_INVALID
                       | SECURITY_FLAG_IGNORE_CERT_CN_INVALID
                       | SECURITY_FLAG_IGNORE_CERT_WRONG_USAGE;
        WinHttpSetOption(hReq, WINHTTP_OPTION_SECURITY_FLAGS,
                         &secFlags, sizeof(secFlags));
    }

    // ★ userinfo → Basic 认证
    if (!pu.userinfo.empty()) {
        std::wstring wh = toW("Authorization: Basic " + base64Encode(pu.userinfo));
        WinHttpAddRequestHeaders(hReq, wh.c_str(), (DWORD)-1L,
                                  WINHTTP_ADDREQ_FLAG_ADD);
    }

    // 自定义 header
    for (const auto& kv : headers) {
        std::wstring wh = toW(kv.first + ": " + kv.second);
        WinHttpAddRequestHeaders(hReq, wh.c_str(), (DWORD)-1L,
                                  WINHTTP_ADDREQ_FLAG_ADD | WINHTTP_ADDREQ_FLAG_REPLACE);
    }

    BOOL ok = WinHttpSendRequest(
        hReq,
        WINHTTP_NO_ADDITIONAL_HEADERS, 0,
        body.empty() ? WINHTTP_NO_REQUEST_DATA : (LPVOID)body.data(),
        (DWORD)body.size(), (DWORD)body.size(), 0);
    if (!ok) {
        DWORD err = GetLastError();
        WinHttpCloseHandle(hReq);
        WinHttpCloseHandle(hConn);
        WinHttpCloseHandle(hSess);
        r.error = "WinHttpSendRequest failed: " + std::to_string(err);
        return r;
    }

    if (!WinHttpReceiveResponse(hReq, nullptr)) {
        WinHttpCloseHandle(hReq);
        WinHttpCloseHandle(hConn);
        WinHttpCloseHandle(hSess);
        r.error = "WinHttpReceiveResponse failed";
        return r;
    }

    // 状态码
    DWORD statusCode = 0, sz = sizeof(statusCode);
    WinHttpQueryHeaders(hReq,
                        WINHTTP_QUERY_STATUS_CODE | WINHTTP_QUERY_FLAG_NUMBER,
                        WINHTTP_HEADER_NAME_BY_INDEX,
                        &statusCode, &sz, WINHTTP_NO_HEADER_INDEX);
    r.status = (int)statusCode;

    // 响应头
    {
        DWORD hdrSize = 0;
        WinHttpQueryHeaders(hReq, WINHTTP_QUERY_RAW_HEADERS_CRLF,
                            WINHTTP_HEADER_NAME_BY_INDEX,
                            NULL, &hdrSize, WINHTTP_NO_HEADER_INDEX);
        if (GetLastError() == ERROR_INSUFFICIENT_BUFFER && hdrSize > 0) {
            std::vector<wchar_t> buf(hdrSize / sizeof(wchar_t) + 1, 0);
            DWORD sz2 = hdrSize;
            if (WinHttpQueryHeaders(hReq, WINHTTP_QUERY_RAW_HEADERS_CRLF,
                                    WINHTTP_HEADER_NAME_BY_INDEX,
                                    buf.data(), &sz2, WINHTTP_NO_HEADER_INDEX)) {
                std::wstring ws(buf.data());
                int utf8Len = WideCharToMultiByte(CP_UTF8, 0, ws.c_str(),
                                                  (int)ws.size(),
                                                  nullptr, 0, nullptr, nullptr);
                if (utf8Len > 0) {
                    std::string utf8(utf8Len, 0);
                    WideCharToMultiByte(CP_UTF8, 0, ws.c_str(), (int)ws.size(),
                                        &utf8[0], utf8Len, nullptr, nullptr);
                    parseHeaderBlock(utf8, r.headers);
                }
            }
        }
    }

    // 正文
    DWORD avail = 0;
    do {
        avail = 0;
        if (!WinHttpQueryDataAvailable(hReq, &avail)) break;
        if (avail == 0) break;
        std::vector<char> buf(avail);
        DWORD read = 0;
        if (!WinHttpReadData(hReq, buf.data(), avail, &read)) break;
        r.body.append(buf.data(), read);
    } while (avail > 0);

    WinHttpCloseHandle(hReq);
    WinHttpCloseHandle(hConn);
    WinHttpCloseHandle(hSess);

    if (r.error.empty() && r.status == 0) r.error = "no HTTP response";
    return r;
}

} // namespace vox_urllib_detail

// =================================================================
//  POSIX：系统 curl
// =================================================================
#else

#include <unistd.h>
#include <sys/wait.h>

namespace vox_urllib_detail {

inline std::string shellQuote(const std::string& s) {
    std::string r = "'";
    for (char c : s) {
        if (c == '\'') r += "'\\''";
        else           r += c;
    }
    r += "'";
    return r;
}

inline std::string curlExitMessage(int rc) {
    switch (rc) {
        case  1: return "unsupported protocol";
        case  2: return "curl failed to initialize";
        case  3: return "URL malformed";
        case  5: return "could not resolve proxy";
        case  6: return "could not resolve host";
        case  7: return "failed to connect";
        case 22: return "HTTP error returned";
        case 28: return "operation timeout";
        case 35: return "SSL connect error";
        case 47: return "too many redirects";
        case 52: return "empty reply from server";
        case 56: return "failure receiving data";
        case 60: return "SSL certificate problem (try setInsecure(true))";
        default: return "curl error";
    }
}

inline Resp doRequest(const std::string& method, const std::string& url,
                      const std::string& body,
                      const std::map<std::string, std::string>& headers) {
    Resp r;

    // 临时文件：body 和 header
    char tmpBody[] = "/tmp/vox_body_XXXXXX";
    int fdBody = mkstemp(tmpBody);
    if (fdBody < 0) { r.error = "mkstemp body failed"; return r; }
    ::close(fdBody);

    char tmpHdr[] = "/tmp/vox_hdr_XXXXXX";
    int fdHdr = mkstemp(tmpHdr);
    if (fdHdr < 0) {
        unlink(tmpBody);
        r.error = "mkstemp hdr failed";
        return r;
    }
    ::close(fdHdr);

    std::string cmd = "curl -s";
    if (g_followRedirects()) cmd += " -L";
    if (g_insecure())        cmd += " -k";
    cmd += " --compressed";
    cmd += " --connect-timeout " + std::to_string(g_connectTimeout());
    cmd += " --max-time "        + std::to_string(g_readTimeout());

    // ★ 修复：method 也要 shellQuote
    cmd += " -X " + shellQuote(method);

    if (!g_userAgent().empty()) {
        cmd += " -H " + shellQuote("User-Agent: " + g_userAgent());
    }

    // ★ 代理
    if (!g_proxyHost().empty()) {
        int pp = g_proxyPort() > 0 ? g_proxyPort() : 8080;
        cmd += " --proxy " + shellQuote(g_proxyHost() + ":" + std::to_string(pp));
    }

    for (const auto& kv : headers) {
        cmd += " -H " + shellQuote(kv.first + ": " + kv.second);
    }

    if (!body.empty()) {
        cmd += " --data-binary " + shellQuote(body);
    }

    // ★ body / header 写文件，stdout 只剩状态码
    cmd += " -o " + shellQuote(tmpBody);
    cmd += " -D " + shellQuote(tmpHdr);
    cmd += " -w '%{http_code}'";
    cmd += " " + shellQuote(url);

    FILE* fp = popen(cmd.c_str(), "r");
    if (!fp) {
        unlink(tmpBody);
        unlink(tmpHdr);
        r.error = "popen failed";
        return r;
    }

    std::string codeOut;
    char buf[256];
    size_t n;
    while ((n = fread(buf, 1, sizeof(buf), fp)) > 0) {
        codeOut.append(buf, n);
    }
    int rc = pclose(fp);
    if (rc != -1 && WIFEXITED(rc)) rc = WEXITSTATUS(rc);

    // 状态码
    while (!codeOut.empty() && (codeOut.back() == '\n' || codeOut.back() == '\r' ||
                                codeOut.back() == ' '  || codeOut.back() == '\t')) {
        codeOut.pop_back();
    }
    try { r.status = std::stoi(codeOut); }
    catch (...) { r.status = 0; }

    // body
    {
        FILE* bf = fopen(tmpBody, "rb");
        if (bf) {
            while ((n = fread(buf, 1, sizeof(buf), bf)) > 0) r.body.append(buf, n);
            fclose(bf);
        }
    }

    // header（取最后一个响应块，跳过 100-continue / 重定向链）
    {
        FILE* hf = fopen(tmpHdr, "rb");
        if (hf) {
            std::string hdrText;
            while ((n = fread(buf, 1, sizeof(buf), hf)) > 0) hdrText.append(buf, n);
            fclose(hf);

            std::vector<std::string> blocks;
            std::size_t i = 0;
            while (i < hdrText.size()) {
                auto end = hdrText.find("\r\n\r\n", i);
                if (end == std::string::npos) break;
                blocks.push_back(hdrText.substr(i, end - i));
                i = end + 4;
            }
            if (!blocks.empty()) parseHeaderBlock(blocks.back(), r.headers);
            else                 parseHeaderBlock(hdrText, r.headers);
        }
    }
    unlink(tmpBody);
    unlink(tmpHdr);

    if (rc != 0) {
        r.error = "curl: " + curlExitMessage(rc) +
                  " (exit " + std::to_string(rc) + ")";
    } else if (r.status == 0) {
        r.error = "no HTTP response";
    }
    return r;
}

} // namespace vox_urllib_detail

#endif // _WIN32

// =================================================================
//  统一 API（跨平台共用）
// =================================================================

inline int64_t vox_http_get(vox::String url) {
    using namespace vox_urllib_detail;
    Resp* r = new Resp();
    *r = doRequest("GET", url.raw(), "", {});
    return storeResp(r);
}

inline int64_t vox_http_post(vox::String url, vox::String body, vox::String ct) {
    using namespace vox_urllib_detail;
    Resp* r = new Resp();
    *r = doRequest("POST", url.raw(), body.raw(),
                   {{"Content-Type", ct.raw()}});
    return storeResp(r);
}

inline int64_t vox_http_get_with_headers(
        vox::String url,
        vox::Dict<vox::String, vox::String> headers) {
    using namespace vox_urllib_detail;
    std::map<std::string, std::string> h;
    for (auto it = headers._data.begin(); it != headers._data.end(); ++it)
        h[it->first.raw()] = it->second.raw();
    Resp* r = new Resp();
    *r = doRequest("GET", url.raw(), "", h);
    return storeResp(r);
}

inline int64_t vox_http_post_with_headers(
        vox::String url, vox::String body,
        vox::Dict<vox::String, vox::String> headers) {
    using namespace vox_urllib_detail;
    std::map<std::string, std::string> h;
    for (auto it = headers._data.begin(); it != headers._data.end(); ++it)
        h[it->first.raw()] = it->second.raw();
    Resp* r = new Resp();
    *r = doRequest("POST", url.raw(), body.raw(), h);
    return storeResp(r);
}

inline int64_t vox_http_request(
        vox::String method, vox::String url, vox::String body,
        vox::Dict<vox::String, vox::String> headers) {
    using namespace vox_urllib_detail;
    std::map<std::string, std::string> h;
    for (auto it = headers._data.begin(); it != headers._data.end(); ++it)
        h[it->first.raw()] = it->second.raw();
    Resp* r = new Resp();
    *r = doRequest(method.raw(), url.raw(), body.raw(), h);
    return storeResp(r);
}

// ---- 读取器（全部加 getResp 空指针保护） ----
inline int vox_http_status(int64_t h) {
    using namespace vox_urllib_detail;
    Resp* r = getResp(h);
    return r ? r->status : 0;
}
inline vox::String vox_http_body(int64_t h) {
    using namespace vox_urllib_detail;
    Resp* r = getResp(h);
    return r ? vox::String(r->body) : vox::String("");
}
inline vox::String vox_http_error(int64_t h) {
    using namespace vox_urllib_detail;
    Resp* r = getResp(h);
    return r ? vox::String(r->error) : vox::String("");
}

// ★ 新增：body 原始字节（二进制安全）
inline vox::List<int> vox_http_body_bytes(int64_t h) {
    using namespace vox_urllib_detail;
    vox::List<int> out;
    Resp* r = getResp(h);
    if (!r) return out;
    out._data.reserve(r->body.size());
    for (unsigned char c : r->body) out._data.push_back((int)c);
    return out;
}

inline vox::String vox_http_header(int64_t h, vox::String name) {
    using namespace vox_urllib_detail;
    Resp* r = getResp(h);
    if (!r) return vox::String("");
    std::string lname = name.raw();
    for (char& c : lname) c = (char)std::tolower((unsigned char)c);
    auto it = r->headers.find(lname);
    if (it == r->headers.end()) return vox::String("");
    return vox::String(it->second);
}

inline vox::Dict<vox::String, vox::String> vox_http_all_headers(int64_t h) {
    using namespace vox_urllib_detail;
    vox::Dict<vox::String, vox::String> out;
    Resp* r = getResp(h);
    if (!r) return out;
    for (const auto& kv : r->headers)
        out.add(vox::String(kv.first), vox::String(kv.second));
    return out;
}

inline void vox_http_destroy(int64_t h) {
    using namespace vox_urllib_detail;
    std::lock_guard<std::mutex> lk(respMutex());
    if (h < 1 || h > (int64_t)respTable().size()) return;
    delete respTable()[(size_t)(h - 1)];
    respTable()[(size_t)(h - 1)] = nullptr;
}

// ---- 全局配置 ----
inline void vox_http_set_timeout(int connectSec, int readSec) {
    using namespace vox_urllib_detail;
    if (connectSec < 0) connectSec = 0;
    if (readSec    < 0) readSec    = 0;
    g_connectTimeout() = connectSec;
    g_readTimeout()    = readSec;
}
inline void vox_http_set_insecure(bool v) {
    using namespace vox_urllib_detail;
    g_insecure() = v;
}
inline void vox_http_set_follow_redirects(bool v) {
    using namespace vox_urllib_detail;
    g_followRedirects() = v;
}
inline void vox_http_set_user_agent(vox::String ua) {
    using namespace vox_urllib_detail;
    g_userAgent() = ua.raw();
}
inline void vox_http_set_proxy(vox::String host, int port) {
    using namespace vox_urllib_detail;
    g_proxyHost() = host.raw();
    g_proxyPort() = port;
}

// ---- URL 工具 ----
inline vox::String vox_url_encode(vox::String s) {
    using namespace vox_urllib_detail;
    return vox::String(urlEncode(s.raw()));
}
inline vox::String vox_url_decode(vox::String s) {
    using namespace vox_urllib_detail;
    return vox::String(urlDecode(s.raw()));
}
inline vox::String vox_url_build_query(
        vox::Dict<vox::String, vox::String> params) {
    using namespace vox_urllib_detail;
    std::string result;
    for (auto it = params._data.begin(); it != params._data.end(); ++it) {
        if (!result.empty()) result += '&';
        result += urlEncode(it->first.raw());
        result += '=';
        result += urlEncode(it->second.raw());
    }
    return vox::String(result);
}

#endif // VOX_URLLIB_FOR_H