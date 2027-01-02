# Regular Expression Example Code

This page demonstrates `Code.re` with runnable Vox examples: compiling a regex, matching, searching, capturing groups, replacing, and inspecting compiled tokens. See [re.md](./re.md) for the full syntax reference.

## Imports

```vox
using Code;
using Code.re;
```

Call through the `re.` prefix, for example `re.Regex`, `re.Match`, `re.find(...)`, or `re.RTOK_CHAR`. Every code block below includes both imports and can be copied and run on its own.

> **Escaping reminder**: a Vox string processes `\` first, so a regex `\d` must be written as `\\d`, `\w` as `\\w`, and `\u4e00` as `\\u4e00`. Write a double quote inside the pattern as `\"`.

## 1. Minimal Runnable Example

```vox
using Code;
using Code.re;

re.Regex digits = new re.Regex("\\d+");

Debug.log("full = ", digits.fullMatch("12345"));          // true
Debug.log("search = ", digits.search("a1b22"));           // true
Debug.log("find = ", digits.find("a1b22"));               // 1: character index
Debug.log("count = ", digits.findAll("a1b22c333").size()); // 3
Debug.log("replace = ", digits.replaceAll("a1b22", "#"));  // a#b#

// Named capture groups
re.Regex date = new re.Regex("(?<y>\\d{4})-(?<m>\\d{2})-(?<d>\\d{2})");
FinalList<re.Match> ms = date.findMatches("2026-11-28");
if (ms.size() > 0) {
    Debug.log("year = ", ms[0].named["y"]);      // 2026
    Debug.log("month = ", ms[0].named["m"]);     // 11
    Debug.log("whole = ", ms[0].groups[0]);      // 2026-11-28
}
```

> **Index units**: the public `find` / `Match.start` / `Match.end` in `re.v` use **UTF-8 character indices** (the same unit as `string.size()`). The source converts internal byte positions with `_charIndex()`; for example `new re.Regex("好").find("你好")` returns 1, while `"你好".byteSize()` is 6. The API docs now describe these as character indices.

## 2. `re.Regex`: Pattern, Group Count, and Compilation Result

`Regex` compiles the pattern immediately on construction and can then be reused. Its `pattern`, `tokens`, and `groupCount` fields are public.

```vox
using Code;
using Code.re;

re.Regex pair = new re.Regex("(?<key>\\w+)=(?<value>\\w+)");

Debug.log(pair.pattern);      // (?<key>\w+)=(?<value>\w+)
Debug.log(pair.groupCount);   // 2: number of capture groups (not counting group 0)
Debug.log(pair.tokens.size()); // number of compiled tokens

// Compile once, match many times; do not create a new Regex inside a loop
FinalList<string> inputs = ["a=1", "b=2", "c=3"];
foreach (string input; input in inputs) {
    Debug.log(input, string(pair.fullMatch(input))); // true true true
}
```

## 3. Matching and Searching: `fullMatch`, `search`, `find`, `findMatches`, `findAll`

```vox
using Code;
using Code.re;

re.Regex word = new re.Regex("[a-z]+");

Debug.log(word.fullMatch("hello"));    // true: the whole string matches
Debug.log(word.fullMatch("hello1"));   // false: extra characters remain
Debug.log(word.search("123abc456"));   // true: a match exists somewhere
Debug.log(word.find("123abc456"));     // 3: starting character index of the first match
Debug.log(word.find("123"));           // -1: no match

FinalList<re.Match> matches = word.findMatches("one two three");
FinalList<string> found = word.findAll("one two three");
Debug.log(matches.size());             // 3
Debug.log(found.size());               // 3
foreach (string s; s in found) {
    Debug.log("found = ", s);
}
foreach (re.Match m; m in matches) {
    Debug.log(m.start, m.end, m.groups[0]);
}
```

- `fullMatch(s)` requires the whole string to match; `search(s)` returns `true` if a match exists anywhere.
- `find(s)` returns the starting character index of the first match, or `-1` when there is none.
- `findMatches(s)` returns all `Match` objects with groups and positions; `findAll(s)` returns only the matched text.

## 4. Replacing and Templates: `replaceAll`, `replaceFirst`

