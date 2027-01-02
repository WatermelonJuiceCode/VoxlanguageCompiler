# urllib Example Code

This page is a companion to the [urllib API reference](urllib.md). It covers `Response`, every request function, the URL/encoding helpers, and the global settings in `Code.urllib`. Examples start with:

```vox
using Code;
using Code.urllib;
```

> **Precondition**: the request examples need network access. Read-only `GET` examples use the placeholder `https://example.com`; `POST` / `PUT` / `PATCH` / `DELETE` examples, which change server state, point at a local test server at `http://127.0.0.1:8080`. Start your own test HTTP server before running them and **never point them at production**.

`urllib` is a synchronous blocking client: WinHTTP on Windows and the system `curl` on Unix-like systems. Request failures do not throw; they show up in the `Response` fields `status`, `valid`, and `error`.

## 1. Minimal Runnable Example

```vox
using Code;
using Code.urllib;

string url = "https://example.com";   // Precondition: this machine can reach the URL
urllib.Response r = urllib.get(url);
if (r.isOk()) {
    Debug.log("status: ", string(r.status));
    Debug.log("content-type: ", r.contentType());
} else {
    Debug.log("request failed: ", r.error);
}
r.del();   // release the underlying handle
```

`isOk()` means a valid response with a 2xx status. Connection, DNS, or certificate failures show `status == 0`, `valid == false`, and a non-empty `error`.

## 2. `urllib.Response`

```vox
using Code;
using Code.urllib;

string url = "https://example.com";   // Precondition: a reachable read-only test URL
urllib.Response r = urllib.get(url);

if (!r.hasError()) {
    // Public fields: status / body / error / valid / headers
    Debug.log(string(r.valid), " ", string(r.status));
    Debug.log(string(r.body.size()));            // text body length
    Debug.log(r.error);                          // empty on success
    Debug.log(r.headers.get("content-type", "")); // headers is a Dict<string, string>

    Debug.log(r.header("Content-Type"));         // case-insensitive header lookup
    Debug.log(r.contentType());                  // Content-Type
    Debug.log(r.location());                     // Location, or "" when absent
    Debug.log(r._string_());                     // e.g. <Response: 200, 1256 bytes>
}

if (r.isOk()) {
    List<int> bytes = r.bodyBytes();             // binary body; cached after the first read
    Debug.log(string(bytes.size()));
}

r.del();   // release the underlying HTTP handle
```

- `body` is the text body; use `bodyBytes()` (`List<int>`, cached after the first read) for images, archives, and other binary responses.
- `header(name)` is case-insensitive; `contentType()` and `location()` are convenience wrappers.
- `_string_()` returns the summary; `string(r)` uses the same conversion.
- `hasError()` is `true` when the handle is invalid, `error` is non-empty, or `status == 0`.
- In loops with many requests, call `del()` as soon as you are done. If `bodyBytes()` was never read before the handle is released, later calls can only return an empty list.

An empty response can be used as a placeholder before any request:

```vox
using Code;
using Code.urllib;

urllib.Response empty = new urllib.Response();
Debug.log(string(empty.isOk()));     // false
Debug.log(string(empty.hasError())); // true
Debug.log(empty._string_());         // <Response: invalid>
empty.del();                         // no handle: safe no-op
```

## 3. GET Requests

```vox
using Code;
using Code.urllib;

string base = "https://example.com";   // placeholder base URL; use a reachable test service

// 1) get(url, Dict<string, string>): encodes the dictionary as a query string
Dict<string, string> q = {};
q.add("q", "vox lang");
q.add("page", "2");
urllib.Response search = urllib.get(base + "/search", q);
if (!search.isOk()) { Debug.log(search.error); }
search.del();

// 2) get(url, FinalList<FinalList<string>>): ordered [name, value] pairs; duplicates allowed
FinalList<FinalList<string>> pairs = [["tag", "vox"], ["tag", "lang"]];
urllib.Response tagged = urllib.get(base + "/items", pairs);
tagged.del();

// 3) getWith(url, Dict<string, string>): custom request headers
Dict<string, string> h = {};
h.add("Accept", "application/json");
h.add("Authorization", urllib.bearerAuth("test-token"));   // sample token, not a real credential
urllib.Response me = urllib.getWith(base + "/me", h);
me.del();
```

The no-parameter `urllib.get(url)` is called in the minimal example. The `Dict` overload cannot represent duplicate keys (`tag=a&tag=b`); switch to the `FinalList<FinalList<string>>` overload when duplicates matter.

## 4. POST Requests

