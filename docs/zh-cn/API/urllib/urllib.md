# HTTP 客户端（urllib/_init_.v）

`Code.urllib` 是一个同步 HTTP 客户端：Windows 上走系统自带的 WinHTTP，类 Unix 上调用系统的 `curl`。每个请求都返回统一的 `Response`（状态码、body、错误信息和响应头），另外还带 URL 编码、Base64、URL 解析、查询串解析和 Basic/Bearer 认证等小工具。

```vox
using Code;
using Code.urllib;
```

## 1. 最小示例

```vox
using Code;
using Code.urllib;

urllib.ParsedUrl u = urllib.parseUrl("https://api.example.com/v1/items?page=2");
Debug.log("host:", u.host);
Debug.log("query:", u.query);

urllib.Response r = urllib.get("https://example.com");
if (r.isOk()) {
    Debug.log("status:", string(r.status));
    Debug.log("content-type:", r.contentType());
} else {
    Debug.log("failed:", r.error);
}
r.del();
```

## 2. `urllib.Response`

所有请求函数都返回 `Response`。平时不需要自己创建它（`new Response()` 会得到一个空响应，带底层句柄的构造由请求函数内部使用）：

| 字段 | 类型 | 说明 |
|---|---|---|
| `status` | `int` | HTTP 状态码；请求根本没发出去时为 `0` |
| `body` | `string` | 响应 body（文本） |
| `error` | `string` | 错误信息；成功时为空串 |
| `valid` | `bool` | 是否成功拿到底层句柄 |
| `headers` | `Dict<string, string>` | 全部响应头 |

| 方法 | 返回 | 说明 |
|---|---|---|
| `isOk()` | `bool` | 响应有效且状态码在 200–299 |
| `hasError()` | `bool` | 句柄无效、`error` 非空或状态码为 0 |
| `header(string name)` | `string` | 按名字查响应头，不区分大小写；没有时返回 `""` |
| `contentType()` | `string` | `Content-Type` 响应头 |
| `location()` | `string` | `Location` 响应头（重定向后常用） |
| `bodyBytes()` | `List<int>` | 二进制 body，第一次读取后缓存 |
| `del()` | `void` | 释放底层句柄 |
| `_string_()` | `string` | 打印为 `<Response: 200, 1234 bytes>` 这类摘要 |

```vox
urllib.Response r = urllib.get("https://example.com/logo.png");
if (r.isOk()) {
    List<int> png = r.bodyBytes();
    Debug.log("bytes:", string(png.size()));
}
r.del();
```

`bodyBytes()` 适合图片、压缩包等非文本响应；文本响应直接用 `body` 即可。`del()` 用于释放底层资源，循环里发大量请求时建议每次用完就调用。

## 3. 发起请求

| 函数 | 说明 |
|---|---|
| `get(string url)` | GET 请求 |
| `get(string url, Dict<string, string> params)` | 把 `params` 编码成查询串后 GET |
| `get(string url, FinalList<FinalList<string>> params)` | 按顺序拼接 `[名字, 值]` 对，允许重复参数 |
| `getWith(string url, Dict<string, string> headers)` | 带自定义请求头的 GET |
| `post(string url, string body, string contentType = "application/x-www-form-urlencoded")` | 文本 POST |
| `postJson(string url, string jsonBody)` | `Content-Type: application/json` 的 POST |
| `postWith(string url, string body, Dict<string, string> headers)` | 带自定义请求头的 POST |
| `postMultipart(string url, MultipartForm form)` | multipart/form-data POST（文本字段 + 二进制文件） |
| `postMultipartWith(string url, MultipartForm form, Dict<string, string> headers)` | 带额外请求头的 multipart POST |
| `request(string method, string url, string body, Dict<string, string> headers)` | 任意方法 |
| `put(string url, string body, string contentType = "application/json")` | PUT |
| `patch(string url, string body, string contentType = "application/json")` | PATCH |
| `del(string url)` | DELETE |
| `head(string url)` | HEAD（有响应头，没有 body） |

```vox
Dict<string, string> q = {};
q.add("q", "vox lang");
q.add("page", "2");
urllib.Response r = urllib.get("https://api.example.com/search", q);

urllib.Response created = urllib.postJson(
    "https://api.example.com/items",
    "{\"name\":\"vox\"}"
);
```

默认请求头之外的头部通过 `getWith` / `postWith` / `request` 传入：

```vox
Dict<string, string> h = {};
h.add("Authorization", urllib.bearerAuth("my-token"));
h.add("Accept", "application/json");
urllib.Response r = urllib.getWith("https://api.example.com/me", h);
```

### 3.1 multipart/form-data 文件上传

```vox
urllib.MultipartForm form = new urllib.MultipartForm();
form.addField("name", "alice");
form.addFile("avatar", "avatar.png", pngBytes, "image/png");

Dict<string, string> headers = {};
headers.add("Authorization", urllib.bearerAuth("my-token"));
urllib.Response r = urllib.postMultipartWith("https://example.com/upload", form, headers);
if (r.isOk()) { Debug.log(r.body); }
r.del();
```

