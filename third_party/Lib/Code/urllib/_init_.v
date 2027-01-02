/-
`urllib` – a small synchronous HTTP client.
On Windows it uses WinHTTP; on Unix it shells out to the system `curl`.
Every call hands you a `Response`, so checking the result is always the same.

Usage:
```vox
using Code;
using Code.urllib;

urllib.Response r = urllib.get("https://example.com");
if (r.isOk()) { Debug.log(r.body); }
else          { Debug.log("status=", r.status, " error=", r.error); }
```

Global settings:
```vox
urllib.setTimeout(5, 30);
urllib.setInsecure(true);
urllib.setUserAgent("MyApp/1.0");
urllib.followRedirects(true);
urllib.setProxy("127.0.0.1", 7890);
```

`urllib`——轻量同步 HTTP 客户端。
Windows 上使用 WinHTTP，Unix 上调用系统 `curl`。
每个请求都返回 `Response`，检查结果的方式始终一致。

用法：用 `urllib.get(url)` 或 `post` 发起请求，得到 `Response`；
用 `isOk()` 判断是否成功，再读取 `body` 和 `headers`。

全局配置：`setTimeout`、`setInsecure`、`setUserAgent`、`followRedirects`、`setProxy`。
-/

using Code;
using urllibFor;

extern {
    // ---- 底层请求 ----
    int64 vox_http_get(string url);
    int64 vox_http_post(string url, string body, string contentType);
    int64 vox_http_get_with_headers(string url,
    Dict<string, string> headers);
    int64 vox_http_post_with_headers(string url, string body,
    Dict<string, string> headers);
    int64 vox_http_request(string method, string url, string body,
    Dict<string, string> headers);

    // ---- 读取响应 ----
    int vox_http_status(int64 h);
    string vox_http_body(int64 h);
    string vox_http_error(int64 h);
    List<int> vox_http_body_bytes(int64 h); // ★
    string vox_http_header(int64 h, string name);
    Dict<string, string> vox_http_all_headers(int64 h);
    void vox_http_destroy(int64 h);

    // ---- 全局配置 ----
    void vox_http_set_timeout(int connectSec, int readSec);
    void vox_http_set_insecure(bool insecure);
    void vox_http_set_follow_redirects(bool v); // ★
    void vox_http_set_user_agent(string ua); // ★
    void vox_http_set_proxy(string host, int port); // ★

    // ---- URL 工具 ----
    string vox_url_encode(string s);
    string vox_url_decode(string s); // ★
    string vox_url_build_query(Dict<string, string> params);
    }

    // =================================================================
    // URL 工具
    // =================================================================

    int _hexVal(char c) {
    if (c >= '0' && c <= '9') { return int(c) - 48; }
    if (c >= 'a' && c <= 'f') { return int(c) - 87; }
    if (c >= 'A' && c <= 'F') { return int(c) - 55; }
    return -1;
}

/-
Percent-encodes text so it can travel safely inside a URL.

Args:
 - s (string): raw text to encode

Returns:
 - string: the URL-encoded text

对文本做百分号编码，让它能安全地放进 URL。

参数：
 - s (string)：要编码的原始文本

返回：
 - string：URL 编码后的文本
-/
string urlEncode(string s) { return vox_url_encode(s); }
/-
Decodes percent-encoded text back to normal text.

Args:
 - s (string): the URL-encoded text

Returns:
 - string: the decoded text

把百分号编码的文本还原成普通文本。

参数：
 - s (string)：URL 编码的文本

返回：
 - string：解码后的文本
-/
string urlDecode(string s) { return vox_url_decode(s); }

/-
Base64-encodes a string, handy for auth headers and inline data.

Args:
 - s (string): the text to encode

Returns:
 - string: the Base64 text

把字符串做 Base64 编码，认证头和内联数据都用得上。

参数：
 - s (string)：要编码的文本

返回：
 - string：Base64 文本
