# UTF-8 Strings

Starting with 2.3.0, a `string`'s length, indexing and slicing are counted in UTF-8 **characters** (code points) instead of bytes.

```vox
using Code;

Debug.log("你好".size());        // 2
Debug.log("hello".size());       // 5
Debug.log("你好"[0]);            // 你
Debug.log("你好".substr(1));     // 好
Debug.log("你好世界".indexOf("世界"));  // 2
```

---

## Character-based API

| API | Meaning |
|-----|---------|
| `size()` | Number of characters (code points) |
| `s[i]` | The i-th character, as a one-character `string` |
| `substr(start, len)` / `substr(start)` | Character-based slicing |
| `indexOf(p)` / `lastIndexOf(p)` / `find(p)` | Returns a **character** index (or -1) |
| `insert(pos, s)` / `erase(start, len)` | Character-based insert / erase |
| `charAt(i)` | The i-th character (same as `s[i]`) |
| `charCount()` | Same as `size()` |
| `codeAt(i)` | Unicode code point of the i-th character |
| `slice(start, end, step)` / `reverse()` | Character-based |
| `foreach (string ch; ch in s)` | Iterates characters |

```vox
string s = "你好abc";
foreach (string ch; ch in s) {
    Debug.log(ch);            // 你 / 好 / a / b / c
}
Debug.log(s.slice(1, 3));     // 好a
Debug.log(s.reverse());       // cba好你
```

---

## Byte-based API

Encoding, hashing, compression and binary protocols still need the raw bytes:

| API | Meaning |
|-----|---------|
| `byteSize()` | Number of bytes |
| `byteAt(i)` | The i-th byte as `0..255`; `-1` when out of range |
| `byteSubstr(start, len)` / `byteSubstr(start)` | Byte-based slicing |

```vox
Debug.log("你好".byteSize());   // 6
Debug.log("你好".byteAt(0));    // 228 (0xE4)
```

---

## Notes

- `char` is a single-byte type. `foreach (char c; c in s)` only sees the first byte of
  each multi-byte character; use `foreach (string ch; ch in s)` to iterate text.
- `raw()` and C++ interop are still byte-based; internally a `String` is a UTF-8 byte
  sequence.
- Invalid UTF-8 bytes are treated as one character each; no exception is thrown.
- The standard library (`encoding`, `hash`, `re`, `json`, `toml`, `xml`, `yaml`, `ini`,
  `csv`, `log`, `argparse`, `urllib`) scans bytes internally, so non-ASCII content is
  preserved unchanged.

---

## Compatibility

Before 2.3.0, `"你好".size()` returned `6`; it now returns `2`.

If old code really needs byte lengths (for example, a hand-written encoder), replace
`.size()` with `.byteSize()`, `s[i]` with `s.byteAt(i)`, and `substr` with
`byteSubstr`.
