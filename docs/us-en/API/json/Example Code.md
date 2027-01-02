# JSON Example Code

This page demonstrates `Code.json` with runnable Vox examples. For exact signatures and behavior, see [json.md](./json.md). The examples use `Debug.log` to show results; replace it with your own logic in real code.

## Imports

```vox
using Code;
using Code.json;
```

Call through the `json.` prefix, for example `json.parse(...)`, `json.JsonValue`, or `json.stringify(...)`. Unless noted otherwise, every code block below includes both imports and can be copied and run on its own.

## 1. Minimal Runnable Example

```vox
using Code;
using Code.json;

json.JsonValue root = json.parse("{\"name\":\"vox\",\"age\":3,\"tags\":[\"lang\",\"fast\"]}");

Debug.log(root.get("name").asString());        // vox
Debug.log(root.get("age").asInt());            // 3
Debug.log(root.get("tags").at(0).asString());  // lang
Debug.log(root.get("missing").isNull());       // true

Debug.log(root.stringify(2));                  // multi-line text indented by 2 spaces
Debug.log(root.stringifyCompact());            // one-line compact text
```

## 2. Building Values With `json.JsonValue` Factories

A parsed value can be used directly, or you can build a tree in code with the factory methods. Put members in a `Dict` and items in a `List`, then wrap them with `makeObject` / `makeArray`.

```vox
using Code;
using Code.json;

Dict<string, json.JsonValue> obj = {};
obj.add("name", json.JsonValue.makeString("vox"));
obj.add("active", json.JsonValue.makeBool(true));
obj.add("count", json.JsonValue.makeInt(3));
obj.add("ratio", json.JsonValue.makeDouble(0.75));
obj.add("owner", json.JsonValue.makeNull());
obj.add("tags", json.JsonValue.makeArray([
    json.JsonValue.makeString("lang"),
    json.JsonValue.makeString("docs")
]));

json.JsonValue user = json.JsonValue.makeObject(obj);
Debug.log(user.stringifyCompact());
```

- `makeArray(List<JsonValue>)` and `makeObject(Dict<string, JsonValue>)` take the container itself; its contents are copied into the `JsonValue`.
- After construction you can still read the value with `get` / `at`, and print it with `stringifyCompact`.

## 3. Type Checks

With mixed data, check the type before reading so that `null` or a mismatched type is not mistaken for a real zero value.

```vox
using Code;
using Code.json;

json.JsonValue root = json.parse("{\"n\":1,\"f\":1.9,\"b\":true,\"s\":\"vox\",\"a\":[1],\"o\":{},\"nil\":null}");

if (root.get("n").isInt())      { Debug.log("n is int"); }
if (root.get("f").isDouble())   { Debug.log("f is double"); }
if (root.get("b").isBool())     { Debug.log("b is bool"); }
if (root.get("s").isString())   { Debug.log("s is string"); }
if (root.get("a").isArray())    { Debug.log("a is array"); }
if (root.get("o").isObject())   { Debug.log("o is object"); }
if (root.get("nil").isNull())   { Debug.log("nil is null"); }
if (root.get("missing").isNull()) {
    Debug.log("missing is null");    // a missing key also yields a null value
}
```

The `kind` field records the same information: 0=null, 1=bool, 2=int, 3=double, 4=string, 5=array, 6=object. For example, `root.get("n").kind` is 2.

## 4. Typed Conversions

```vox
using Code;
using Code.json;

json.JsonValue v = json.parse("{\"i\":5,\"d\":1.9,\"yes\":true,\"text\":\"vox\"}");

bool yes = v.get("yes").asBool();
bool missingBool = v.get("missing").asBool();     // false: anything that is not a bool returns false
int64 i = v.get("i").asInt();
int64 truncated = v.get("d").asInt();             // 1: a double is truncated, not rounded
int64 fromBool = v.get("yes").asInt();            // 1
double d = v.get("d").asDouble();
double fromInt = v.get("i").asDouble();           // 5.0
string text = v.get("text").asString();
string notText = v.get("i").asString();           // "": asString does not convert a number to text
string missingText = v.get("missing").asString(); // ""

Debug.log(yes, missingBool);
Debug.log(i, truncated, fromBool);
Debug.log(d, fromInt);
Debug.log(text, notText, missingText);
```

When you need textual form of a number, convert explicitly (`asInt()` then `string(...)`). To tell "missing" from "the value really is 0", check `isNull()` or `has(...)` first.

## 5. Accessing Objects and Arrays

```vox
using Code;
using Code.json;

json.JsonValue root = json.parse("{\"a\":{\"b\":[10,20,30]},\"name\":\"vox\"}");

Debug.log(root.get("name").asString());             // vox
Debug.log(root.get("a").get("b").at(1).asInt());    // 20
Debug.log(root.get("a").get("b").size());           // 3
Debug.log(root.get("a").has("b"));                  // true
Debug.log(root.has("name"));                        // true
Debug.log(root.has("missing"));                     // false

// Chained access is safe: a wrong type, a missing key or an out-of-range index yields a null value
Debug.log(root.get("missing").isNull());            // true
Debug.log(root.get("a").get("b").at(99).isNull());  // true
Debug.log(root.get("name").get("x").isNull());      // true
Debug.log(root.get("a").get("b").size() == 3);      // size() works on arrays, objects and strings
Debug.log(root.get("name").size());                 // 4
```