-/
string base64Encode(string s) {
    string chars = "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789+/";
    int n = s.byteSize();
    string out = "";
    int i = 0;
    while (i + 2 < n) {
        int a = s.byteAt(i);
        int b = s.byteAt(i + 1);
        int c = s.byteAt(i + 2);
        out += chars.charAt((a >> 2) & 0x3F);
        out += chars.charAt(((a & 0x03) << 4) | ((b >> 4) & 0x0F));
        out += chars.charAt(((b & 0x0F) << 2) | ((c >> 6) & 0x03));
        out += chars.charAt(c & 0x3F);
        i += 3;
    }
    int rest = n - i;
    if (rest == 1) {
        int a = s.byteAt(i);
        out += chars.charAt((a >> 2) & 0x3F);
        out += chars.charAt((a & 0x03) << 4);
        out += "==";
    } else if (rest == 2) {
        int a = s.byteAt(i);
        int b = s.byteAt(i + 1);
        out += chars.charAt((a >> 2) & 0x3F);
        out += chars.charAt(((a & 0x03) << 4) | ((b >> 4) & 0x0F));
        out += chars.charAt((b & 0x0F) << 2);
        out += "=";
    }
    return out;
}

/-
Turns a list of bytes into a lowercase hex string.

Args:
 - bytes (List<int>): byte values to convert

Returns:
 - string: something like "48656c6c6f"

把字节列表变成小写十六进制字符串。

参数：
 - bytes (List<int>)：要转换的字节

返回：
 - string：类似 "48656c6c6f" 的结果
-/
string hexOf(List<int> bytes) {
    string hex = "0123456789abcdef";
    string out = "";
    foreach (int b; b in bytes) {
        out += hex.charAt((b >> 4) & 0x0F);
        out += hex.charAt(b & 0x0F);
    }
    return out;
}

/-
The pieces of a URL after parsing: scheme, user info, host, port, path, query
and fragment, all stored as plain public fields.

解析后的 URL 各部分：协议、用户信息、主机、端口、路径、查询串和片段，
都是普通的公开字段。
-/
class ParsedUrl {
    public string scheme = "";
    public string userinfo = "";
    public string host = "";
    public int port = 0;
    public string path = "";
    public string query = "";
    public string fragment = "";
}

/-
Splits a URL into a `ParsedUrl` and fills in port 80 or 443 when the URL does not say.

Args:
 - url (string): the URL to inspect

Returns:
 - ParsedUrl: the parsed pieces

把 URL 拆成 `ParsedUrl`，URL 没写端口时按 80/443 补上。

参数：
 - url (string)：要解析的 URL

返回：
 - ParsedUrl：解析出来的各部分
-/
ParsedUrl parseUrl(string url) {
    ParsedUrl pu;
    string s = url;

    int sp = s.find("://");
    if (sp >= 0) {
        pu.scheme = s.substr(0, sp).toLower();
    s = s.substr(sp + 3);
    } else {
        pu.scheme = "http";
    }

    int fp = s.find("#");
    if (fp >= 0) {
        pu.fragment = s.substr(fp + 1);
        s = s.substr(0, fp);
    }

    string authority = "";
    int pp = s.find("/");
    if (pp < 0) {
        authority = s;
        pu.path = "/";
    } else {
        authority = s.substr(0, pp);
        pu.path = s.substr(pp);
    }

    int qp = pu.path.find("?");
    if (qp >= 0) {
        pu.query = pu.path.substr(qp + 1);
        pu.path = pu.path.substr(0, qp);
    }

    int ap = authority.find("@");
    if (ap >= 0) {
        pu.userinfo = authority.substr(0, ap);
        authority = authority.substr(ap + 1);
    }

    if (authority.size() > 0 && authority[0] == '[') {
        int rb = authority.find("]");
        if (rb > 0) {
            pu.host = authority.substr(1, rb - 1);
            if (rb + 1 < authority.size() && authority[rb + 1] == ':') {
                pu.port = int(authority.substr(rb + 2).toInt64());
            } else {
                pu.port = (pu.scheme == "https") ? 443 : 80;
            }
        }
    } else {
        int cp = authority.lastIndexOf(":");
        if (cp >= 0) {
            pu.host = authority.substr(0, cp);
            pu.port = int(authority.substr(cp + 1).toInt64());
        } else {
            pu.host = authority;
            pu.port = (pu.scheme == "https") ? 443 : 80;
        }
    }
    return pu;
}

