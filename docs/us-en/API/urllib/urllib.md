# HTTP Client (urllib/_init_.v)

`Code.urllib` is a synchronous HTTP client: WinHTTP on Windows, the system `curl` on Unix-like systems. Every request returns a uniform `Response` (status, body, error and headers), and the module also ships URL encoding, Base64, URL/query parsing and Basic/Bearer auth helpers.

```vox
using Code;
using Code.urllib;
```

## 1. Minimal Example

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

Every request function returns a `Response`. You normally do not create one yourself (`new Response()` gives an empty response; the handle-taking constructor is used internally):

| Field | Type | Description |
|---|---|---|
| `status` | `int` | HTTP status code; `0` when the request never completed |
| `body` | `string` | Response body as text |
| `error` | `string` | Error message; empty on success |
| `valid` | `bool` | Whether a native handle was obtained |
| `headers` | `Dict<string, string>` | All response headers |

| Method | Returns | Description |
|---|---|---|
| `isOk()` | `bool` | Valid response with a status in 200–299 |
| `hasError()` | `bool` | Invalid handle, non-empty `error`, or status `0` |
| `header(string name)` | `string` | Looks up one header, case-insensitively; `""` when absent |
| `contentType()` | `string` | The `Content-Type` header |
| `location()` | `string` | The `Location` header (useful after redirects) |
| `bodyBytes()` | `List<int>` | Binary body, cached after the first read |
| `del()` | `void` | Releases the underlying handle |
| `_string_()` | `string` | Prints as a summary such as `<Response: 200, 1234 bytes>` |

```vox
urllib.Response r = urllib.get("https://example.com/logo.png");
if (r.isOk()) {
    List<int> png = r.bodyBytes();
    Debug.log("bytes:", string(png.size()));
}
r.del();
```

Use `bodyBytes()` for images, archives and other non-text responses; text responses can use `body` directly. Call `del()` to release resources, especially in loops that issue many requests.

## 3. Making Requests

| Function | Description |
|---|---|
| `get(string url)` | GET request |
| `get(string url, Dict<string, string> params)` | Encodes `params` as a query string, then GETs |
| `get(string url, FinalList<FinalList<string>> params)` | Ordered `[name, value]` pairs; duplicate keys allowed |
| `getWith(string url, Dict<string, string> headers)` | GET with custom headers |
| `post(string url, string body, string contentType = "application/x-www-form-urlencoded")` | Text POST |
| `postJson(string url, string jsonBody)` | POST with `Content-Type: application/json` |
| `postWith(string url, string body, Dict<string, string> headers)` | POST with custom headers |
| `postMultipart(string url, MultipartForm form)` | multipart/form-data POST with text fields and binary files |
| `postMultipartWith(string url, MultipartForm form, Dict<string, string> headers)` | multipart POST with extra headers |
| `request(string method, string url, string body, Dict<string, string> headers)` | Any method |
| `put(string url, string body, string contentType = "application/json")` | PUT |
| `patch(string url, string body, string contentType = "application/json")` | PATCH |
| `del(string url)` | DELETE |
| `head(string url)` | HEAD (headers, no body) |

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

Add extra headers through `getWith`, `postWith` or `request`:

```vox
Dict<string, string> h = {};
h.add("Authorization", urllib.bearerAuth("my-token"));
h.add("Accept", "application/json");
urllib.Response r = urllib.getWith("https://api.example.com/me", h);
```

### 3.1 multipart/form-data Uploads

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

| Member / Function | Description |
|---|---|
| `new urllib.MultipartForm()` | Create a form with a process-unique generated boundary |
| `new urllib.MultipartForm(string boundary)` | Use a custom boundary (non-empty, no newlines) |
| `form.addField(string name, string value)` | Add a text field |
| `form.addFile(string name, string fileName, List<int> data, string contentType="application/octet-stream")` | Add a binary file field |
| `form.body()` | Complete multipart body including the closing boundary |
| `form.contentType()` | `Content-Type` header value including the boundary |
| `form.boundary()` / `form.partCount()` | Read the boundary / number of parts |
| `postMultipart(url, form)` | Send the multipart POST |
| `postMultipartWith(url, form, headers)` | Send the multipart POST with extra headers |