```vox
using Code;
using Code.urllib;

// Precondition: a test HTTP server you control is running on localhost:8080
string base = "http://127.0.0.1:8080";

// post's contentType defaults to application/x-www-form-urlencoded; passed explicitly here for clarity
urllib.Response form = urllib.post(base + "/echo", "name=vox&lang=zh",
                                    "application/x-www-form-urlencoded");
form.del();

// postJson automatically uses Content-Type: application/json
urllib.Response created = urllib.postJson(base + "/items", "{\"name\":\"vox\"}");
created.del();

// postWith takes custom request headers; the sample token is for local testing only
Dict<string, string> headers = {};
headers.add("Content-Type", "text/plain");
headers.add("Authorization", urllib.bearerAuth("test-token"));
urllib.Response custom = urllib.postWith(base + "/notes", "hello", headers);
custom.del();
```

`post(url, body, contentType)` has a default for its third parameter; `postJson` is POST with `application/json`; `postWith` requires an explicit `Dict<string, string>` header map.

## 5. PUT, PATCH, DELETE, HEAD, and Arbitrary Methods

```vox
using Code;
using Code.urllib;

// Precondition: a test HTTP server you control is running on localhost:8080
string base = "http://127.0.0.1:8080";

// PUT: contentType defaults to application/json; passed explicitly here
urllib.Response updated = urllib.put(base + "/items/1", "{\"name\":\"vox\"}",
                                      "application/json");
updated.del();

// PATCH: contentType also defaults to application/json
urllib.Response patched = urllib.patch(base + "/items/1", "{\"name\":\"vox-lua\"}");
patched.del();

// DELETE request (not Response.del())
urllib.Response removed = urllib.del(base + "/items/1");
removed.del();

// HEAD has response headers but no body
urllib.Response headResp = urllib.head(base + "/items/1");
Debug.log(headResp.contentType());
headResp.del();

// request(method, url, body, headers) can send any method
Dict<string, string> extra = {};
extra.add("X-Demo", "1");
urllib.Response anyMethod = urllib.request("OPTIONS", base + "/items", "", extra);
anyMethod.del();
```

`urllib.del(url)` sends HTTP DELETE; `response.del()` releases the native handle. Do not confuse them. Before sending these state-changing requests to a real server, confirm the target and authorization.

## 6. URL and Encoding Helpers

```vox
using Code;
using Code.urllib;

Debug.log(urllib.urlEncode("vox lang"));   // vox%20lang
Debug.log(urllib.urlDecode("vox+lang"));   // vox lang (+ becomes a space)
Debug.log(urllib.base64Encode("Vox"));     // Vm94

List<int> bytes = [72, 105];
Debug.log(urllib.hexOf(bytes));            // 4869

urllib.ParsedUrl u = urllib.parseUrl("https://user@example.com:8443/a?x=1#top");
Debug.log(u.scheme);      // https
Debug.log(u.userinfo);    // user
Debug.log(u.host);        // example.com
Debug.log(string(u.port)); // 8443 (missing ports default to 443 for https, 80 for http)
Debug.log(u.path);        // /a (missing paths default to /)
Debug.log(u.query);       // x=1
Debug.log(u.fragment);    // top

Dict<string, string> q = urllib.parseQuery("name=vox%20lang&page=2");
Debug.log(q.get("name", ""));   // vox lang
Debug.log(q.get("page", ""));   // 2

Debug.log(urllib.basicAuth("user", "pass"));   // Basic dXNlcjpwYXNz
Debug.log(urllib.bearerAuth("test-token"));    // Bearer test-token
```

The public `ParsedUrl` fields are `scheme`, `userinfo`, `host`, `port`, `path`, `query`, and `fragment`, all read above. `parseQuery` decodes both keys and values and returns `Dict<string, string>`.

## 7. Global Settings

```vox
using Code;
using Code.urllib;

// These are module-level global settings affecting all later requests; configure before sending
urllib.setTimeout(5, 30);           // seconds: 5 s to connect, 30 s to read
urllib.followRedirects(true);       // follow 3xx automatically
urllib.setUserAgent("VoxDocs/1.0");

// Proxy demo: only sets and clears the setting; this block sends no request
urllib.setProxy("127.0.0.1", 7890);
urllib.clearProxy();

// setInsecure(true) disables HTTPS certificate checks and should only be used against a trusted
// local self-signed test server; this block only toggles it and restores checking immediately
urllib.setInsecure(true);
urllib.setInsecure(false);
```

`setTimeout(connectSec, readSec)` is in **seconds**, not milliseconds. `setInsecure(true)` is for self-signed test servers only; do not disable certificate checks in production. `setProxy(host, port)` routes requests through an HTTP proxy, and `clearProxy()` removes it.

## 8. Pitfalls