/-
Turns a query string like `a=1&b=2` into a dictionary, decoding both sides.

Args:
 - query (string): the raw query text, without the leading "?"

Returns:
 - Dict<string, string>: one entry per parameter

把 `a=1&b=2` 这样的查询串变成字典，键和值都会解码。

参数：
 - query (string)：原始查询串，不带开头的 "?"

返回：
 - Dict<string, string>：每个参数一项
-/
Dict<string, string> parseQuery(string query) {
    Dict<string, string> d = {};
    foreach (string pair; pair in query.split("&")) {
        if (pair.size() == 0) { continue; }
        int eq = pair.indexOf("=");
        if (eq < 0) {
            d.add(urlDecode(pair), "");
        } else {
            d.add(urlDecode(pair.substr(0, eq)),
            urlDecode(pair.substr(eq + 1)));
        }
    }
    return d;
}

// =================================================================
// 认证辅助
// =================================================================

/-
Builds a "Basic ..." Authorization value from a user name and password.

Args:
 - user (string): the user name
 - pass (string): the password

Returns:
 - string: the header value, ready for "Authorization"

用用户名和密码生成 "Basic ..." 形式的 Authorization 头内容。

参数：
 - user (string)：用户名
 - pass (string)：密码

返回：
 - string：可直接放进 "Authorization" 的头内容
-/
string basicAuth(string user, string pass) {
    return "Basic " + base64Encode(user + ":" + pass);
}

/-
Builds a "Bearer ..." Authorization value from a token.

Args:
 - token (string): the access token

Returns:
 - string: the header value, ready for "Authorization"

用令牌生成 "Bearer ..." 形式的 Authorization 头内容。

参数：
 - token (string)：访问令牌

返回：
 - string：可直接放进 "Authorization" 的头内容
-/
string bearerAuth(string token) {
    return "Bearer " + token;
}

// =================================================================
// Response
// =================================================================

/-
What every HTTP call returns: status code, body text, error text and headers.
`isOk()` is the quick way to ask whether the request worked.

每个 HTTP 请求返回的东西：状态码、文本 body、错误信息和响应头。
想快速判断请求是否成功，用 `isOk()` 就好。
-/
class Response {
    private int64 _handle = 0;
    private bool _bytesLoaded = false;
    private List<int> _bytesCache = [];

    public int status = 0;
    public string body = "";
    public string error = "";
    public bool valid = false;
    public Dict<string, string> headers = {};

    /-
    Creates an empty response, useful as a placeholder when no request was made.

    创建一个空响应，请求没有发出时可以用它占位。
    -/
    public void _init_() {}

    /-
    Wraps a raw HTTP handle and copies out its status, body, error and headers.

    Args:
     - h (int64): the native handle; 0 means "no request"

    包装一个底层 HTTP 句柄，顺手把状态码、body、错误和响应头读出来。

    参数：
     - h (int64)：底层句柄；0 表示没有请求
    -/
    public void _init_(int64 h) {
        if (h == 0) { return; }
        self._handle = h;
        self.valid   = true;
        self.status  = vox_http_status(h);
        self.body    = vox_http_body(h);
        self.error   = vox_http_error(h);
        self.headers = vox_http_all_headers(h);
    }

    /-
    Releases the underlying HTTP handle. Call it when you are done with the response.

    释放底层的 HTTP 句柄；用完响应后可以主动调用。
    -/
    public void del() {
        if (self._handle != 0) {
            vox_http_destroy(self._handle);
            self._handle = 0;
        }
    }

    // ★ 二进制安全的 body 访问
    /-
    Returns the response body as raw bytes, cached after the first read.