- `addFile` takes raw bytes, typically `file.readBytes()`; the filename is passed separately.
- Double quotes and backslashes in field/file names are escaped automatically; newlines in those names or the content type raise `ValueException`.
- The entire form body is held in memory; account for memory use with large files.
- Only a synchronous upload is provided; there is no streaming upload or progress callback.

## 4. URL and Encoding Helpers

| Function | Returns | Description |
|---|---|---|
| `urlEncode(string s)` | `string` | Percent-encodes text |
| `urlDecode(string s)` | `string` | Decodes percent escapes; `+` becomes a space |
| `base64Encode(string s)` | `string` | Standard Base64 with `=` padding |
| `hexOf(List<int> bytes)` | `string` | Lowercase hex string from bytes |
| `parseUrl(string url)` | `ParsedUrl` | Splits a URL into its parts |
| `parseQuery(string query)` | `Dict<string, string>` | Parses `a=1&b=2`, decoding both sides |
| `basicAuth(string user, string pass)` | `string` | Builds a `Basic ...` header value |
| `bearerAuth(string token)` | `string` | Builds a `Bearer ...` header value |

`ParsedUrl` exposes plain public fields:

| Field | Type | Description |
|---|---|---|
| `scheme` | `string` | Scheme, lowercased; defaults to `http` when omitted |
| `userinfo` | `string` | User info before `@` |
| `host` | `string` | Host name; IPv6 brackets are removed |
| `port` | `int` | Port; defaults to 80 / 443 based on the scheme |
| `path` | `string` | Path; defaults to `/` |
| `query` | `string` | Query string without the leading `?` |
| `fragment` | `string` | Fragment after `#` |

```vox
urllib.ParsedUrl u = urllib.parseUrl("https://user@example.com:8443/a?x=1#top");
// u.scheme = "https", u.host = "example.com", u.port = 8443

Dict<string, string> q = urllib.parseQuery("name=vox%20lang&page=2");
Debug.log(q.get("name", ""));       // vox lang
Debug.log(urllib.basicAuth("user", "pass"));
```

## 5. Global Settings

| Function | Description |
|---|---|
| `setTimeout(int connectSec, int readSec)` | Connect and read timeouts, in **seconds** |
| `setInsecure(bool insecure)` | `true` disables HTTPS certificate checks |
| `followRedirects(bool on)` | Whether to follow 3xx redirects automatically |
| `setUserAgent(string ua)` | User-Agent sent with every request |
| `setProxy(string host, int port)` | Route requests through an HTTP proxy |
| `clearProxy()` | Removes the proxy setting |

```vox
urllib.setTimeout(5, 30);
urllib.setUserAgent("MyApp/1.0");
urllib.followRedirects(true);
urllib.setProxy("127.0.0.1", 7890);
// later: urllib.clearProxy();
```

These settings are module-level global state and apply to all later requests, so configure them before sending anything.

## 6. Pitfalls

1. **Synchronous and blocking**: each request waits for a response or timeout. Run slow requests in `Code.asyncio` / `Code.thread` rather than in a UI main loop.
2. **Platform dependency**: Windows uses WinHTTP; Unix-like systems need `curl` installed, or requests will fail.
3. **Call `del()`**: a `Response` owns a native handle, so long-running programs should release it after use. `bodyBytes()` caches its result on the first read; if the handle is released before that first read, later calls can only return an empty list.
4. **Errors do not throw**: connection, DNS and certificate failures show up as `status == 0`, `valid == false` and `error`. Check with `isOk()` / `hasError()`.
5. **Certificate checking**: `setInsecure(true)` is for self-signed test servers only; disabling checks in production exposes traffic to man-in-the-middle attacks.
6. **Two different `del`s**: `urllib.del(url)` sends a DELETE request, while `response.del()` frees a handle.
7. **Timeouts are in seconds**: `setTimeout(1, 2)` means 1 second to connect and 2 seconds to read, not milliseconds.
8. **Header lookup is case-insensitive**, but the keys in the `headers` dictionary are determined by the backend. Use `contentType()` / `location()` or normalize keys yourself when you need stable names.
9. **HTTP/HTTPS only**: there is no cookie session, WebSocket or streaming download. File uploads use `MultipartForm` + `postMultipart` / `postMultipartWith` (the whole body is kept in memory); for large downloads read `bodyBytes()` and write it yourself.
10. **Repeated query keys**: use the `FinalList<FinalList<string>>` overload for `tag=a&tag=b`; a `Dict` cannot represent duplicate keys.