## 6. Serializing a `JsonValue`

```vox
using Code;
using Code.json;

json.JsonValue v = json.parse("{\"name\":\"vox\",\"nums\":[1,2,3]}");

Debug.log(v.stringify());         // newlines, no indentation (same as stringify(0))
Debug.log(v.stringify(4));        // first-level indent of 4 spaces
Debug.log(v.stringify(0));        // newlines, no indentation
Debug.log(v.stringifyCompact());  // single-line compact output
Debug.log(v._string_());          // same as stringifyCompact()
Debug.log(v);                     // printing the value directly also calls _string_()

string pretty = json.stringify(v);        // two-space pretty output (same as v.stringify(2))
string compact = json.stringifyCompact(v); // single-line compact output
Debug.log(pretty);
Debug.log(compact);
```

Indentation increases with each nesting level, and closing brackets return to their opening depth. `stringify(0)` still emits newlines (not compact); use `stringifyCompact()` for one line.

## 7. Top-level Functions and File I/O

```vox
using Code;
using Code.json;

// Example input: this file must already exist; parseFile raises FileNotFoundException otherwise.
File inputFile = new File("./demo/config.json");
json.JsonValue cfg = json.parseFile(inputFile);

// Example output: writeFile / writeFileCompact overwrite existing targets; make sure the directory exists.
File prettyOut = new File("./demo/out.json");
File compactOut = new File("./demo/out.min.json");
json.writeFile(prettyOut, cfg);        // two-space pretty format
json.writeFileCompact(compactOut, cfg); // single-line compact format

string prettyText = json.stringify(cfg);
string compactText = json.stringifyCompact(cfg);
Debug.log(prettyText);
Debug.log(compactText);
```

- `json.parse(string)` parses in-memory text; syntax errors raise `ValueException`.
- `json.stringify(JsonValue)` is equivalent to `v.stringify(2)`, and `json.stringifyCompact(JsonValue)` to `v.stringifyCompact()`.
- `writeFile` / `writeFileCompact` just write the corresponding string; they do not create directories.

## 8. Using `json.JsonParser` Directly

```vox
using Code;
using Code.json;

json.JsonParser parser = new json.JsonParser("{\"ok\":true,\"items\":[1,2]}");
json.JsonValue root = parser.parse();
Debug.log(root.get("ok").asBool());         // true
Debug.log(root.get("items").at(1).asInt()); // 2

// After parse() the parser cursor sits at the end; do not parse() the same object again, create a new one.
json.JsonParser second = new json.JsonParser("[10,20,30]");
Debug.log(second.parse().at(2).asInt());    // 30
```

Most code should just call `json.parse(text)`. Use `JsonParser` when you need to hold parser state yourself. Syntax errors and trailing characters both raise `ValueException`.

## Summary

### Typical Workflow

1. **Load**: use `json.parse(text)` for in-memory text or `json.parseFile(file)` for a file; catch `ValueException` for syntax errors.
2. **Query**: objects use `get(key)` / `has(key)`, arrays use `at(i)` / `size()`. Check the kind with `isXxx()` first, then convert with `asXxx()`.
3. **Build/edit**: start with `JsonValue.makeXxx()` factories, fill `Dict` / `List` containers, then wrap them with `makeObject` / `makeArray`.
4. **Emit**: use `stringifyCompact()` or `json.stringifyCompact(v)` for one line, `stringify(n)` or `json.stringify(v)` for indentation, and `writeFile` / `writeFileCompact` to save.

### Choosing an API

- **One-off text parsing**: `json.parse`; **a file**: `json.parseFile`; **owning parser state**: `new json.JsonParser(text).parse()`.
- **Object member**: `get`; **is the member present**: `has`; **array item**: `at`; **container or string length**: `size`.
- **Only accept real strings**: `asString()`; **truncate a double to an integer**: `asInt()`; **floating point**: `asDouble()`.
- **One-line output**: `stringifyCompact()`; **multi-line first-level indent**: `stringify(n)` / `json.stringify(v)`.
- **Print directly**: `_string_()` or hand the value to `Debug.log`.

### Notes and Format Limits

- **Strict JSON**: no comments and no trailing commas. `//`, `/* */`, and `{"a":1,}` all fail.
- **Object order is not guaranteed**: members live in a `Dict`, so serialization order can differ from the input. Do not rely on key order.
- **Duplicate keys: last wins**: parsing and `makeObject` both go through `Dict.add`.
- **Integers are `int64`**: values outside the range raise `TypeException`; very long decimals may lose precision when converted to `double`.
- **Unicode surrogate pairs**: non-BMP escapes such as `\uD83D\uDE00` are combined into an emoji; lone surrogates raise an exception.
- **Type mismatch yields zero values**: `asString()` returns `""` for non-strings and `asInt()` returns 0 for non-numbers. Check `isNull()` / `has()` for important data.
- **Compact vs pretty**: `stringify(n)` prints recursively with nested indentation; `stringify(0)` still emits newlines, so use `stringifyCompact()` for one line.
- **String escaping**: `\`, `"`, `\n`, `\r`, `\t`, `\b`, and `\f` are escaped.
- **Whole input is held in memory**: `parse` / `parseFile` read everything at once; handle huge inputs with your own chunking or streaming.