    Returns:
     - List<int>: the body bytes

    以原始字节返回响应 body，第一次读取后会缓存。

    返回：
     - List<int>：body 的字节内容
    -/
    public List<int> bodyBytes() {
        if (self._bytesLoaded) { return self._bytesCache; }
        if (self._handle == 0) { return List<int>(); }
        self._bytesCache = vox_http_body_bytes(self._handle);
        self._bytesLoaded = true;
        return self._bytesCache;
    }

    // 2xx 才算成功
    /-
    Tells whether the request succeeded — a valid 2xx response.

    Returns:
     - bool: true for status 200-299 on a valid response

    判断请求是否成功——有效的 2xx 响应。

    返回：
     - bool：响应有效且状态码在 200-299 之间时为 true
    -/
    public bool isOk() {
        return self.valid && self.status >= 200 && self.status < 300;
    }

    // 任意一层失败
    /-
    Tells whether anything went wrong: invalid handle, error text, or status 0.

    Returns:
     - bool: true when the response should be treated as a failure

    判断是否有任何地方出错：句柄无效、有错误文本，或者状态码为 0。

    返回：
     - bool：应该当作失败时为 true
    -/
    public bool hasError() {
        if (!self.valid) { return true; }
        if (self.error != "") { return true; }
        if (self.status == 0) { return true; }
        return false;
    }

    // 大小写不敏感地查单个响应头
    /-
    Looks up one response header, ignoring letter case.

    Args:
     - name (string): header name, such as "Content-Type"

    Returns:
     - string: the header value, or "" when it is absent

    按名字查一个响应头，不区分大小写。

    参数：
     - name (string)：响应头名字，例如 "Content-Type"

    返回：
     - string：头的值；没有这个头时返回 ""
    -/
    public string header(string name) {
        string key = "";
        int i = 0;
        while (i < name.size()) {
            char c = name[i];
            if (c >= 'A' && c <= 'Z') {
                key = key + string(char(int(c) + 32));
            } else {
                key = key + string(c);
            }
            i = i + 1;
        }
        if (self.headers.contains(key)) {
            return self.headers[key];
        }
        return "";
    }

    /-
    Returns the Content-Type header, or "" when it is missing.

    Returns:
     - string: the content type

    返回 Content-Type 响应头，没有时返回空字符串。

    返回：
     - string：内容类型
    -/
    public string contentType() { return self.header("Content-Type"); }
    /-
    Returns the Location header, handy after a redirect.

    Returns:
     - string: the redirect target, or ""

    返回 Location 响应头，重定向之后很好用。

    返回：
     - string：重定向目标，没有时为空字符串
    -/
    public string location() { return self.header("Location"); }

    /-
    Prints as a short summary such as "<Response: 200, 1234 bytes>".

    打印时输出简短摘要，例如 "<Response: 200, 1234 bytes>"。
    -/
    public string _string_() {
        if (!self.valid) { return "<Response: invalid>"; }
        return "<Response: " + (string)self.status + ", " +
        (string)self.body.size() + " bytes>";
    }
}

private int _multipartFormSeq = 0;

/-
Builds a multipart/form-data request body with text fields and binary files.
Construct one, call addField / addFile, then pass it to postMultipart or
postMultipartWith. The default boundary is unique per form in this process;
pass an explicit boundary if your payload may contain it.
构造 multipart/form-data 请求体，可添加文本字段和二进制文件；把它交给
postMultipart 或 postMultipartWith。默认 boundary 在同一进程内递增，若载荷可能
包含它可手动指定 boundary。
-/
class MultipartForm {
    private string _boundary;
    private string _body;
    private int _partCount;

    public void _init_() {
        _multipartFormSeq = _multipartFormSeq + 1;
        self._boundary = "----VoxFormBoundary" + string(_multipartFormSeq);
        self._body = "";
        self._partCount = 0;
    }

