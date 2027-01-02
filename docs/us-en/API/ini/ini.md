# INI Configuration (ini.v)

`Code.ini` reads and writes classic `.ini` files: bracketed `[section]` headers, `key = value` lines, and `#` / `;` comments. Parsing returns an `IniFile` that you can read, edit and delete in place, then serialize back to text or a file. Missing keys can fall back to a default you choose.

```vox
using Code;
using Code.ini;
```

> Call through the `ini.` prefix, e.g. `ini.parse(text)` or `ini.IniFile`.

---

## 1. Minimal Example

```vox
using Code;
using Code.ini;

string text = "[server]\nhost = localhost\nport = 8080\n\n[db]\nname = myapp";

ini.IniFile f = ini.parse(text);

Debug.log(f.get("server", "host"));          // localhost
Debug.log(f.get("server", "port"));          // 8080
Debug.log(f.getOr("db", "missing", "DEF"));  // DEF

f.set("db", "user", "admin");
f.removeKey("server", "port");

Debug.log(f.stringify());
```

---

## 2. File I/O

```vox
ini.IniFile cfg = ini.parseFile(new File("./cfg.ini"));
ini.writeFile(new File("./out.ini"), cfg);
```

| Function | Returns | Description |
|---|---|---|
| `parse(string text)` | `IniFile` | Parse INI text |
| `parseFile(File file)` | `IniFile` | Read and parse a file; raises `FileNotFoundException` if missing |
| `writeFile(File file, IniFile f)` | — | Write a document to a file |
| `stringify(IniFile f)` | `string` | Render a document as text |

- `writeFile` overwrites the whole file; original comments and blank lines are not preserved.
- Files are read as one UTF-8 string.

---

## 3. `ini.IniFile`

### 3.1 Fields

| Field | Type | Description |
|---|---|---|
| `sections` | `Dict<string, Dict<string, string>>` | Section name → (key → value) |

Global keys (those before any `[section]`) live in the section named `""`. `new IniFile()` creates that global section up front.

### 3.2 Constructor

```vox
ini.IniFile empty = new ini.IniFile();   // one empty global section
```

### 3.3 Reading

| Method | Returns | Description |
|---|---|---|
| `get(string section, string key)` | `string` | Value, or `""` when missing |
| `getOr(string section, string key, string dft)` | `string` | Value, or `dft` when missing |
| `has(string section, string key)` | `bool` | Whether the key exists in that section |
| `hasSection(string section)` | `bool` | Whether the section exists |
| `sectionNames()` | `FinalList<string>` | All section names |
| `keyNames(string section)` | `FinalList<string>` | All keys in a section |
| `sectionDict(string section)` | `Dict<string, string>` | The section's key/value map |

```vox
Debug.log(f.get("server", "host"));       // localhost
Debug.log(f.get("server", "nope"));       // ""
Debug.log(f.getOr("server", "nope", "?"));// ?
Debug.log(f.hasSection("db"));            // true
Debug.log(f.has("db", "name"));           // true
```

- `get` and `getOr` never throw; a missing section or key is simply treated as absent.
- `keyNames` returns an empty list for a missing section.
- `sectionDict` returns the internal `Dict`; mutating it mutates the document.
- The global section is named `""`, so `sectionNames()` includes that empty string. Filter it out when you only want named sections.

### 3.4 Editing

| Method | Description |
|---|---|
| `set(string section, string key, string value)` | Set a value; creates the section when needed |
| `removeKey(string section, string key)` | Remove one key; does nothing when absent |
| `removeSection(string section)` | Remove a section and all of its keys |

```vox
f.set("db", "user", "admin");
f.set("cache", "ttl", "60");     // creates [cache]

f.removeKey("server", "port");
f.removeSection("cache");
```

- Setting the same key again replaces the old value.
- Removing the global section (`""`) drops all global keys; a later `set("", ...)` recreates it.

### 3.5 Output

| Method | Returns | Description |
|---|---|---|
| `stringify()` | `string` | Render as INI text |
| `_string_()` | `string` | Printing form; same as `stringify()` |

```vox
Debug.log(f.stringify());
Debug.log(f);   // identical to the line above
```

Output rules:

- Global keys are printed first, without a `[header]`.
- Each named section starts with `[name]`, followed by `key = value` lines.
- A blank line follows every named section, even one with no keys.
- No comments are emitted.

---

## 4. Supported Syntax

```ini
; semicolon comment
# hash comment

appName = Vox          ; inline comment
quoted = "hello # not a comment"
url = "http://example.com/a:b"
ratio: 0.75            ; colon separator works too

[server]
host = localhost
port = 8080
```

- Section headers: `[name]`; surrounding whitespace in the name is trimmed.
- Key/value separators: `=` or `:`; the first occurrence wins.
- Whitespace around the value is trimmed.
- A value wrapped in matching single or double quotes has the outer quotes stripped. Double-quoted values support `\n`, `\t`, `\r`, `\"`, `\\` escapes; single-quoted values stay literal.
- Inline `#` / `;` starts a comment only outside quotes.

---

## 5. Notes & Limitations

- **No types**: every value is a string. Convert numbers and booleans yourself.
- **Comments and order are not preserved**: `stringify` emits only current in-memory keys and values. Comments, blank lines, and original ordering are lost, and `Dict` iteration order is not guaranteed to match the file.
- **Duplicate keys collapse**: the last assignment wins.
- **Malformed input throws**: a missing `]`, a line with neither `=` nor `:`, or an empty key raises `ValueException`.
- **Multiline and escaping**: values may contain newlines via `\n` inside double quotes; `stringify` automatically quotes/escapes them. Backslash line continuation and triple quotes remain unsupported.
- **No include or environment expansion**: handle those after parsing.
- **BOM handling**: a leading UTF-8 BOM is removed before parsing.
- **Case-sensitive**: section names and key names are both case-sensitive.
