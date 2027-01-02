# YAML Example Code

This page demonstrates parsing, querying, editing and serializing with `Code.yaml` using runnable Vox examples. It implements a subset of YAML; see [yaml.md](./yaml.md) for detailed rules.

## Imports

```vox
using Code;
using Code.yaml;
```

Call through the `yaml.` prefix, for example `yaml.parse(...)`, `yaml.YamlValue`, or `yaml.stringify(...)`. Every code block below includes both imports and can be copied and run on its own.

## 1. Minimal Runnable Example

```vox
using Code;
using Code.yaml;

yaml.YamlValue cfg = yaml.parse("name: vox\nage: 3\nserver:\n  host: localhost\n  port: 8080\nusers:\n  - name: alice\n    age: 30\n  - name: bob\n    age: 25");

Debug.log("name = ", cfg.get("name").asString());                  // vox
Debug.log("age = ", cfg.get("age").asInt());                      // 3
Debug.log("host = ", cfg.get("server").get("host").asString());   // localhost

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

## 2. Type Checks

```vox
using Code;
using Code.yaml;

string src = "name: vox\nage: 3\nratio: 1.5\nenabled: true\nmissing: ~\ntags:\n  - lang\n  - docs\nserver:\n  host: localhost\n";
yaml.YamlValue root = yaml.parse(src);

if (root.isMap())                          { Debug.log("root is map"); }
if (root.get("name").isString())           { Debug.log("name is string"); }
if (root.get("age").isInt())               { Debug.log("age is int"); }
if (root.get("ratio").isDouble())          { Debug.log("ratio is double"); }
if (root.get("enabled").isBool())          { Debug.log("enabled is bool"); }
if (root.get("tags").isList())             { Debug.log("tags is list"); }
if (root.get("missing").isNull())          { Debug.log("missing is null"); }
if (root.get("server").isMap())            { Debug.log("server is map"); }
```

`kind` values: 0=null, 1=bool, 2=int, 3=double, 4=string, 5=list, 6=map.

## 3. Typed Conversions

```vox
using Code;
using Code.yaml;

string src = "name: vox\nage: 3\nratio: 1.5\nenabled: true\nmissing: ~\ntags:\n  - lang\n";
yaml.YamlValue root = yaml.parse(src);

bool enabled = root.get("enabled").asBool();
bool truthyAge = root.get("age").asBool();          // true: a non-zero int counts as true
bool missingBool = root.get("missing").asBool();    // false
int64 age = root.get("age").asInt();                // 3
int64 truncated = root.get("ratio").asInt();        // 1: double truncated
int64 fromBool = root.get("enabled").asInt();       // 1
double ratio = root.get("ratio").asDouble();        // 1.5
double fromAge = root.get("age").asDouble();        // 3.0
string name = root.get("name").asString();          // vox
string ageText = root.get("age").asString();        // 3
string floatText = root.get("ratio").asString();    // 1.5
string boolText = root.get("enabled").asString();   // true
string nullText = root.get("missing").asString();   // null: null also becomes text
string tagsText = root.get("tags").asString();      // "": list / map return empty text

Debug.log(enabled, truthyAge, missingBool);
Debug.log(age, truncated, fromBool);
Debug.log(ratio, fromAge);
Debug.log(name, ageText, floatText, boolText, nullText, tagsText);
```

Note that `asString()` turns null into the string `"null"` and also converts numbers and bools to text. If you only want real strings, check `isString()` first.

## 4. Accessing Maps and Lists

```vox
using Code;
using Code.yaml;

string src = "server:\n  host: localhost\n  port: 8080\nusers:\n  - alice\n  - bob\n";
yaml.YamlValue root = yaml.parse(src);
yaml.YamlValue server = root.get("server");

Debug.log(server.has("host"));                    // true
Debug.log(server.has("missing"));                 // false
Debug.log(server.size());                         // 2: number of map members
Debug.log(server.get("port").asInt());            // 8080
Debug.log(server.get("missing").isNull());        // true

List<string> names = server.keys();
Debug.log(names.size());                          // 2
foreach (string k; k in names) {
    Debug.log("key = ", k);
}

yaml.YamlValue users = root.get("users");
Debug.log(users.size());                          // 2: list length
int i = 0;
while (i < users.size()) {
    Debug.log(users.at(i).asString());
    i = i + 1;
}
Debug.log(users.at(99).isNull());                 // true: out of range yields null
Debug.log(root.get("server.host").isNull());      // true: get is not a dotted-path lookup
Debug.log(root.get("name").size());               // 0: size() of a string is also 0
```

## 5. Building, Editing, and Factories

```vox
using Code;
using Code.yaml;

yaml.YamlValue root = yaml.YamlValue.makeMap();
root.set("name", yaml.YamlValue.makeString("vox"));
root.set("age", yaml.YamlValue.makeInt(3));
root.set("ratio", yaml.YamlValue.makeDouble(0.75));
root.set("enabled", yaml.YamlValue.makeBool(true));
root.set("note", yaml.YamlValue.makeNull());

yaml.YamlValue tags = yaml.YamlValue.makeList();
tags.add(yaml.YamlValue.makeString("lang"));
tags.add(yaml.YamlValue.makeString("docs"));
root.set("tags", tags);

root.set("name", yaml.YamlValue.makeString("vox-docs")); // set overwrites an existing key
Debug.log(root.get("name").asString());                  // vox-docs
Debug.log(root.get("tags").at(0).asString());            // lang
Debug.log(root.get("tags").size());                      // 2
Debug.log(root.keys().size());                           // 6