    public void _init_(string boundary) {
        if (boundary.size() == 0 || boundary.find("\r") >= 0 || boundary.find("\n") >= 0) {
            raise ValueException("urllib: multipart boundary must be non-empty and single-line");
        }
        self._boundary = boundary;
        self._body = "";
        self._partCount = 0;
    }

    private string _quoteParam(string s) {
        string r = "";
        int i = 0;
        while (i < s.byteSize()) {
            char c = (char)s.byteAt(i);
            if (c == '\r' || c == '\n') {
                raise ValueException("urllib: multipart parameter contains a newline");
            }
            if (c == '"' || c == '\\') { r = r + "\\"; }
            r = r + string(c);
            i = i + 1;
        }
        return r;
    }

    private void _appendPartHeader(string disposition) {
        self._body = self._body + "--" + self._boundary + "\r\n"
                   + disposition + "\r\n";
        self._partCount = self._partCount + 1;
    }

    /-
    Add a plain text form field.
    添加一个普通文本表单字段。
    -/
    public void addField(string name, string value) {
        if (name.size() == 0) { raise ValueException("urllib: multipart field name is empty"); }
        self._appendPartHeader("Content-Disposition: form-data; name=\"" + self._quoteParam(name) + "\"");
        self._body = self._body + "\r\n" + value + "\r\n";
    }

    /-
    Add a file field from raw bytes.
    从字节列表添加一个文件字段。
    参数：
     - name (string)：表单字段名
     - fileName (string)：发送给服务器的文件名
     - data (List<int>)：文件字节
     - contentType (string)：MIME 类型，默认 application/octet-stream
    -/
    public void addFile(string name, string fileName, List<int> data,
                        string contentType="application/octet-stream") {
        if (name.size() == 0) { raise ValueException("urllib: multipart file field name is empty"); }
        if (contentType.find("\r") >= 0 || contentType.find("\n") >= 0) {
            raise ValueException("urllib: multipart content type contains a newline");
        }
        self._appendPartHeader("Content-Disposition: form-data; name=\""
            + self._quoteParam(name) + "\"; filename=\"" + self._quoteParam(fileName) + "\"\r\nContent-Type: " + contentType);
        string bytes = "";
        foreach (int b; b in data) {
            bytes = bytes + string(char(b & 0xFF));
        }
        self._body = self._body + "\r\n" + bytes + "\r\n";
    }

    /-
    The complete multipart body including the closing boundary.
    返回包含结束 boundary 的完整 multipart body。
    -/
    public string body() {
        return self._body + "--" + self._boundary + "--\r\n";
    }

    /-
    The Content-Type header value including the boundary parameter.
    返回包含 boundary 的 Content-Type 值。
    -/
    public string contentType() {
        return "multipart/form-data; boundary=" + self._boundary;
    }

    public string boundary() { return self._boundary; }
    public int partCount() { return self._partCount; }
}

// =================================================================
// 全局配置
// =================================================================

/-
Sets how long to wait when connecting and when reading, in seconds.

Args:
 - connectSec (int): connection timeout in seconds
 - readSec (int): read timeout in seconds

设置连接和读取的超时时间（秒）。

参数：
 - connectSec (int)：连接超时秒数
 - readSec (int)：读取超时秒数
-/
void setTimeout(int connectSec, int readSec) {
    vox_http_set_timeout(connectSec, readSec);
}
/-
Turns certificate checking off. Handy for self-signed test servers, not for production.

Args:
 - insecure (bool): true to skip certificate checks

关闭证书校验。自签名测试服务器很方便，正式环境不要这么用。

参数：
 - insecure (bool)：true 表示跳过证书校验
-/
void setInsecure(bool insecure) {
    vox_http_set_insecure(insecure);
}
/-
Chooses whether 3xx redirects are followed automatically.

Args:
 - on (bool): true to follow redirects

设置是否自动跟随 3xx 重定向。

参数：
 - on (bool)：true 表示自动跟随
-/
void followRedirects(bool on) {
    vox_http_set_follow_redirects(on);
}
/-
Sets the User-Agent header sent with every request.

Args:
 - ua (string): the user agent text