1. **Synchronous and blocking**: each request waits for a response or timeout. Run slow requests in `Code.asyncio` / `Code.thread` rather than in a UI main loop.
2. **Platform dependency**: Windows uses WinHTTP; Unix-like systems need the system `curl` installed or requests fail.
3. **Call `del()`**: a `Response` owns a native handle, so long-running programs should call `r.del()` after use. `bodyBytes()` caches on its first read; if the handle is released before that read, later calls can only return an empty list.
4. **Errors do not throw**: connection, DNS, and certificate failures appear as `status == 0`, `valid == false`, and `error`; check with `isOk()` / `hasError()`.
5. **Certificate checking**: `setInsecure(true)` is for self-signed test servers only; disabling validation in production exposes traffic to man-in-the-middle attacks.
6. **Two different `del`s**: `urllib.del(url)` sends a DELETE request, while `response.del()` frees a handle.
7. **Timeouts are in seconds**: `setTimeout(1, 2)` means 1 second to connect and 2 seconds to read.
8. **Response header keys**: `header()` lookup is case-insensitive, but keys seen when iterating `headers` directly depend on the backend; use `contentType()` / `location()` or normalize keys yourself for stable names.
9. **HTTP/HTTPS only**: there is no cookie session, WebSocket or streaming download. File uploads use `MultipartForm` + `postMultipart` / `postMultipartWith` (the whole body is kept in memory); for large downloads read `bodyBytes()` and write it yourself.
10. **Repeated query keys**: use the `FinalList<FinalList<string>>` overload for `tag=a&tag=b`; a `Dict` cannot represent duplicate keys.

## 9. Coverage Check

This module exposes no public constants. The table lists every public `Response` field and method, all top-level functions, and all global settings. Every method name is actually called in a `vox` code block:

| Class / group | Public members covered | Example sections |
|---|---|---|
| `urllib.Response` fields | `status`, `body`, `error`, `valid`, `headers` | 1, 2 |
| `urllib.Response` methods | `isOk`, `hasError`, `header`, `contentType`, `location`, `bodyBytes`, `del`, `_string_` | 1, 2, 3, 5 |
| GET family | `get(url)`, `get(url, Dict<string, string>)`, `get(url, FinalList<FinalList<string>>)`, `getWith(url, headers)` | 1, 3 |
| POST family | `post(url, body, contentType="application/x-www-form-urlencoded")`, `postJson(url, jsonBody)`, `postWith(url, body, headers)` | 4 |
| Other requests | `request(method, url, body, headers)`, `put(url, body, contentType="application/json")`, `patch(url, body, contentType="application/json")`, `del(url)`, `head(url)` | 5 |
| URL / encoding helpers | `urlEncode`, `urlDecode`, `base64Encode`, `hexOf`, `parseUrl`, `parseQuery`, `basicAuth`, `bearerAuth` | 6 |
| `urllib.ParsedUrl` fields | `scheme`, `userinfo`, `host`, `port`, `path`, `query`, `fragment` | 6 |
| Global settings | `setTimeout`, `setInsecure`, `followRedirects`, `setUserAgent`, `setProxy`, `clearProxy` | 7 |

## Summary

Typical workflow:

1. Configure global options first if needed: `setTimeout`, `setUserAgent`, `followRedirects`, and temporarily `setProxy` / `setInsecure`.
2. Send a request with `get` / `getWith` / `post` / `postJson` / `postWith` / `put` / `patch` / `del` / `head` or the generic `request`, receiving a `Response`.
3. Check for 2xx with `isOk()`, or diagnose failure with `hasError()` / `status` / `error`.
4. Read text from `body`, binary data from `bodyBytes()`, and headers from `header()` / `contentType()` / `location()` or the `headers` dictionary.
5. Call `response.del()` when done to release the handle.

Choosing methods: use `get` for ordinary reads; `get(url, Dict)` for query parameters and the `FinalList<FinalList<string>>` overload when duplicate keys matter; `getWith` / `postWith` / `request` for custom headers; `postJson` for JSON POST; `put` / `patch` for updates; `urllib.del` to delete; `head` for headers only; `request` for uncommon HTTP methods. Use `urlEncode` / `urlDecode` / `parseUrl` / `parseQuery` for URL work, `basicAuth` / `bearerAuth` for auth header values, and `hexOf` for byte-to-hex conversion.

Notes: the client blocks synchronously, so keep slow requests out of the UI loop. Unix-like systems need `curl`. Failures do not throw, so check `isOk()` / `hasError()`. Always release `Response` with `del()`; `urllib.del(url)` and `r.del()` are different operations. `setInsecure(true)` is only for trusted test environments. Timeouts are in seconds. A `Dict` cannot represent repeated query keys. Header-name casing when iterating `headers` depends on the backend. There is no cookie session, WebSocket or streaming download; file uploads use `MultipartForm` with `postMultipart` / `postMultipartWith`. All state-changing request examples target a local test server; before pointing them at a real service, confirm the address, permissions, and data impact.
