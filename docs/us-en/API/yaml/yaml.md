# YAML Configuration (yaml.v)

`Code.yaml` is a YAML-subset parser and serializer: it handles comments, nested maps, lists, lists of maps, scalars, quoted strings, and inline `[a, b]` / `{a: 1}` collections. Parsing produces a `YamlValue` tree that you read with `get` / `at` / `asString`. Multiple documents, anchors and block scalars (`|` / `>`) are not supported.

```vox
using Code;
using Code.yaml;
```

## 1. Minimal Example

```vox
using Code;
using Code.yaml;

yaml.YamlValue cfg = yaml.parse("name: vox\nage: 3\nserver:\n  host: localhost\n  port: 8080\nusers:\n  - name: alice\n    age: 30\n  - name: bob\n    age: 25");

Debug.log("name = ", cfg.get("name").asString());   // vox
Debug.log("age = ", cfg.get("age").asInt());         // 3
Debug.log("host = ", cfg.get("server").get("host").asString()); // localhost

yaml.YamlValue users = cfg.get("users");
int i = 0;
while (i < users.size()) {
    Debug.log("user = ", users.at(i).get("name").asString());
    i = i + 1;
}

// Build and serialize
yaml.YamlValue out = yaml.YamlValue.makeMap();
out.set("name", yaml.YamlValue.makeString("vox"));
yaml.YamlValue tags = yaml.YamlValue.makeList();
tags.add(yaml.YamlValue.makeString("lang"));
out.set("tags", tags);
Debug.log(yaml.stringify(out));
```

## 2. `yaml.YamlValue`

| `kind` | Type | Backing field |
| --- | --- | --- |
| `0` | null | — |
| `1` | bool | `b` |
| `2` | int | `i` (`int64`) |
| `3` | double | `d` |
| `4` | string | `s` |
| `5` | list | `lst` (`List<YamlValue>`) |
| `6` | map | `mp` (`Dict<string, YamlValue>`) |

| Type checks | Description |
| --- | --- |
| `isNull()` `isBool()` `isInt()` `isDouble()` | `true` for the matching kind |
| `isString()` `isList()` `isMap()` | `true` for the matching kind |

| Conversion | Rule |
| --- | --- |
| `asBool()` | Bools as-is; **non-zero ints are true**; anything else is `false` |
| `asInt()` | Ints as-is; doubles truncated; bools give `0` / `1`; others `0` |
| `asDouble()` | Doubles as-is; ints widened; others `0.0` |
| `asString()` | Strings give text; ints / doubles / bools converted; null gives `"null"`; **lists and maps give `""`** |

`asString()` turns null into the literal `"null"` and numbers into text, so check `isString()` when you only accept real strings.

| Access / mutation | Description |
| --- | --- |
| `get(string key)` | Map value by key; null when this is not a map or the key is absent |
| `has(string key)` | Whether the map contains the key |
| `at(int idx)` | List element; null when out of range or not a list |
| `size()` | Length of a list / map; **other kinds (including strings) give `0`** |
| `set(string key, YamlValue v)` | Write / overwrite a map key; **silently does nothing** when not a map |
| `add(YamlValue v)` | Append to a list; **silently does nothing** when not a list |
| `keys()` | All map keys (`List<string>`); empty when not a map |

```vox
yaml.YamlValue port = cfg.get("server").get("port");
if (port.isInt()) {
    Debug.log("port = ", port.asInt());
}
```

## 3. Building Values (Factories)

| Static method | Description |
| --- | --- |
| `YamlValue.makeNull()` | Fresh null |
| `YamlValue.makeBool(bool)` | Wrap a boolean |
| `YamlValue.makeInt(int64)` | Wrap an integer |
| `YamlValue.makeDouble(double)` | Wrap a double |
| `YamlValue.makeString(string)` | Wrap a string |
| `YamlValue.makeList()` | New empty list |
| `YamlValue.makeMap()` | New empty map |

```vox
yaml.YamlValue root = yaml.YamlValue.makeMap();
root.set("name", yaml.YamlValue.makeString("vox"));
root.set("age", yaml.YamlValue.makeInt(3));
```

## 4. Parsing and Serialization Entry Points

| Function | Description |
| --- | --- |
| `yaml.parse(string text)` | Parse YAML text and return the root value |
| `yaml.parseFile(File file)` | Read and parse a file; raises `FileNotFoundException` when missing |
| `new yaml.YamlParser(text).parse()` | Use the parser object directly; equivalent to `yaml.parse` |
| `yaml.stringify(YamlValue v)` | Same as `v.stringify()` with a 2-space indent |
| `yaml.stringifyCompact(YamlValue v)` | Same as `v.stringifyCompact()` with no indentation |
| `yaml.writeFile(File file, YamlValue v)` | Write YAML to a file |
| `yaml.writeFileCompact(File file, YamlValue v)` | Write compact YAML to a file |

## 5. Supported Syntax

| Syntax | Example |
| --- | --- |
| Comments | `# comment` (a `#` inside quotes is kept) |
| Maps | `key: value`, nestable |
| Lists | `- item`, nestable |
| Lists of maps | `- name: alice` followed by `age: 30` at the same indent |
| Scalars | `null` / `~`, `true` / `false`, integers, floats, plain strings |
| Double-quoted strings | `"a\nb"` with `\n \t \r \" \\` |
| Single-quoted strings | `'a\nb'`, no escape processing |
| Inline lists | `[a, b, c]`, nestable |
| Inline maps | `{a: 1, b: 2}` |

## 6. Limitations and Pitfalls

1. **The parser almost never complains** — malformed input usually yields an empty map or a skipped line instead of an exception. For example `a:1` (no space after the colon) makes the whole document empty; check `size()` after parsing.
2. **A space is required after the colon** — `key: value` is a mapping, `key:value` is not; the same applies inside inline maps.
3. **Indentation must use spaces** — the parser counts leading spaces only; a tab becomes content and breaks the nesting.
4. **`stringifyCompact()` is only safe for flat data** — it emits no indentation, so a nested map becomes the invalid YAML `server:\nhost: localhost`. Use `stringify()` for nested structures.
5. **The root should be a map or a list** — a bare scalar such as `hello` parses to an empty map, not a string.
6. **`get` is not a path lookup** — `cfg.get("server.host")` will not find a nested key; chain `get` calls.
7. **`size()` does not work on strings** — it returns `0`; use `.s.size()` or the string's own size method.
8. **Duplicate keys: last one wins** — both `set` and parsing overwrite silently.
9. **No multi-document, anchors, aliases or block scalars** — `---`, `&anchor`, `*alias`, `|` and `>` are not implemented.
10. **Number detection has limits** — `1e9` becomes a double, but `0x10` and `1_000` stay strings.
11. **Type mismatches return zero values silently** — `asInt()` on a string gives `0`; pair conversions with `isInt()`.
