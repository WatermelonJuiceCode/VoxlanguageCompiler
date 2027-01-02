# TOML Configuration (toml.v)

`Code.toml` is a small hand-written TOML reader: tables, arrays of tables, inline tables, dotted keys, strings, integers / floats, booleans and datetimes. Parsing produces a `TomlValue` tree that you walk with `get` / `at` / `asInt`. It can also write values back with `stringify()` / `writeFile()`.

```vox
using Code;
using Code.toml;
```

## 1. Minimal Example

```vox
using Code;
using Code.toml;

string src = "[server]\nhost = \"localhost\"\nport = 8080\n\n[server.tls]\nenabled = true\n\n[[users]]\nname = \"alice\"\n[[users]]\nname = \"bob\"\n";

toml.TomlValue cfg = toml.parse(src);

Debug.log("host = ", cfg.get("server").get("host").asString());   // localhost
Debug.log("port = ", cfg.get("server").get("port").asInt());      // 8080
Debug.log("tls = ", cfg.get("server").get("tls").get("enabled").asBool()); // true

toml.TomlValue users = cfg.get("users");
int i = 0;
while (i < users.size()) {
    Debug.log("user = ", users.at(i).get("name").asString());
    i = i + 1;
}
```

## 2. `toml.TomlValue`

Every value carries a `kind` field describing its type:

| `kind` | Type | Backing field |
| --- | --- | --- |
| `0` | null | — |
| `1` | bool | `b` |
| `2` | int | `i` (`int64`) |
| `3` | double | `d` |
| `4` | string | `s` |
| `5` | array | `arr` (`List<TomlValue>`) |
| `6` | table | `tbl` (`Dict<string, TomlValue>`) |
| `7` | datetime | `s` (raw ISO text) |

| Type check | Value access |
| --- | --- |
| `isNull()` `isBool()` `isInt()` `isDouble()` | `true` for the matching kind |
| `isString()` `isArray()` `isTable()` `isDateTime()` | `true` for the matching kind |
| `asBool()` | Non-bools give `false` |
| `asInt()` | Ints returned as-is; doubles **truncated**; everything else `0` |
| `asDouble()` | Doubles as-is; ints widened; everything else `0.0` |
| `asString()` | Strings and datetimes give text; everything else `""` |
| `_string_()` | Readable text: `null`, `true`, numbers, strings, `[array]`, `{table}` |

Accessors are permissive: on a type mismatch they return a zero value instead of throwing, so check `isXxx()` first or be sure the key exists.

| Access method | Description |
| --- | --- |
| `get(string key)` | Child value by key; null if this is not a table or the key is missing |
| `has(string key)` | True when this table contains the key |
| `at(int idx)` | Array element by index; null when out of range |
| `size()` | Length of an array, table or string; `0` for other kinds |

```vox
toml.TomlValue port = cfg.get("server").get("port");
if (port.isInt()) {
    Debug.log("port = ", port.asInt());
}
```

## 3. Building Values (Factories)

| Static method | Description |
| --- | --- |
| `TomlValue.makeNull()` | Fresh null |
| `TomlValue.makeBool(bool)` | Wrap a boolean |
| `TomlValue.makeInt(int64)` | Wrap an integer |
| `TomlValue.makeDouble(double)` | Wrap a double |
| `TomlValue.makeString(string)` | Wrap a string |
| `TomlValue.makeArray()` | New empty array |
| `TomlValue.makeTable()` | New empty table |
| `TomlValue.makeDateTime(string iso)` | Wrap ISO datetime text |

```vox
toml.TomlValue root = toml.TomlValue.makeTable();
root.tbl.add("name", toml.TomlValue.makeString("vox"));

toml.TomlValue nums = toml.TomlValue.makeArray();
nums.arr.add(toml.TomlValue.makeInt(1));
nums.arr.add(toml.TomlValue.makeInt(2));
root.tbl.add("nums", nums);

Debug.log(root.get("name")._string_());
```

## 4. Parsing Entry Points

| Function | Description |
| --- | --- |
| `toml.parse(string text)` | Parse TOML text and return the root table |
| `toml.parseFile(File file)` | Read and parse a file; raises `FileNotFoundException` when missing |
| `new toml.TomlParser(text).parse()` | Use the parser object directly; syntax errors raise `ValueException` |

```vox
toml.TomlValue cfg = toml.parseFile(new File("./config.toml"));
Debug.log("keys = ", cfg.size());
```

Syntax errors raise `ValueException` with a `TOML:` prefix, for example `TOML: expected '=' after key` or `TOML: duplicate key 'port'`.

### 4.1 Serialization and Writing Files

| Function | Description |
|---|---|
| `v.stringify()` | Serialize a root `TomlValue` table to TOML text; one top-level key per line, nested tables/arrays inline |
| `toml.stringify(v)` | Equivalent to `v.stringify()` |
| `toml.writeFile(File file, TomlValue v)` | Write TOML text to a file (overwrites; does not create a missing directory) |

```vox
toml.TomlValue cfg = toml.parse("[server]\nport = 8080\n");
Debug.log(cfg.stringify());
File outFile = new File("./copy.toml");
toml.writeFile(outFile, cfg);
```

Top-level key order follows the `Dict` and need not match the source. A null `TomlValue` (`kind == 0`) has no TOML representation and raises `ValueException` when serialized; a non-table root also raises. Non-bare keys are quoted. Nested tables and arrays of tables are written as inline `{ ... }` / `[ ... ]` and round-trip through `toml.parse`.

## 5. Supported Syntax

| Syntax | Example |
| --- | --- |
| Tables | `[server]`, `[server.tls]` |
| Arrays of tables | `[[users]]` |
| Dotted keys | `server.host = "localhost"` |
| Basic strings | `"hello\nworld"` with `\n \t \r \" \\ \b \f \uXXXX` |
| Literal strings | `'C:\path\no\escape'` |
| Multiline strings | `"""..."""`, `'''...'''` (the first newline is swallowed) |
| Integers | `42`, `-7`, `1_000_000` |
| Floats | `3.14`, `1e9`, `2.5e-3` |
| Booleans | `true` / `false` |
| Arrays | `[1, 2, 3]`, multiline and nested |
| Inline tables | `{ host = "a", port = 80 }` |
| Datetimes | `2026-11-28T10:30:00Z`, `2026-11-28`, `10:30:00` |
| Comments | `# comment` |

## 6. Limitations and Pitfalls

1. **Written format** — `stringify` / `writeFile` use inline tables/arrays; top-level key order follows `Dict`, and original comments/layout are not preserved.
2. **Datetimes are just text** — the parser only recognises the shape, stores the original text in `s` with `kind == 7`, and never validates or decomposes it. Hand it to `Code.time` if you need calendar math.
3. **Special floats and radix integers** — `inf` / `nan` (with optional sign) and `0x1F`, `0o17`, `0b1010` integer literals are supported.
4. **`get` is not a path lookup** — `cfg.get("server.host")` will not find a nested key; write `cfg.get("server").get("host")`.
5. **Duplicate keys throw** — redefining a key in the same table raises `ValueException`, stricter than some lenient implementations.
6. **Arrays may be heterogeneous** — `[1, "two", true]` parses fine, so inspect `kind` / `isXxx()` per element.
7. **Type mismatches return zero values silently** — `asInt()` on a string gives `0`, which can hide a config mistake; pair it with `isInt()`.
8. **Integer overflow** — very large integers go through `toInt64()`; values outside `int64` are unreliable.
9. **Key restrictions** — bare keys allow only `A-Z a-z 0-9 _ -`; quote anything else.
