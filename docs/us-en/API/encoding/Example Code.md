# encoding — Example Code

`Code.encoding` converts between bytes and text: Base64 (standard and URL-safe alphabets), hexadecimal, and URL percent-encoding. Every function takes a `string` and returns a `string` — handy for tokens, query strings, filenames and turning binary data into text. See the [encoding API reference](encoding.md) for full signatures and semantics.

## Import

```vox
using Code;
using Code.encoding;
```

Always call through the `encoding.` prefix, e.g. `encoding.base64Encode("abc")`. Every snippet below includes its own import and can be copied on its own; the examples only manipulate strings and do not touch files. All encodings work on bytes (UTF-8), and none of them is encryption.

## Minimal Runnable Example

```vox
using Code;
using Code.encoding;

string original = "Hello, 世界";

string b64 = encoding.base64Encode(original);
Debug.log("base64:", b64);
Debug.log("decoded:", encoding.base64Decode(b64));

string hex = encoding.hexEncode(original);
Debug.log("hex:", hex);
Debug.log("decoded:", encoding.hexDecode(hex));

string url = encoding.urlEncode("name=张三&city=北京");
Debug.log("url:", url);
Debug.log("decoded:", encoding.urlDecode(url));
```

## 1. Base64

### 1.1 Standard Base64

`base64Encode` uses the standard alphabet (`+` `/`) with `=` padding; `base64Decode` ignores whitespace and `=` while decoding.

```vox
using Code;
using Code.encoding;

string b64 = encoding.base64Encode("abc");
Debug.log("encode:", b64);                          // YWJj
Debug.log("decode:", encoding.base64Decode(b64));   // abc

string utf8 = encoding.base64Encode("Hello, 世界");
Debug.log("utf8:", utf8);                            // SGVsbG8sIOS4lueVjA==

// The decoder ignores spaces, newlines, \r, tabs and '=', so wrapped Base64 decodes as-is
string wrapped = "SGVs\nbG8=";
Debug.log("wrapped decode:", encoding.base64Decode(wrapped));   // Hello
```

### 1.2 URL-Safe Base64

`base64UrlEncode` uses `-` instead of `+` and `_` instead of `/`, and emits **no padding**; `base64UrlDecode` decodes it. The standard decoder rejects `-` / `_`, and the URL-safe decoder rejects `+` / `/`, so match encoder and decoder.

```vox
using Code;
using Code.encoding;

string token = encoding.base64UrlEncode("a+b/c?");
Debug.log(token);                                 // YStiL2M_
Debug.log(encoding.base64UrlDecode(token));       // a+b/c?
Debug.log(encoding.base64UrlEncode("abc"));       // YWJj
```

## 2. Hexadecimal

```vox
using Code;
using Code.encoding;

Debug.log(encoding.hexEncode("Vox"));             // 566f78 (lowercase)
Debug.log(encoding.hexEncodeUpper("Vox"));        // 566F78 (uppercase)
Debug.log(encoding.hexDecode("48656c6c6f"));      // Hello
Debug.log(encoding.hexDecode("48656C6C6F"));      // Hello (either case accepted)
```

The output length is always twice the input byte length. `hexDecode` accepts either case but requires an even number of digits; odd length or any character outside `0-9` / `a-f` / `A-F` raises `ValueException`.

## 3. URL Encoding

### 3.1 Query Values / Form Fields: `urlEncode`

`urlEncode` keeps only `A-Z a-z 0-9 - _ . ~`, turns spaces into `+`, and writes everything else as uppercase `%XX` per UTF-8 byte. Use it for query-parameter values.

```vox
using Code;
using Code.encoding;

string q = encoding.urlEncode("hello world&x=1");
Debug.log(q);                                      // hello+world%26x%3D1

string name = encoding.urlEncode("张三");
string query = "name=" + name + "&page=2";
Debug.log(query);
Debug.log("name:", encoding.urlDecode(name));
```

### 3.2 URL Paths: `urlEncodePath`

It differs from `urlEncode` in two ways only: a space becomes `%20`, and `/` is left unencoded. It only escapes characters; it does not handle path semantics such as `..` or `//`.

