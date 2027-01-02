# JSON Parsing & Generation (json.v)

`Code.json` parses JSON text into a `JsonValue` tree and gives you type-tolerant accessors: a missing key or an out-of-range index yields a null value instead of crashing, so chained `.get(...).get(...)` lookups are safe. Output can be pretty-printed with indentation or emitted as a single compact line.

```vox
using Code;
using Code.json;
```

> Call through the `json.` prefix, e.g. `json.parse(text)` or `json.JsonValue`.

---

## 1. Minimal Example

```vox
using Code;
using Code.json;

json.JsonValue root = json.parse("{\"name\":\"vox\",\"age\":3,\"tags\":[\"lang\",\"fast\"]}");

Debug.log(root.get("name").asString());         // vox
Debug.log(root.get("age").asInt());             // 3
Debug.log(root.get("tags").at(0).asString());   // lang
Debug.log(root.get("missing").isNull());        // true

Debug.log(root.stringify(2));                   // pretty output
Debug.log(root.stringifyCompact());             // one line
```

---

## 2. `json.JsonValue`

### 2.1 Fields

| Field | Type | Description |
|---|---|---|
| `kind` | `int` | 0=null, 1=bool, 2=int, 3=double, 4=string, 5=array, 6=object |
| `b` | `bool` | Boolean payload |
| `i` | `int64` | Integer payload |
| `d` | `double` | Floating-point payload |
| `s` | `string` | String payload |
| `arr` | `List<JsonValue>` | Array items |
| `obj` | `Dict<string, JsonValue>` | Object members |

You rarely need to touch these fields directly; the factories and accessors below are safer.

### 2.2 Factories

| Method | Description |
|---|---|
| `JsonValue.makeNull()` | Create a null value |
| `JsonValue.makeBool(bool x)` | Wrap a boolean |
| `JsonValue.makeInt(int64 x)` | Wrap an integer |
| `JsonValue.makeDouble(double x)` | Wrap a floating-point number |
| `JsonValue.makeString(string x)` | Wrap a string |
| `JsonValue.makeArray(List<JsonValue> a)` | Wrap an array; items are copied |
| `JsonValue.makeObject(Dict<string, JsonValue> o)` | Wrap an object; members are copied |

```vox
Dict<string, json.JsonValue> obj = {};
obj.add("name", json.JsonValue.makeString("小明"));
obj.add("age",  json.JsonValue.makeInt(12));
obj.add("tags", json.JsonValue.makeArray([
    json.JsonValue.makeString("vox"),
    json.JsonValue.makeString("json")
]));

json.JsonValue v = json.JsonValue.makeObject(obj);
Debug.log(v.stringifyCompact());
```

### 2.3 Type Checks

| Method | Description |
|---|---|
| `isNull()` | Is null |
| `isBool()` | Is a boolean |
| `isInt()` | Is an integer |
| `isDouble()` | Is a floating-point number |
| `isString()` | Is a string |
| `isArray()` | Is an array |
| `isObject()` | Is an object |

### 2.4 Conversions

| Method | Returns | Behavior |
|---|---|---|
| `asBool()` | `bool` | `false` unless the value is a bool |
| `asInt()` | `int64` | int as-is; double truncated; bool becomes 0/1; otherwise 0 |
| `asDouble()` | `double` | double as-is; int converted; otherwise 0.0 |
| `asString()` | `string` | **Only** strings return content; other kinds return `""` |
| `asArray()` | `List<JsonValue>` | Only arrays return content; returns a copy of the items, non-arrays return an empty list |
| `asObject()` | `Dict<string, JsonValue>` | Only objects return content; returns a copy of the members, non-objects return an empty dictionary |

```vox
json.JsonValue v = json.parse("{\"n\":1,\"f\":1.9,\"b\":true}");

Debug.log(v.get("n").asInt());      // 1
Debug.log(v.get("f").asDouble());   // 1.9
Debug.log(v.get("f").asInt());      // 1 (truncated, not rounded)
Debug.log(v.get("b").asInt());      // 1
Debug.log(v.get("n").asString());   // "" (no implicit conversion)

json.JsonValue arr = json.parse("[10, 20, 30]");
List<json.JsonValue> values = arr.asArray(); // copy; changing values does not change arr
Debug.log(values.size());           // 3
Debug.log(values[1].asInt());       // 20
Debug.log(json.JsonValue.makeNull().asArray().size()); // 0 (non-array gives empty list)
```

### 2.5 Access

| Method | Returns | Description |
|---|---|---|
| `get(string key)` | `JsonValue` | Object member; a null value when not an object or key missing |
| `at(int idx)` | `JsonValue` | Array item; a null value when not an array or out of range |
| `size()` | `int` | Array length / object member count / string length; 0 otherwise |
| `has(string key)` | `bool` | Whether the object has this member |