```vox
using Code;
using Code.re;

re.Regex pair = new re.Regex("(\\w+)=(\\w+)");
Debug.log(pair.replaceAll("a=1, b=2", "$2:$1"));    // 1:a, 2:b
Debug.log(pair.replaceFirst("a=1, b=2", "$2:$1"));  // 1:a, b=2

re.Regex date = new re.Regex("(?<y>\\d{4})-(?<m>\\d{2})-(?<d>\\d{2})");
Debug.log(date.replaceAll("2026-11-28", "${y}/${m}/${d}")); // 2026/11/28

re.Regex digits = new re.Regex("\\d+");
Debug.log(digits.replaceAll("a1b22", "[$0]"));      // a[1]b[22]: $0 is the whole match
```

Replacement templates support `$0` (whole match), `$1` … `$9` (group n), and `${name}` (named group). `replaceAll` replaces every match; `replaceFirst` replaces only the first one.

## 5. `re.Match`: Positions, Groups, and Named Groups

A match is a `Match`: `start` / `end` are character indices (`end` is exclusive), `groups[0]` is the whole match, `groups[1..]` are capture groups, and `named` maps group names to their text.

```vox
using Code;
using Code.re;

re.Regex kv = new re.Regex("(?<key>\\w+)=(?<value>\\w+)");
FinalList<re.Match> all = kv.findMatches("a=1, b=2");

Debug.log(all.size()); // 2
foreach (re.Match m; m in all) {
    int begin = m.start;
    int end = m.end;
    string whole = m.groups[0];
    string key = m.groups[1];
    string value = m.groups[2];
    string namedKey = m.named["key"];
    string namedValue = m.named["value"];
    Debug.log(begin, end, whole, key, value, namedKey, namedValue);
}

// Optional groups that did not participate in the match are empty strings in groups
re.Regex optional = new re.Regex("([a-z]+)(\\d+)?");
FinalList<re.Match> oms = optional.findMatches("abc");
if (oms.size() > 0) {
    Debug.log("[" + oms[0].groups[2] + "]"); // []
}

// new re.Match() yields an empty match at position 0
re.Match empty = new re.Match();
Debug.log(empty.start, empty.end);            // 0 0
Debug.log(empty.groups.size(), empty.named.size()); // 0 0
```

Like `Regex.find`, `Match.start` / `Match.end` are character indices; `end` points just past the matched text.

## 6. One-shot Convenience Functions

```vox
using Code;
using Code.re;

Debug.log(re.fullMatch("\\d+", "12345"));  // true
Debug.log(re.search("\\d+", "a1b22"));    // true
Debug.log(re.find("\\d+", "a1b22"));      // 1: character index
FinalList<string> found = re.findAll("\\d+", "a1b22c333");
FinalList<re.Match> matches = re.findMatches("\\d+", "a1b22c333");
Debug.log(found.size(), matches.size());  // 3 3
Debug.log(re.replaceAll("\\d+", "a1b22", "#"));    // a#b#
Debug.log(re.replaceFirst("\\d+", "a1b22", "#"));  // a#b22

foreach (string s; s in found) {
    Debug.log("match = ", s);
}
foreach (re.Match m; m in matches) {
    Debug.log(m.groups[0]);
}
```

Each of these functions compiles the pattern again on every call, which suits one-off scripts; create and reuse a `Regex` object when the same pattern is used repeatedly.

## 7. `re.RToken` and the `RTOK_*` Constants

`Regex.tokens` is the compiled token tree. All `RToken` fields are public, useful for debugging patterns or writing syntax tools; normally you do not construct tokens by hand.

```vox
using Code;
using Code.re;

re.Regex r = new re.Regex("(?<word>[a-z]+)-\\d+");
Debug.log(r.tokens.size()); // number of top-level compiled tokens

foreach (re.RToken token; token in r.tokens) {
    int kind = token.type;
    char single = token.ch;
    string chars = token.chars;
    bool negate = token.negate;
    int minRep = token.minRep;
    int maxRep = token.maxRep;
    int groupIdx = token.groupIdx;
    List<re.RToken> children = token.children;
    bool lazy = token.lazy;

    Debug.log(string(kind) + " ch=" + string(single) + " chars=" + chars
        + " negate=" + string(negate) + " rep=" + string(minRep) + ".." + string(maxRep)
        + " group=" + string(groupIdx) + " children=" + string(children.size())
        + " lazy=" + string(lazy));
}

// The RTOK_* constant values match the API reference and can be compared with token.type
FinalList<int> tokenKinds = [
    re.RTOK_CHAR, re.RTOK_ANY, re.RTOK_CLASS, re.RTOK_ANCHOR_S,
    re.RTOK_ANCHOR_E, re.RTOK_GROUP, re.RTOK_WORDB, re.RTOK_ALT,
    re.RTOK_SEQ, re.RTOK_LOOKAHEAD_POS, re.RTOK_LOOKAHEAD_NEG, re.RTOK_BACKREF
];
Debug.log(tokenKinds.size()); // 12

re.Regex anyChar = new re.Regex("a.c");
foreach (re.RToken token; token in anyChar.tokens) {
    if (token.type == re.RTOK_CHAR)  { Debug.log("char token"); }
    if (token.type == re.RTOK_ANY)   { Debug.log("any token"); }
}

re.Regex digits = new re.Regex("\\d+");
foreach (re.RToken token; token in digits.tokens) {
    if (token.type == re.RTOK_CLASS) { Debug.log("class chars = ", token.chars); }
}
```

