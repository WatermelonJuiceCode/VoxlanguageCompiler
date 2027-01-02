# Regular Expressions (re.v)

`Code.re` is a small regex engine written in pure Vox. It supports character classes, quantifiers, anchors, capturing and named groups, back references, non-capturing groups, lookahead, alternation, and replacement templates using `$0` / `$1` / `${name}`. That covers most day-to-day text processing, but there is no lookbehind, no atomic groups and no Unicode properties, and backtracking performance is far from a mature engine.

```vox
using Code;
using Code.re;
```

## 1. Minimal Example

```vox
using Code;
using Code.re;

re.Regex digits = new re.Regex("\\d+");

Debug.log("full = ", digits.fullMatch("12345"));   // true
Debug.log("search = ", digits.search("a1b22"));    // true
Debug.log("find = ", digits.find("a1b22"));        // 1 (character index, same unit as string.size())
Debug.log("count = ", digits.findAll("a1b22c333").size());  // 3
Debug.log("replace = ", digits.replaceAll("a1b22", "#"));   // a#b#

// Named capture groups
re.Regex date = new re.Regex("(?<y>\\d{4})-(?<m>\\d{2})-(?<d>\\d{2})");
FinalList<re.Match> ms = date.findMatches("2026-11-28");
if (ms.size() > 0) {
    Debug.log("year = ", ms[0].named["y"]);      // 2026
    Debug.log("month = ", ms[0].named["m"]);     // 11
    Debug.log("whole = ", ms[0].groups[0]);      // 2026-11-28
}
```

> Remember Vox string escaping: write `"\\d"` for the regex `\d`, and `\"` for a literal quote inside the pattern.

## 2. `re.Regex`

| Member | Description |
| --- | --- |
| `new re.Regex(string pattern)` | Compiles the pattern immediately |
| `pattern` | Original pattern string (public field) |
| `tokens` | Compiled `List<RToken>` (public; rarely needed) |
| `groupCount` | Number of capture groups, excluding group 0 |
| `fullMatch(string)` | True when the whole string matches |
| `search(string)` | True when the pattern matches anywhere |
| `find(string)` | Character index where the first match starts (same unit as `string.size()`), or `-1` |
| `findMatches(string)` | All matches as `FinalList<Match>` |
| `findAll(string)` | All matched texts as `FinalList<string>` |
| `replaceAll(string s, string replacement)` | Replace every match |
| `replaceFirst(string s, string replacement)` | Replace only the first match |

Compile once and reuse the object; do not `new` a `Regex` inside a loop.

## 3. `re.Match`

| Field | Type | Description |
| --- | --- | --- |
| `start` | `int` | Match start (character index, same unit as `string.size()`) |
| `end` | `int` | Match end (character index, exclusive) |
| `groups` | `FinalList<string>` | `groups[0]` is the whole match, `groups[1..]` the captures |
| `named` | `Dict<string,string>` | Named group → text |

Optional groups that did not participate appear as empty strings. `new re.Match()` creates an empty match at position 0.

```vox
re.Regex kv = new re.Regex("(\\w+)=(\\w+)");
FinalList<re.Match> all = kv.findMatches("a=1, b=2");
foreach (re.Match m; m in all) {
    Debug.log(m.groups[1], " -> ", m.groups[2]);
}
```

## 4. One-Shot Helpers

| Function | Description |
| --- | --- |
| `re.fullMatch(pattern, s)` | Whole-string match |
| `re.search(pattern, s)` | Does it match anywhere? |
| `re.find(pattern, s)` | Character index where the first match starts |
| `re.findAll(pattern, s)` | All matched texts |
| `re.findMatches(pattern, s)` | All match objects |
| `re.replaceAll(pattern, s, replacement)` | Replace every match |
| `re.replaceFirst(pattern, s, replacement)` | Replace the first match only |

Each call recompiles the pattern. They are fine for one-off scripts; build a `Regex` when the same pattern is used repeatedly.

## 5. `re.RToken` (compiled token)

Compiling a `Regex` produces a tree of `RToken` nodes. All fields are public, which is useful for debugging what the engine actually built; you normally never construct these by hand.

| Field | Type | Description |
| --- | --- | --- |
| `type` | `int` | One of the `RTOK_*` constants |
| `ch` | `char` | Single character, used when `chars` is empty |
| `chars` | `string` | Literal byte sequence or character-class set |
| `negate` | `bool` | Whether a class / `\B` is negated |
| `minRep` / `maxRep` | `int` | Min / max repetition; `-1` means unbounded |
| `groupIdx` | `int` | Group number, or referenced group for a back reference |
| `children` | `List<RToken>` | Child nodes for groups, alternation and lookahead |
| `lazy` | `bool` | Lazy quantifier flag |

