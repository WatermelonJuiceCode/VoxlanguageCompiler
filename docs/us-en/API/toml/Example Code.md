# TOML Example Code

This page demonstrates `Code.toml` with runnable Vox examples. TOML text becomes a `TomlValue` tree queried with `get` / `at` and the `asXxx()` accessors, and can be written back with `stringify` / `writeFile`. See [toml.md](./toml.md) for signatures and detailed rules.

## Imports

```vox
using Code;
using Code.toml;
```

Call through the `toml.` prefix, for example `toml.parse(...)`, `toml.TomlValue`, or `toml.TomlParser`. Every code block below includes both imports and can be copied and run on its own.

## 1. Minimal Runnable Example

```vox
using Code;
using Code.toml;

string src = "[server]\nhost = \"localhost\"\nport = 8080\n\n[server.tls]\nenabled = true\n\n[[users]]\nname = \"alice\"\n[[users]]\nname = \"bob\"\n";

toml.TomlValue cfg = toml.parse(src);

Debug.log("host = ", cfg.get("server").get("host").asString());             // localhost
Debug.log("port = ", cfg.get("server").get("port").asInt());               // 8080
Debug.log("tls = ", cfg.get("server").get("tls").get("enabled").asBool()); // true

toml.TomlValue users = cfg.get("users");
int i = 0;
while (i < users.size()) {
    Debug.log("user = ", users.at(i).get("name").asString());
    i = i + 1;
}
```

An array-of-tables such as `[[users]]` becomes an array, so iterate it with `size()` and `at(i)`. Plain tables are reached key by key with `get(key)`.

## 2. Type Checks

TOML values have eight kinds. Checking first lets you distinguish "the config really says 0" from "wrong type / missing key".

```vox
using Code;
using Code.toml;

string src = "flag = true\ncount = 3\nratio = 1.5\nname = \"vox\"\nwhen = 2026-11-28T10:30:00Z\nnums = [1, 2]\n\n[server]\nhost = \"localhost\"\n";
toml.TomlValue root = toml.parse(src);

if (root.isTable())                          { Debug.log("root is table"); }
if (root.get("flag").isBool())               { Debug.log("flag is bool"); }
if (root.get("count").isInt())               { Debug.log("count is int"); }
if (root.get("ratio").isDouble())            { Debug.log("ratio is double"); }
if (root.get("name").isString())             { Debug.log("name is string"); }
if (root.get("when").isDateTime())           { Debug.log("when is datetime"); }
if (root.get("nums").isArray())              { Debug.log("nums is array"); }
if (root.get("missing").isNull())            { Debug.log("missing is null"); }
```

The numeric `kind` values are: 0=null, 1=bool, 2=int, 3=double, 4=string, 5=array, 6=table, 7=datetime.

## 3. Typed Conversions and Readable Text

```vox
using Code;
using Code.toml;

string src = "flag = true\ncount = 7\nratio = 1.9\nlabel = \"vox\"\nwhen = 2026-11-28T10:30:00Z\nnums = [1, 2]\n\n[server]\nhost = \"localhost\"\n";
toml.TomlValue root = toml.parse(src);

bool flag = root.get("flag").asBool();
bool missingFlag = root.get("missing").asBool();   // false: anything that is not a bool gives false
int64 count = root.get("count").asInt();           // 7
int64 truncated = root.get("ratio").asInt();       // 1: double truncated
double ratio = root.get("ratio").asDouble();       // 1.9
double fromCount = root.get("count").asDouble();   // 7.0
string label = root.get("label").asString();       // vox
string when = root.get("when").asString();         // datetime returns its ISO text unchanged
int64 mismatch = root.get("label").asInt();        // 0: wrong type gives a zero value

Debug.log(flag, missingFlag);
Debug.log(count, truncated, ratio, fromCount);
Debug.log(label, when, mismatch);

// _string_() is the printable form: null, true/false, numbers, strings, [array], {table}
Debug.log(root.get("flag")._string_());    // true
Debug.log(root.get("count")._string_());   // 7
Debug.log(root.get("label")._string_());   // vox
Debug.log(root.get("nums")._string_());    // [array]
Debug.log(root.get("server")._string_());  // {table}
Debug.log(root.get("missing")._string_()); // null
```

All `asXxx()` accessors are lenient: a type mismatch returns a zero value instead of throwing. `asString()` returns text only for string and datetime, and `""` for ints, doubles and bools. `asInt()` merely truncates a double.

## 4. Accessing Tables and Arrays

```vox
using Code;
using Code.toml;

string src = "[server]\nhost = \"localhost\"\nport = 8080\n\n[[users]]\nname = \"alice\"\n[[users]]\nname = \"bob\"\n";
toml.TomlValue cfg = toml.parse(src);
toml.TomlValue server = cfg.get("server");

Debug.log(server.has("host"));                   // true
Debug.log(server.has("missing"));                // false
Debug.log(server.get("host").asString());        // localhost
Debug.log(server.get("missing").isNull());       // true
Debug.log(server.size());                        // 2: number of keys in the table
Debug.log(server.get("host").size());            // 5: string length

toml.TomlValue users = cfg.get("users");
Debug.log(users.size());                         // 2: length of the table array
int i = 0;
while (i < users.size()) {
    Debug.log(users.at(i).get("name").asString());
    i = i + 1;
}
Debug.log(users.at(99).isNull());                // true: out of range yields null
```