Constant-to-syntax mapping: `RTOK_CHAR` literal character, `RTOK_ANY` `.`, `RTOK_CLASS` character class, `RTOK_ANCHOR_S` `^`, `RTOK_ANCHOR_E` `$`, `RTOK_GROUP` group, `RTOK_WORDB` `\b` / `\B`, `RTOK_ALT` alternation, `RTOK_SEQ` a sequence inside an alternation, `RTOK_LOOKAHEAD_POS` / `RTOK_LOOKAHEAD_NEG` positive / negative lookahead, `RTOK_BACKREF` backreference.

## Summary

### Typical Workflow

1. **Compile once**: `re.Regex r = new re.Regex(pattern);` and reuse the object across loop iterations.
2. **Test/locate**: `fullMatch(s)` for the whole string, `search(s)` for existence, `find(s)` for the first starting index (or -1).
3. **Get all matches**: `findMatches(s)` for `Match` objects with `start` / `end` / `groups` / `named`; `findAll(s)` when you only need the text.
4. **Replace**: `replaceAll(s, replacement)` or `replaceFirst(s, replacement)`; use `$0`, `$1`, `${name}` in the template.
5. **Inspect the compiled pattern**: read `RToken` fields in `r.tokens` and compare `type` with the `RTOK_*` constants.
6. **One-off calls**: top-level `re.fullMatch` / `re.search` / `re.find` / `re.findAll` / `re.findMatches` / `re.replaceAll` / `re.replaceFirst`.

### Choosing an API

- **Reuse one pattern** with `Regex` instance methods; **use it once** with the top-level functions.
- **Validate the whole string** with `fullMatch`; **just ask whether it exists** with `search`; **need the position** with `find`; **need all results** with `findMatches` / `findAll`.
- **Replace only the first** with `replaceFirst`; **replace everything** with `replaceAll`.
- **Inspect groups** through `Match.groups` / `Match.named` from `findMatches`; that carries more information than `findAll`.
- **Inspect compilation** through `Regex.tokens`, `Regex.groupCount`, `Regex.pattern`, the `RToken` fields, and the `RTOK_*` constants.

### Notes and Format Limits

- **Indices are character indices**: `find` / `Match.start` / `Match.end` match `string.size()`, not `byteSize()`. The API reference now describes these as character indices.
- **Patterns need double escaping**: write `\\d` in a Vox string to get regex `\d`.
- **`\w`, `\d`, `\s` are ASCII-only**: Chinese characters are not word characters, and `\b` treats a boundary between Chinese and ASCII as a word boundary.
- **`.` does not match newlines by default**: use something like `[\s\S]` when matching across lines.
- **Huge character classes are slow**: `[\u4e00-\u9fa5]` / `[中-龥]` expand to over twenty thousand code points and make construction and matching noticeably slower.
- **Backtracking can blow up**: patterns such as `(a+)+b` may slow down exponentially; watch the input size.
- **Empty matches advance one byte**: `findMatches` / `replaceAll` advance past zero-width matches to avoid infinite loops.
- **Unsupported**: lookbehind, atomic groups, conditional groups and Unicode properties. `(?<=...)`, `(?>...)`, `(?(...)...)` and `\p{L}` are not implemented; lookbehind/atomic/conditional groups now raise explicitly. Non-capturing groups `(?:...)` and named backreferences `\k<name>` are supported.
- **Unicode escapes**: `\uXXXX`, `\x41` and `\u{1F600}` are supported, inside and outside character classes.
- **Regular expressions are not parsers**: for XML / HTML / configuration syntax, use `Code.xml` / `Code.toml` and friends.
