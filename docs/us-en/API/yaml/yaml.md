# YAML Configuration (yaml.v)

`Code.yaml` is a YAML-subset parser and serializer: it handles comments, nested maps, lists, lists of maps, scalars, quoted strings, and inline `[a, b]` / `{a: 1}` collections. Parsing produces a `YamlValue` tree that you read with `get` / `at` / `asString`. Multiple documents (`parseAll`), block scalars (`|` / `>`) and anchors/aliases (`&anchor` / `*alias`) are supported; merge keys (`<<`) are not, and serialization emits expanded values.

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
| `size()` | Length of a list / map / string; other kinds give `0` |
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
| `yaml.parse(string text)` | Parse YAML text and return the first document root |
| `yaml.parseAll(string text)` | Parse all documents separated by a line containing `---` / `...`; returns `FinalList<YamlValue>` |
| `yaml.parseFile(File file)` | Read and parse the first document; raises `FileNotFoundException` when missing |
| `yaml.parseAllFile(File file)` | Read a file and parse all documents |
| `new yaml.YamlParser(text).parse()` | Use the parser object directly; equivalent to `yaml.parse` |
| `yaml.stringify(YamlValue v)` | Same as `v.stringify()` with a 2-space indent |
| `yaml.stringifyCompact(YamlValue v)` | Same as `v.stringifyCompact()`: single-line flow collections `[...]` / `{...}` |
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
| Document separators | A line containing only `---` / `...`; `parseAll` returns multiple documents |
| Block scalars | `|` keeps newlines, `>` folds them; `|+` / `|-` / `>+` / `>-` control chomping |
| Anchors / aliases | `key: &name value`, `key: *name`, list/nested anchors; aliases reuse the same `YamlValue` object |

## 6. Limitations and Pitfalls

1. **Malformed input raises** — a map line without `key: value`, duplicate keys, tab indentation and a multi-line bare scalar raise `ValueException`.
2. **A space is required after the colon** — `key: value` is a mapping, `key:value` is not; the same applies inside inline maps.
3. **Indentation must use spaces** — tabs cannot be used for indentation and raise `ValueException`.
4. **Compact output uses flow collections** — `stringifyCompact()` emits single-line `[...]` / `{...}`; nested structures remain valid YAML and can be read back by `yaml.parse`.
5. **Root values** — flow collections, maps, lists and a bare scalar such as `hello` are supported.
6. **`get` is not a path lookup** — `cfg.get("server.host")` will not find a nested key; chain `get` calls.
7. **`size()` works on strings** — it returns the string byte length (same as `.s.size()`).
8. **Duplicate keys raise** — defining the same key twice in one mapping raises `ValueException`; `set` can still overwrite an existing key.
9. **Anchors, aliases and merge keys** — `&anchor` / `*alias` work for scalars, maps, lists, flow collections and maps in lists; unknown aliases raise `ValueException`. YAML merge keys (`<<`) are not implemented, and `stringify` emits expanded values rather than anchor/alias syntax.
10. **Number detection has limits** — `1e9` becomes a double, but `0x10` and `1_000` stay strings.
11. **Type mismatches return zero values silently** — `asInt()` on a string gives `0`; pair conversions with `isInt()`.