// Calling set / add on a value of the wrong kind silently does nothing
yaml.YamlValue scalar = yaml.YamlValue.makeString("not a map");
scalar.set("k", yaml.YamlValue.makeInt(1));
scalar.add(yaml.YamlValue.makeInt(1));
Debug.log(scalar.size());                                // 0
```

## 6. Serialization: Instance Methods and Top-level Functions

```vox
using Code;
using Code.yaml;

yaml.YamlValue doc = yaml.YamlValue.makeMap();
doc.set("name", yaml.YamlValue.makeString("vox"));
yaml.YamlValue tags = yaml.YamlValue.makeList();
tags.add(yaml.YamlValue.makeString("lang"));
tags.add(yaml.YamlValue.makeString("docs"));
doc.set("tags", tags);

string pretty = doc.stringify();         // 2-space indent, works for nested data
string prettyTop = yaml.stringify(doc);  // same as doc.stringify()
Debug.log(pretty);
Debug.log(prettyTop);

// stringifyCompact() has no indentation and is only suitable for flat data; nested maps become invalid YAML
yaml.YamlValue flat = yaml.YamlValue.makeMap();
flat.set("name", yaml.YamlValue.makeString("vox"));
flat.set("port", yaml.YamlValue.makeInt(8080));
Debug.log(flat.stringifyCompact());
Debug.log(yaml.stringifyCompact(flat));
```

## 7. File I/O and `YamlParser`

```vox
using Code;
using Code.yaml;

// Example input: this file must already exist; parseFile raises FileNotFoundException otherwise.
File inputFile = new File("./demo/config.yaml");
yaml.YamlValue cfg = yaml.parseFile(inputFile);
Debug.log(cfg.get("name").asString());

// Hold a parser yourself; equivalent to yaml.parse(text)
yaml.YamlParser parser = new yaml.YamlParser("name: vox\nage: 3\n");
yaml.YamlValue parsed = parser.parse();
Debug.log(parsed.get("name").asString()); // vox
Debug.log(parsed.get("age").asInt());     // 3

// Example output: writeFile / writeFileCompact overwrite the target; make sure its directory exists.
File prettyFile = new File("./demo/out.yaml");
File compactFile = new File("./demo/flat.yaml");
yaml.writeFile(prettyFile, cfg);

yaml.YamlValue flat = yaml.YamlValue.makeMap();
flat.set("name", yaml.YamlValue.makeString("vox"));
flat.set("port", yaml.YamlValue.makeInt(8080));
yaml.writeFileCompact(compactFile, flat);
```

## Summary

### Typical Workflow

1. **Load**: `yaml.parse(text)` or `yaml.parseFile(file)`; to own the parser, use `new yaml.YamlParser(text).parse()`.
2. **Navigate**: the root is usually a map; walk it with `get(key)`. Traverse lists with `size()` + `at(i)` and confirm map keys with `has(key)`.
3. **Read**: check with `isMap()` / `isList()` / `isString()` / `isInt()` / `isDouble()` / `isBool()` / `isNull()` before `asBool()` / `asInt()` / `asDouble()` / `asString()`.
4. **Build/edit**: use `YamlValue.makeMap()`, `makeList()` and the other factories; write keys with `set`, append to lists with `add`, enumerate map keys with `keys()`.
5. **Emit**: nested data uses `stringify()` / `yaml.stringify(v)` or `writeFile`; flat data may use `stringifyCompact()` / `writeFileCompact`.

### Choosing an API

- **Parse text** with `yaml.parse`, **parse a file** with `yaml.parseFile`, **own the parser** with `YamlParser.parse`.
- **Map lookup** with `get`, **key existence** with `has`; **list item** with `at`, **length** with `size` (lists, maps and strings).
- **Write/overwrite a key** with `set`, **append to a list** with `add`, **enumerate keys** with `keys`.
- **Lenient extraction** with `asBool()` / `asInt()` / `asDouble()` / `asString()`.
- **Pretty output** with `stringify()` / `yaml.stringify(v)`, **single-line flow compact output** with `stringifyCompact()` / `yaml.stringifyCompact(v)`, **save** with `writeFile` / `writeFileCompact`.
- **Create new values** with `YamlValue.makeNull()`, `makeBool(bool)`, `makeInt(int64)`, `makeDouble(double)`, `makeString(string)`, `makeList()`, `makeMap()`.

### Notes and Format Limits

- **Malformed input raises**: a map line without `key: value`, duplicate keys, tab indentation and a multi-line bare scalar raise `ValueException`.
- **A space is required after the colon**: `key: value` is a map entry; `a:1` inside inline maps is also invalid.
- **Indent with spaces only**: tab indentation raises `ValueException`.
- **`stringifyCompact()` emits flow collections**: single-line `[...]` / `{...}`; nested structures parse back with `yaml.parse`.
- **Root values**: maps, lists, flow collections and bare scalars are supported.
- **`get` is not a path lookup**: `cfg.get("server.host")` finds nothing; walk nested maps with `get`.
- **`size()` supports strings**: it returns the byte length.
- **Duplicate keys raise**: parsing raises `ValueException`; `set` can still overwrite.
- **Anchors, aliases and merge keys**: `&anchor` / `*alias` are supported and unknown aliases raise; merge keys (`<<`) are not implemented, and serialization expands aliases.
- **Number recognition has limits**: `1e9` becomes a double, while `0x10` and `1_000` stay strings.
- **Type mismatch silently yields zero values**: `asInt()` on a string returns 0; pair it with `isInt()`.