| 成员 / 函数 | 说明 |
|---|---|
| `new urllib.MultipartForm()` | 创建表单，自动生成进程内唯一的 boundary |
| `new urllib.MultipartForm(string boundary)` | 使用自定义 boundary（不能为空或含换行） |
| `form.addField(string name, string value)` | 添加文本字段 |
| `form.addFile(string name, string fileName, List<int> data, string contentType="application/octet-stream")` | 添加二进制文件字段 |
| `form.body()` | 完整 multipart body（含结束 boundary） |
| `form.contentType()` | 含 boundary 的 `Content-Type` 头值 |
| `form.boundary()` / `form.partCount()` | 读取 boundary / 字段数量 |
| `postMultipart(url, form)` | 发送 multipart POST |
| `postMultipartWith(url, form, headers)` | 发送 multipart POST 并附加额外请求头 |

- `addFile` 接收原始字节列表，通常写 `file.readBytes()`；文件名单独传入。
- 字段名/文件名中的双引号和反斜杠会自动转义；含换行的字段名、文件名或 content type 会抛 `ValueException`。
- 上传会把表单 body 完整放在内存中，大文件请自行评估内存占用。
- 只支持普通同步 POST；没有流式上传或进度回调。

## 4. URL 与编码工具

| 函数 | 返回 | 说明 |
|---|---|---|
| `urlEncode(string s)` | `string` | 百分号编码 |
| `urlDecode(string s)` | `string` | 百分号解码；`+` 会还原成空格 |
| `base64Encode(string s)` | `string` | Base64 编码（标准字母表，带 `=` 填充） |
| `hexOf(List<int> bytes)` | `string` | 字节列表转小写十六进制 |
| `parseUrl(string url)` | `ParsedUrl` | 拆出协议、用户信息、主机、端口、路径、查询和片段 |
| `parseQuery(string query)` | `Dict<string, string>` | 解析 `a=1&b=2`，键值都会解码 |
| `basicAuth(string user, string pass)` | `string` | 生成 `Basic ...` 头内容 |
| `bearerAuth(string token)` | `string` | 生成 `Bearer ...` 头内容 |

`ParsedUrl` 的字段都是公开的：

| 字段 | 类型 | 说明 |
|---|---|---|
| `scheme` | `string` | 协议，统一转小写；没写时默认 `http` |
| `userinfo` | `string` | `@` 前面的用户信息 |
| `host` | `string` | 主机名；IPv6 会去掉方括号 |
| `port` | `int` | 端口；没写时按协议补 80 / 443 |
| `path` | `string` | 路径；没写时默认 `/` |
| `query` | `string` | `?` 后面的查询串，不含 `?` |
| `fragment` | `string` | `#` 后面的片段 |

```vox
urllib.ParsedUrl u = urllib.parseUrl("https://user@example.com:8443/a?x=1#top");
// u.scheme = "https", u.host = "example.com", u.port = 8443

Dict<string, string> q = urllib.parseQuery("name=vox%20lang&page=2");
Debug.log(q.get("name", ""));       // vox lang
Debug.log(urllib.basicAuth("user", "pass"));
```

## 5. 全局配置

| 函数 | 说明 |
|---|---|
| `setTimeout(int connectSec, int readSec)` | 连接超时和读取超时，单位**秒** |
| `setInsecure(bool insecure)` | `true` 时跳过 HTTPS 证书校验 |
| `followRedirects(bool on)` | 是否自动跟随 3xx 重定向 |
| `setUserAgent(string ua)` | 设置每个请求的 `User-Agent` |
| `setProxy(string host, int port)` | 通过 HTTP 代理发请求 |
| `clearProxy()` | 清除代理 |

```vox
urllib.setTimeout(5, 30);
urllib.setUserAgent("MyApp/1.0");
urllib.followRedirects(true);
urllib.setProxy("127.0.0.1", 7890);
// 用完后：urllib.clearProxy();
```

这些设置是模块级全局状态，对之后的所有请求生效；调用顺序上要先设置再发请求。

## 6. 注意事项

1. **同步阻塞**：每个请求都会等到响应或超时才返回。需要并发时请把它放进 `Code.asyncio` / `Code.thread`，不要在 UI 主循环里直接发慢请求。
2. **平台依赖**：Windows 使用 WinHTTP；类 Unix 依赖系统安装的 `curl`，没有 `curl` 时请求会失败。
3. **记得 `del()`**：`Response` 持有底层句柄，长期运行的程序应在用完响应后调用 `r.del()`。`bodyBytes()` 第一次读取后会把结果缓存下来；如果释放句柄之前从未读过，之后就只能拿到空列表。
4. **错误不抛异常**：连接失败、DNS 失败、证书错误等都体现在 `status == 0`、`valid == false` 和 `error` 中，请用 `isOk()` / `hasError()` 判断。
5. **证书校验**：`setInsecure(true)` 只适合自签名测试服务器；正式环境关闭校验会让流量暴露在中间人攻击下。
6. **`del` 有两个**：`urllib.del(url)` 是 DELETE 请求，`response.del()` 是释放句柄，别写混。
7. **超时单位是秒**：`setTimeout(1, 2)` 表示连接 1 秒、读取 2 秒，不是毫秒。
8. **`header()` 的查找不区分大小写**，但遍历 `headers` 字典时键名由底层实现决定；需要稳定键名时用 `contentType()` / `location()` 或统一转小写。
9. **只支持 HTTP/HTTPS**：没有 cookie 会话、WebSocket 或流式下载；文件上传使用 `MultipartForm` + `postMultipart` / `postMultipartWith`（整个 body 会读入内存），大文件下载仍建议读 `bodyBytes()` 后自行写盘。
10. **查询串重复参数**：需要保留重复键（如 `tag=a&tag=b`）时，用 `FinalList<FinalList<string>>` 重载；`Dict` 版本无法表达重复键。