```vox
json.JsonValue root = json.parse("{\"a\":{\"b\":[10, 20]}}");

Debug.log(root.get("a").get("b").at(1).asInt()); // 20
Debug.log(root.get("a").has("b"));               // true
Debug.log(root.get("a").get("b").size());        // 2
```

- Chained access is safe: `get` / `at` return a null value on a type mismatch instead of dereferencing null.
- But `asInt()` and friends return `0` for null, so **missing and a genuine 0 look the same**. Check `isNull()` or `has()` when it matters.

### 2.6 Serialization

| Method | Description |
|---|---|
| `stringify()` | Newlines but no indentation (same as `stringify(0)`) |
| `stringify(int indent)` | Indent each nesting level by `indent` spaces; closing brackets align |
| `stringifyCompact()` | Single-line compact output |
| `_string_()` | Printing form; same as `stringifyCompact()` |

```vox
Debug.log(v.stringify(4));       // four-space indent
Debug.log(v.stringify(0));       // newlines but no indentation
Debug.log(v.stringifyCompact()); // one line
```

- A double with an integral value (e.g. `3.0`) is written with `.0` so it is not mistaken for an integer.
- Empty arrays print as `[]`; empty objects as `{}`.
- `stringify()` with no argument adds newlines but **no indentation**. Use `stringify(2)` or top-level `json.stringify(v)` for two spaces.
- Indentation increases recursively with nesting depth; closing brackets return to their opening depth.
- Strings escape `\`, `"`, `\n`, `\r`, `\t`, `\b`, and `\f`.

---

## 3. Top-level Functions

| Function | Returns | Description |
|---|---|---|
| `parse(string text)` | `JsonValue` | Parse JSON text; syntax errors raise `ValueException` |
| `parseFile(File file)` | `JsonValue` | Read and parse a file; missing file raises `FileNotFoundException` |
| `writeFile(File file, JsonValue v)` | — | Write two-space pretty JSON |
| `writeFileCompact(File file, JsonValue v)` | — | Write compact JSON |
| `stringify(JsonValue v)` | `string` | Two-space pretty output (same as `v.stringify(2)`) |
| `stringifyCompact(JsonValue v)` | `string` | Single-line compact output |

### 3.1 Reading From a File

```vox
json.JsonValue cfg = json.parseFile(new File("./config.json"));
string host = cfg.get("server").get("host").asString();
int port = cfg.get("server").get("port").asInt();
```

### 3.2 Writing To a File

```vox
json.writeFile(new File("./out.json"), cfg);
json.writeFileCompact(new File("./out.min.json"), cfg);
```

- `writeFile` overwrites the target.
- Parsing keeps the whole source text in the parser. After `parse()` the cursor sits at the end, so create a new parser rather than reusing one.

---

## 4. `json.JsonParser` (Low-level)

```vox
json.JsonParser parser = new json.JsonParser("{\"ok\":true}");
json.JsonValue v = parser.parse();
```

| Method | Description |
|---|---|
| `new JsonParser(string text)` | Prepare a parser for one piece of text |
| `parse()` | Parse the whole text and return the root; extra characters or syntax errors raise `ValueException` |

`json.parse(...)` is enough for most code; this class is useful when you need to wrap parser state yourself.

---

## 5. Notes & Limitations

- **No comments and no trailing commas**: this is a strict JSON parser. `//`, `/* */`, and `{"a":1,}` all fail.
- **Object order is not guaranteed**: members live in a `Dict`, so serialization order need not match the source. Do not depend on key order.
- **Duplicate keys: last wins**: both parsing and `makeObject` use `Dict.add`, so only the final value survives.
- **Integers are `int64`**: values outside the `int64` range raise `TypeException`; very long decimals lose precision when converted to `double`.
- **Unicode escapes**: `\uXXXX` and UTF-16 surrogate pairs are supported (`\uD83D\uDE00` produces an emoji). Lone surrogates, invalid hex escapes and unescaped control characters in strings raise `ValueException`.
- **Number syntax follows JSON**: malformed forms such as `01`, `1.`, `1e` and `-` raise `ValueException`.
- **`asString()` does not convert**: numbers, booleans and null all return `""`. Check the type and convert explicitly.
- **`asArray()` / `asObject()` return copies**: wrong types return an empty container; use `isArray()` / `isObject()` first when an empty container and a wrong type must be distinguished.
- **`stringify(0)` is not compact**: it still emits newlines, just no indentation. Use `stringifyCompact()` for one line.
- **Whole files are read into memory**: handle very large inputs with your own streaming approach.
