# string

UTF-8 text type. Character length/indexing is by Unicode code point ("character") by default; raw bytes have separate `byte*` APIs.

## Indexing and length
- `s[i]`: i-th character as a one-character `string`; negative indices count from the end.
- `foreach (string ch; ch in s)` iterates characters.
- `size()` / `charCount()`: character count (equivalent). `byteSize()`: UTF-8 byte count. `empty()`: empty check.
- `byteAt(i)`: raw byte `0..255`, or `-1` out of range. `codeAt(i)`: Unicode code point, or `-1`.

## Search / tests
`find(needle)` / `indexOf(needle)`: first character index or `-1`; `lastIndexOf(needle)`: last index or `-1`; `contains(needle)`, `startsWith(prefix)`, `endsWith(suffix)` return bool.

## Slicing / transformation (return a new string)
- `substr(start[, len])`: character slice; start<0 clamps to 0; omit len for remainder; len<=0 gives empty.
- `slice(start?, end?, step?)`: Python-style character slice; step 0 throws `ValueException`.
- `charAt(i)`: one-character `string`, supports negative indices; out of range gives empty.
- `toUpper()` / `toLower()`: ASCII letters only.
- `trim()` / `trimStart()` / `trimEnd()`: trim whitespace.
- `reverse()`: reverse by UTF-8 characters; `repeat(n)`: n<=0 gives empty.
- `replace(old, new)`: replace all non-overlapping occurrences; empty old returns original.
- `padLeft(totalChars[, fill])` / `padRight(totalChars[, fill])`: pad by character count (fill defaults to space).
- `insert(pos, s)`: insert by character position (clamped); returns a new string.
- `erase(start, len)`: delete len characters; len<0 deletes to end; start beyond end returns original.
- `byteSubstr(start[, len])`: byte-based slice.

## Formatting and conversion
`format(args...)` substitutes `{}` in order with `vox_str(arg)`; `{{`/`}}` are literal braces; missing args leave `{}`. `+` concatenates, `+=` appends, `==`/`!=` compare contents. `split(sep)` returns `List<string>`.

`s.toInt()`, `s.toInt64()`, `s.toDouble()` parse and throw `TypeException` on bad input/overflow. `s.hash()` returns `int64` hashing (not guaranteed stable across processes). `string(x)` converts values to text.

## Use / cautions
Use `size()`, not `byteSize()`, for displayed text length. Use `foreach (string ch; ...)` for Unicode text; `char` is a single byte. `toUpper`/`toLower` are ASCII-only. Invalid UTF-8 bytes count as one character rather than throwing. Methods are value-returning; reassign the result.