`get` searches only the current table; it does not understand a dotted path such as `server.host`. Walk nested tables with `cfg.get("server").get("host")`.

## 5. Building `TomlValue` With Factories

These factories let you assemble a `TomlValue` tree in memory, serialize it with `stringify` / `writeFile`, or continue typed processing.

```vox
using Code;
using Code.toml;

toml.TomlValue root = toml.TomlValue.makeTable();
root.tbl.add("name", toml.TomlValue.makeString("vox"));
root.tbl.add("enabled", toml.TomlValue.makeBool(true));
root.tbl.add("count", toml.TomlValue.makeInt(3));
root.tbl.add("ratio", toml.TomlValue.makeDouble(0.75));
root.tbl.add("when", toml.TomlValue.makeDateTime("2026-11-28T10:30:00Z"));
root.tbl.add("nothing", toml.TomlValue.makeNull());

toml.TomlValue nums = toml.TomlValue.makeArray();
nums.arr.add(toml.TomlValue.makeInt(1));
nums.arr.add(toml.TomlValue.makeInt(2));
root.tbl.add("nums", nums);

Debug.log(root.get("name").asString());    // vox
Debug.log(root.get("nums").at(1).asInt()); // 2
Debug.log(root.get("when").isDateTime());  // true
Debug.log(root.get("name")._string_());    // vox
```

- A table stores members in its `tbl` field (`Dict<string, TomlValue>`); an array stores items in its `arr` field (`List<TomlValue>`).
- `makeDateTime` only wraps the ISO text; it does not validate the date.

## 6. Parse Entry Points: `parse`, `parseFile`, and `TomlParser`

```vox
using Code;
using Code.toml;

// Top-level parse: parse text directly.
toml.TomlValue fromText = toml.parse("name = \"vox\"\ncount = 2\n");
Debug.log(fromText.get("name").asString()); // vox

// Manual parser: syntax errors raise ValueException with a TOML: prefix.
toml.TomlParser parser = new toml.TomlParser("title = \"manual\"\ncount = 2\n");
toml.TomlValue doc = parser.parse();
Debug.log(doc.get("title").asString()); // manual
Debug.log(doc.get("count").asInt());    // 2

// The example input file must exist; parseFile raises FileNotFoundException otherwise.
File configFile = new File("./demo/config.toml");
toml.TomlValue fromFile = toml.parseFile(configFile);
Debug.log(fromFile.size());             // number of keys in the root table
```

## Summary

### Typical Workflow

1. **Load**: `toml.parse(text)` for a string, `toml.parseFile(file)` for a file, or `new toml.TomlParser(text).parse()` to own the parser.
2. **Navigate**: the root is a table. Enter subtables with `get("server")`; iterate arrays of tables with `size()` + `at(i)` and confirm keys with `has(key)`.
3. **Read values**: check with `isBool()` / `isInt()` / `isDouble()` / `isString()` / `isDateTime()` / `isArray()` / `isTable()` before `asBool()` / `asInt()` / `asDouble()` / `asString()`.
4. **Build values**: start from `TomlValue.makeTable()` / `makeArray()` and the other factories, then fill `tbl` / `arr`, and serialize with `stringify` / `writeFile`.

### Choosing an API

- **Parse text** with `toml.parse`; **parse a file** with `toml.parseFile`; **own the parser** with `TomlParser.parse`.
- **Table member** with `get`, **key existence** with `has`; **array item** with `at`, **length** with `size`.
- **Lenient value extraction** with `asBool()` / `asInt()` / `asDouble()` / `asString()`; **printable text** with `_string_()`.
- **Create in-memory values** with `TomlValue.makeNull()`, `makeBool(bool)`, `makeInt(int64)`, `makeDouble(double)`, `makeString(string)`, `makeArray()`, `makeTable()`, or `makeDateTime(string iso)`.

### Notes and Format Limits

- **Writing**: `stringify` / `writeFile` use inline tables and arrays; original comments, layout and top-level key order are not preserved.
- **Datetimes are strings**: parsing only recognizes the shape and stores the original in the `s` field with `kind == 7`; it does not validate the date or split it into parts.
- **Special floats and base prefixes**: `inf` / `nan` and `0x1F`, `0o17`, `0b1010` integer literals are supported.
- **`get` is not a path lookup**: `cfg.get("server.host")` finds nothing; walk `cfg.get("server").get("host")`.
- **Duplicate keys raise**: redefining a key in the same table raises `ValueException` with a `TOML:` prefix.
- **Arrays may be heterogeneous**: `[1, "two", true]` parses; check `kind` / `isXxx()` per item when traversing.
- **Type mismatch silently yields zero**: `asInt()` on a string returns 0; pair it with `isInt()`.
- **Integer overflow**: conversion of huge integers outside `int64` is unreliable.
- **Bare keys are limited**: only `A-Z a-z 0-9 _ -` are allowed; quote other keys.