| Constant | Value | Syntax |
| --- | --- | --- |
| `re.RTOK_CHAR` | 1 | Literal character |
| `re.RTOK_ANY` | 2 | `.` |
| `re.RTOK_CLASS` | 3 | `[...]`, `\d`, `\w`, `\s` |
| `re.RTOK_ANCHOR_S` | 4 | `^` |
| `re.RTOK_ANCHOR_E` | 5 | `$` |
| `re.RTOK_GROUP` | 6 | `(...)` |
| `re.RTOK_WORDB` | 7 | `\b` / `\B` |
| `re.RTOK_ALT` | 8 | `a\|b` |
| `re.RTOK_SEQ` | 9 | One sequence inside an alternation |
| `re.RTOK_LOOKAHEAD_POS` | 10 | `(?=...)` |
| `re.RTOK_LOOKAHEAD_NEG` | 11 | `(?!...)` |
| `re.RTOK_BACKREF` | 12 | `\1` … `\9` / `\k<name>` |
| `re.RTOK_NONCAP` | 13 | `(?:...)` non-capturing group |

```vox
re.Regex r = new re.Regex("a+b");
Debug.log("tokens = ", r.tokens.size());       // 2: 'a+' and 'b'
Debug.log("first type = ", r.tokens[0].type);  // 1 (RTOK_CHAR)
```

## 6. Supported Syntax

### 6.1 Characters and Classes

| Syntax | Description |
| --- | --- |
| `abc` | Literals |
| `.` | Any character (UTF-8 aware, does not match newline) |
| `[abc]` / `[^abc]` | Character set / negated set |
| `[a-z]` | ASCII range |
| `[中-龥]` / `[\u4e00-\u9fa5]` | Unicode range expanded by code point |
| `\d` `\D` `\w` `\W` `\s` `\S` | Digit / word / whitespace classes and negations |
| `\n` `\t` `\r` `\0` | Control characters |
| `\uXXXX` | 4-digit hexadecimal code point |
| `\xHH` / `\u{1F600}` | Two-digit hex code point / braced variable-length Unicode code point (also inside character classes) |

### 6.2 Quantifiers

| Syntax | Description |
| --- | --- |
| `*` `+` `?` | 0+, 1+, 0 or 1 |
| `{n}` `{n,}` `{n,m}` | Exactly n, at least n, n to m |
| `*?` `+?` `??` `{n,m}?` | Lazy (shortest match) variants |

### 6.3 Anchors, Groups and Alternation

| Syntax | Description |
| --- | --- |
| `^` / `$` | Start / end of string |
| `\b` / `\B` | Word boundary / non-boundary |
| `(...)` | Capturing group |
| `(?<name>...)` | Named capturing group |
| `(?:...)` | Non-capturing group (uses no group number) |
| `\1` … `\9` | Numeric back references |
| `\k<name>` | Named back reference (the named group must already be defined) |
| `(?=...)` / `(?!...)` | Positive / negative lookahead (zero-width) |
| `a\|b` | Alternation, nestable |

### 6.4 Replacement Templates

| Syntax | Description |
| --- | --- |
| `$0` | Whole match |
| `$1` … `$9` | The n-th capture group |
| `${name}` | Named capture group |

```vox
re.Regex pair = new re.Regex("(\\w+)=(\\w+)");
Debug.log(pair.replaceAll("a=1, b=2", "$2:$1"));   // 1:a, 2:b
```

## 7. Unsupported Features and Limits

| Item | Note |
| --- | --- |
| Lookbehind `(?<=...)` `(?<!...)` | Not supported; construction raises `ValueException` explicitly |
| Atomic group `(?>...)` | Not supported; construction raises `ValueException` |
| Conditional groups `(?(...)...)` | Not supported; construction raises `ValueException` |
| `\p{L}`, POSIX classes | Not supported |
| `\w` `\d` `\s` | **ASCII only**; CJK characters are not word characters |
| `\b` | Treats the boundary between CJK and ASCII as a word boundary |
| Backtracking | Patterns such as `(a+)+b` can degrade exponentially |

## 8. Pitfalls

1. **Indices are character indices** — `find`, `Match.start` and `Match.end` count UTF-8 characters just like `string.size()`, not bytes. For example, matching `"好"` in `"你好"` gives `1`, while `byteSize()` is `6`.
2. **`search` only returns whether a match exists** — it returns no index; use `find` / `findMatches` when you need one. Matching itself is UTF-8 aware.
3. **Empty matches advance one byte** — `findMatches` / `replaceAll` copy one byte and continue so they cannot loop forever.
4. **Huge character classes are slow** — `[\u4e00-\u9fa5]` expands to twenty thousand code points at compile time and is expensive; narrow the range when possible.
5. **Double escaping** — in Vox source `"\\d"` is the regex `\d`, and `"\\u4e00"` is the regex `\u4e00`.
6. **`.` does not match newline** — use something like `[\s\S]` for multi-line content.
7. **Regex is not a parser** — use `Code.xml`, `Code.toml` and friends for structured formats.
