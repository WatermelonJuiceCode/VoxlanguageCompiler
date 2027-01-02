# Encoding & Escaping (encoding.v)

`Code.encoding` converts between bytes and text: Base64 (standard and URL-safe alphabets), hexadecimal, and URL percent-encoding. Every function takes a `string` and returns a `string` — handy for tokens, query strings, filenames and turning binary data into text.

```vox
using Code;
using Code.encoding;
```

> Call through the `encoding.` prefix, e.g. `encoding.base64Encode("abc")`.

---

## 1. Minimal Example

```vox
using Code;
using Code.encoding;

string original = "Hello, 世界";

string b64 = encoding.base64Encode(original);
Debug.log(b64);                            // SGVsbG8sIOS4lueVjA==
Debug.log(encoding.base64Decode(b64));     // Hello, 世界

string hex = encoding.hexEncode(original);
Debug.log(hex);                            // 48656c6c6f2c20e4b896e7958c
Debug.log(encoding.hexDecode(hex));        // Hello, 世界

string url = encoding.urlEncode("name=张三&city=北京");
Debug.log(url);                            // name%3D%E5%BC%A0%E4%B8%89%26city%3D%E5%8C%97%E4%BA%AC
Debug.log(encoding.urlDecode(url));        // name=张三&city=北京
```

---

## 2. Base64

| Function | Returns | Description |
|---|---|---|
| `base64Encode(string s)` | `string` | Standard alphabet (`+` `/`), with `=` / `==` padding |
| `base64Decode(string s)` | `string` | Decode standard Base64; whitespace and `=` are ignored |
| `base64UrlEncode(string s)` | `string` | URL-safe alphabet (`-` `_`), **no padding** |
| `base64UrlDecode(string s)` | `string` | Decode URL-safe Base64 |

### 2.1 Standard Base64

```vox
string b64 = encoding.base64Encode("abc");   // YWJj
string raw = encoding.base64Decode(b64);     // abc
```

- Encodes 3 bytes into 4 characters, padding with `=` when fewer than 3 bytes remain.
- The decoder ignores `=`, spaces, newlines, `\r` and tabs, so wrapped Base64 text is fine.
- Characters outside the alphabet raise `ValueException`.

### 2.2 URL-safe Base64

```vox
string token = encoding.base64UrlEncode("a+b/c?");
Debug.log(token);                              // YStiL2M_
Debug.log(encoding.base64UrlDecode(token));    // a+b/c?
```

- Uses `-` instead of `+` and `_` instead of `/`, so it is safe in URLs and filenames.
- No padding is emitted, so the length is not necessarily a multiple of 4; the decoder handles that.
- The standard decoder rejects `-` / `_`, and the URL-safe one rejects `+` / `/`. Match encoder and decoder.

---

## 3. Base32

| Function | Returns | Description |
|---|---|---|
| `base32Encode(string s)` | `string` | RFC 4648 Base32 (`A-Z` + `2-7`), padded with `=` to a multiple of 8 |
| `base32Decode(string s)` | `string` | Decode Base32; ignores whitespace and `=`, also accepts lowercase and unpadded input |

```vox
string b32 = encoding.base32Encode("foobar");       // MZXW6YTBOI======
Debug.log(encoding.base32Decode(b32));              // foobar
Debug.log(encoding.base32Encode("f"));              // MY======
```

- Five bytes become eight characters; short final blocks are padded with `=` per RFC 4648.
- Decoding validates the alphabet, length (remainder modulo 8 cannot be 1, 3 or 6) and unused padding bits; invalid input raises `ValueException`.
- UTF-8 text and arbitrary binary bytes are supported.

## 4. Hexadecimal

| Function | Returns | Description |
|---|---|---|
| `hexEncode(string s)` | `string` | Two **lowercase** hex digits per byte |
| `hexEncodeUpper(string s)` | `string` | Two **uppercase** hex digits per byte |
| `hexDecode(string s)` | `string` | Decode hex text back to bytes; case-insensitive |

```vox
Debug.log(encoding.hexEncode("Vox"));        // 566f78
Debug.log(encoding.hexEncodeUpper("Vox"));   // 566F78
Debug.log(encoding.hexDecode("48656c6c6f")); // Hello
```

- Output is always twice the input byte length.
- `hexDecode` accepts both cases but requires an even number of digits. An odd length raises `ValueException` (`Odd length hex string`).
- Any character outside `0-9`, `a-f`, `A-F` also raises `ValueException`.

---

## 5. URL Encoding

| Function | Returns | Description |
|---|---|---|
| `urlEncode(string s)` | `string` | Form style: spaces become `+`, other reserved bytes become `%XX` |
| `urlEncodePath(string s)` | `string` | Path style: spaces become `%20`, `/` is kept as-is |
| `urlDecode(string s)` | `string` | Turns `+` back into a space and decodes `%XX` |

### 5.1 Query Values / Form Fields

```vox
string q = encoding.urlEncode("hello world&x=1");
Debug.log(q);   // hello+world%26x%3D1
```

- Only unreserved characters survive: `A-Z`, `a-z`, `0-9`, `-`, `_`, `.`, `~`.
- Spaces become `+`; everything else is written as `%XX` per UTF-8 byte, with uppercase hex letters.

### 5.2 URL Paths

```vox
string p = encoding.urlEncodePath("/files/我的 文档.txt");
Debug.log(p);   // /files/%E6%88%91%E7%9A%84%20%E6%96%87%E6%A1%A3.txt
```

- Differs from `urlEncode` only in two ways: a space becomes `%20`, and `/` is not encoded.
- It does not normalize `..` or `//`; it only escapes characters.

### 5.3 Decoding

```vox
Debug.log(encoding.urlDecode("hello+world"));      // hello world
Debug.log(encoding.urlDecode("a%26b%3Dc"));        // a&b=c
```

- Every `+` becomes a space, so this is suitable for form/query data but **not** for paths containing a literal `+`.
- A `%XX` sequence with a non-hex character raises `ValueException`.

---

## 6. Module Constants

| Constant | Contents |
|---|---|
| `BASE64_CHARS` | Standard Base64 alphabet |
| `BASE64_URL_CHARS` | URL-safe Base64 alphabet |
| `BASE32_CHARS` | RFC 4648 Base32 alphabet `ABCDEFGHIJKLMNOPQRSTUVWXYZ234567` |
| `HEX_LOWER` | `0123456789abcdef` |
| `HEX_UPPER` | `0123456789ABCDEF` |

You rarely need these directly; they are useful if you build a custom variant.

---

## 7. Notes & Limitations

- **Byte-oriented, not character-oriented**: Chinese text and emoji are encoded as their UTF-8 bytes. Round-trips restore the original, but encoded length is unrelated to character count.
- **Not encryption**: Base64, hex and URL encoding only change representation; they provide no secrecy.
- **Decoders throw**: invalid Base64/Base32 characters or length, invalid Base32 padding bits, odd-length or invalid hex, and malformed or incomplete URL `%XX` escapes (`%4`, `%`) all raise `ValueException`. Wrap them in `try` / `catch` when input is untrusted.
- **Pick the right URL encoder**: use `urlEncode` for query strings and `urlEncodePath` for paths; their space handling differs.
- **Padding differs**: standard Base64 includes padding, URL-safe Base64 does not. Decoders accept both, but check what the receiving side expects when sending data out.