设置每个请求都会带的 User-Agent 头。

参数：
 - ua (string)：User-Agent 文本
-/
void setUserAgent(string ua) {
    vox_http_set_user_agent(ua);
}
/-
Routes requests through an HTTP proxy.

Args:
 - host (string): the proxy host
 - port (int): the proxy port

让请求走指定的 HTTP 代理。

参数：
 - host (string)：代理主机
 - port (int)：代理端口
-/
void setProxy(string host, int port) {
    vox_http_set_proxy(host, port);
}
/-
Removes the proxy setting.

清除代理设置。
-/
void clearProxy() {
    vox_http_set_proxy("", 0);
}

// =================================================================
// GET
// =================================================================

/-
Sends a GET request and returns the response.

Args:
 - url (string): the address to fetch

Returns:
 - Response: status, body and headers

发一个 GET 请求并返回响应。

参数：
 - url (string)：要访问的地址

返回：
 - Response：状态、body 和响应头
-/
Response get(string url) {
    return new Response(vox_http_get(url));
}

/-
Sends a GET request with extra headers.

Args:
 - url (string): the address to fetch
 - headers (Dict<string, string>): extra request headers

Returns:
 - Response: the server's answer

发送带额外请求头的 GET 请求。

参数：
 - url (string)：要访问的地址
 - headers (Dict<string, string>)：额外的请求头

返回：
 - Response：服务器的响应
-/
Response getWith(string url, Dict<string, string> headers) {
    return new Response(vox_http_get_with_headers(url, headers));
}

/-
Sends a GET request after turning `params` into a query string.

Args:
 - url (string): the base address
 - params (Dict<string, string>): query parameters to append

Returns:
 - Response: the server's answer

把 `params` 变成查询串后发 GET 请求。

参数：
 - url (string)：基础地址
 - params (Dict<string, string>)：要附加的查询参数

返回：
 - Response：服务器的响应
-/
Response get(string url, Dict<string, string> params) {
    string q = vox_url_build_query(params);
    if (q.size() > 0) { q = "?" + q; }
    return get(url + q);
}

/-
Sends a GET request with repeated query parameters, keeping their order.

Args:
 - url (string): the base address
 - params (FinalList<FinalList<string>>): [name, value] pairs, in order

Returns:
 - Response: the server's answer

发送带重复查询参数的 GET 请求，参数顺序会保留。

参数：
 - url (string)：基础地址
 - params (FinalList<FinalList<string>>)：按顺序排列的 [名字, 值]

返回：
 - Response：服务器的响应
-/
Response get(string url, FinalList<FinalList<string>> params) {
    string q = "";
    int i = 0;
    while (i < params.size()) {
    if (q.size() > 0) { q = q + "&"; }
        q = q + vox_url_encode(params[i][0]);
        q = q + "=";
        q = q + vox_url_encode(params[i][1]);
        i = i + 1;
    }
    if (q.size() > 0) { q = "?" + q; }
    return get(url + q);
}

// =================================================================
// POST
// =================================================================

/-
Sends a POST request with a text body.

Args:
 - url (string): the address to post to
 - body (string): the request body
 - contentType (string): the body's content type

Returns:
 - Response: the server's answer

发送带文本 body 的 POST 请求。

参数：
 - url (string)：要提交的地址
 - body (string)：请求 body
 - contentType (string)：body 的内容类型

返回：
 - Response：服务器的响应
-/
Response post(string url, string body,
    string contentType="application/x-www-form-urlencoded") {
    return new Response(vox_http_post(url, body, contentType));
}

/-
Sends a POST request with a JSON body.

Args:
 - url (string): the address to post to
 - jsonBody (string): the JSON text

Returns:
 - Response: the server's answer

发送带 JSON body 的 POST 请求。

参数：
 - url (string)：要提交的地址
 - jsonBody (string)：JSON 文本

返回：
 - Response：服务器的响应
-/
Response postJson(string url, string jsonBody) {
    return post(url, jsonBody, "application/json");
}