```vox
using Code;
using Code.encoding;

string p = encoding.urlEncodePath("/files/我的 文档.txt");
Debug.log(p);   // /files/%E6%88%91%E7%9A%84%20%E6%96%87%E6%A1%A3.txt
```

### 3.3 Decoding: `urlDecode`

```vox
using Code;
using Code.encoding;

Debug.log(encoding.urlDecode("hello+world"));    // hello world
Debug.log(encoding.urlDecode("a%26b%3Dc"));      // a&b=c
```

Every `+` becomes a space, so `urlDecode` suits form / query data and is **not** suitable for paths that contain a literal `+`. A `%XX` with a non-hex character raises `ValueException`.

## 4. Module Constants

```vox
using Code;
using Code.encoding;

Debug.log("standard alphabet:", encoding.BASE64_CHARS);
Debug.log("url-safe alphabet:", encoding.BASE64_URL_CHARS);
Debug.log("lowercase hex:", encoding.HEX_LOWER);
Debug.log("uppercase hex:", encoding.HEX_UPPER);
```

You rarely need these four constants directly; they are useful as alphabet references when building a custom variant.

## 5. Error Handling: `ValueException`

Invalid Base64 characters / length, odd-length or invalid hex, and malformed `%XX` all raise `ValueException`. Wrap untrusted input in `try` / `catch`:

```vox
using Code;
using Code.encoding;

try {
    encoding.hexDecode("abc");           // odd length
} catch (ValueException e) {
    Debug.log("bad hex:", e.message());
}

try {
    encoding.base64Decode("***");        // characters outside the alphabet
} catch (ValueException e) {
    Debug.log("bad base64:", e.message());
}

try {
    encoding.urlDecode("%ZZ");           // malformed %XX
} catch (ValueException e) {
    Debug.log("bad url:", e.message());
}

try {
    encoding.urlDecode("%4");          // incomplete %XX also raises
} catch (ValueException e) {
    Debug.log("bad url:", e.message());
}
```

## Summary

**Typical workflow**:

- Putting binary or arbitrary text into a text protocol: use `base64Encode` (with padding) or `base64UrlEncode` (for URLs / filenames, no padding).
- Making data human-readable or putting it in logs: `hexEncode` / `hexEncodeUpper`; restoring from hex text: `hexDecode`.
- Building a query string: encode each value with `urlEncode`, then join with `&` / `=`; for paths use `urlEncodePath`; decode with `urlDecode`.
- For untrusted input, catch `ValueException` with `try` / `catch`.

**Choosing the right call**:

| Need | Use |
|---|---|
| Standard Base64 (email, configs and other common formats) | `base64Encode` / `base64Decode` |
| Base64 safe for URLs and filenames | `base64UrlEncode` / `base64UrlDecode` |
| Lowercase / uppercase hex | `hexEncode` / `hexEncodeUpper`, decode with `hexDecode` |
| Query parameters, form values | `urlEncode` |
| URL paths | `urlEncodePath` |
| Decode `+` and `%XX` | `urlDecode` |
| Standard Base32 | `base32Encode` / `base32Decode` |
| Custom alphabet reference | `BASE64_CHARS`, `BASE64_URL_CHARS`, `BASE32_CHARS`, `HEX_LOWER`, `HEX_UPPER` |

**Notes and platform limitations**:

1. **Byte-oriented, not character-oriented**: Chinese text and emoji are encoded from their UTF-8 bytes; round-trips restore the original, but encoded length is unrelated to character count.
2. **Not encryption**: Base64, hex and URL encoding only change the representation and provide no secrecy.
3. **Decoders can throw**: invalid Base64/Base32, odd-length or invalid hex, and malformed or incomplete `%XX` all raise `ValueException`.
4. **Strict URL percent validation**: a lone or truncated `%` (`%`, `%4`) and malformed `%XX` all raise `ValueException`.
5. **Know which URL encoder to use**: query strings use `urlEncode` (spaces become `+`), paths use `urlEncodePath` (spaces become `%20` and `/` is kept); the two produce different results, so do not mix them.
6. **Padding differs**: standard Base64 includes `=` / `==` padding, URL-safe Base64 does not; check what the receiving side expects when sending data out.
7. **`urlDecode` treats every `+` as a space**: do not use it to decode path segments that contain a literal `+`.