/-
Sends a POST request with a text body and extra headers.

Args:
 - url (string): the address to post to
 - body (string): the request body
 - headers (Dict<string, string>): extra request headers

Returns:
 - Response: the server's answer

发送带文本 body 和额外请求头的 POST 请求。

参数：
 - url (string)：要提交的地址
 - body (string)：请求 body
 - headers (Dict<string, string>)：额外的请求头

返回：
 - Response：服务器的响应
-/
Response postWith(string url, string body, Dict<string, string> headers) {
    return new Response(vox_http_post_with_headers(url, body, headers));
}

/-
Send a multipart/form-data POST using a MultipartForm.
用 MultipartForm 发送 multipart/form-data POST。
-/
Response postMultipart(string url, MultipartForm form) {
    Dict<string, string> h = {};
    h.add("Content-Type", form.contentType());
    return postWith(url, form.body(), h);
}

/-
Send a multipart/form-data POST with extra headers.
用 MultipartForm 发送 multipart/form-data POST，并可附加其他请求头。
-/
Response postMultipartWith(string url, MultipartForm form, Dict<string, string> headers) {
    Dict<string, string> h = {};
    foreach (string k; k in headers) {
        h.add(k, headers[k]);
    }
    h.add("Content-Type", form.contentType());
    return postWith(url, form.body(), h);
}

// =================================================================
// PUT / PATCH / DELETE / HEAD / 通用
// =================================================================

/-
Sends a request with any HTTP method and returns the response.

Args:
 - method (string): the method name, such as "PUT"
 - url (string): the address to call
 - body (string): the request body
 - headers (Dict<string, string>): extra request headers

Returns:
 - Response: the server's answer

发送任意 HTTP 方法的请求并返回响应。

参数：
 - method (string)：方法名，例如 "PUT"
 - url (string)：要访问的地址
 - body (string)：请求 body
 - headers (Dict<string, string>)：额外的请求头

返回：
 - Response：服务器的响应
-/
Response request(string method, string url, string body,
    Dict<string, string> headers) {
    return new Response(vox_http_request(method, url, body, headers));
}

/-
Sends a PUT request with a text body.

Args:
 - url (string): the address to call
 - body (string): the request body
 - contentType (string): the body's content type

Returns:
 - Response: the server's answer

发送带文本 body 的 PUT 请求。

参数：
 - url (string)：要访问的地址
 - body (string)：请求 body
 - contentType (string)：body 的内容类型

返回：
 - Response：服务器的响应
-/
Response put(string url, string body,
string contentType="application/json") {
    Dict<string, string> h = {};
    h.add("Content-Type", contentType);
    return request("PUT", url, body, h);
}

/-
Sends a PATCH request with a text body.

Args:
 - url (string): the address to call
 - body (string): the request body
 - contentType (string): the body's content type

Returns:
 - Response: the server's answer

发送带文本 body 的 PATCH 请求。

参数：
 - url (string)：要访问的地址
 - body (string)：请求 body
 - contentType (string)：body 的内容类型

返回：
 - Response：服务器的响应
-/
Response patch(string url, string body,
    string contentType="application/json") {
    Dict<string, string> h = {};
    h.add("Content-Type", contentType);
    return request("PATCH", url, body, h);
}

/-
Sends a DELETE request for `url`.

Args:
 - url (string): the address to call

Returns:
 - Response: the server's answer

对 `url` 发送 DELETE 请求。

参数：
 - url (string)：要访问的地址

返回：
 - Response：服务器的响应
-/
Response del(string url) {
    Dict<string, string> h = {};
    return request("DELETE", url, "", h);
}

/-
Sends a HEAD request for `url`.

Args:
 - url (string): the address to call

Returns:
 - Response: the server's answer, with headers but no body

对 `url` 发送 HEAD 请求。

参数：
 - url (string)：要访问的地址

返回：
 - Response：服务器的响应，有响应头但没有 body
-/
Response head(string url) {
    Dict<string, string> h = {};
    return request("HEAD", url, "", h);
}