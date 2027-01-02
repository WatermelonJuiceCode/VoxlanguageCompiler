# INI Example Code

This page demonstrates reading, querying, editing, deleting and writing back INI configuration with `Code.ini`, using runnable Vox examples. See [ini.md](./ini.md) for signatures and format rules.

## Imports

```vox
using Code;
using Code.ini;
```

Call through the `ini.` prefix, for example `ini.parse(...)`, `ini.IniFile`, or `ini.writeFile(...)`. Every code block below includes both imports and can be copied and run on its own.

## 1. Minimal Runnable Example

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

## 2. Reading and Querying

```vox
using Code;
using Code.ini;

string text = "; global configuration\nappName = Vox\n\n[server]\nhost = localhost\nport = 8080\nname = web\n\n[db]\nname = myapp\n";
ini.IniFile f = ini.parse(text);

Debug.log(f.get("server", "host"));            // localhost
Debug.log(f.get("server", "missing"));         // ""
Debug.log(f.getOr("server", "missing", "?"));  // ?
Debug.log(f.getOr("db", "name", "unknown"));   // myapp
Debug.log(f.has("server", "host"));            // true
Debug.log(f.has("server", "missing"));         // false
Debug.log(f.hasSection("db"));                 // true
Debug.log(f.hasSection("cache"));              // false
Debug.log(f.get("", "appName"));               // Vox: the global section has the name ""

// sectionNames() returns every section, including the global ""
FinalList<string> sectionNames = f.sectionNames();
foreach (string name; name in sectionNames) {
    Debug.log("section = ", name);
}

FinalList<string> keys = f.keyNames("server");
foreach (string key; key in keys) {
    Debug.log("key = ", key);
}
Debug.log(f.keyNames("missing").size());       // 0: a missing section yields an empty list

// sectionDict() returns the internal Dict; modifying it modifies the document
Dict<string, string> server = f.sectionDict("server");
Debug.log(server["host"]);                     // localhost
server.add("host", "127.0.0.1");
Debug.log(f.get("server", "host"));            // 127.0.0.1
```

- `get` / `getOr` never throw: a missing section or key simply counts as "missing".
- `sectionNames()` includes the global section's `""`; filter the empty name if you only want named sections.

## 3. Editing, Deleting, and the `sections` Field

```vox
using Code;
using Code.ini;

// new IniFile() already creates an empty global section ""
ini.IniFile f = new ini.IniFile();
f.set("", "appName", "Vox");          // global key
f.set("server", "host", "localhost");
f.set("server", "port", "8080");
f.set("cache", "ttl", "60");          // creates the section when it does not exist
f.set("server", "port", "9090");      // set overwrites an existing value

Debug.log(f.get("server", "port"));   // 9090
Debug.log(f.hasSection("cache"));     // true

f.removeKey("server", "host");
Debug.log(f.has("server", "host"));   // false

f.removeSection("cache");
Debug.log(f.hasSection("cache"));     // false

// Public field sections: section name -> (key -> value)
Debug.log(f.sections.size());           // 2: "" and "server"
Debug.log(f.sections["server"]["port"]); // 9090
Debug.log(f.get("", "appName"));        // Vox
```

- `set(section, key, value)` creates a missing section automatically; setting the same key again overwrites it.
- `removeKey` deletes one key and does nothing when it is missing; `removeSection` deletes a section and all its keys.
- Deleting the global section (`""`) removes all global keys; a later `set("", ...)` recreates it.

## 4. Serialization: `stringify` and `_string_`

```vox
using Code;
using Code.ini;

string text = "[server]\nhost = localhost\nport = 8080\n\n[db]\nname = myapp\n";
ini.IniFile f = ini.parse(text);

string rendered = ini.stringify(f);   // top-level function
Debug.log(rendered);
Debug.log(f.stringify());             // instance method: render to INI text
Debug.log(f._string_());              // direct-print form, same as stringify()
Debug.log(f);                         // also calls _string_()

f.set("server", "port", "9090");
Debug.log(f.stringify());             // prints only current in-memory keys; no comments or blank lines
```

Output rules: global section keys come first without a `[header]`; each named section starts with `[name]`, writes `key = value` lines, and is followed by a blank line; comments are never emitted.

## 5. File I/O

```vox
using Code;
using Code.ini;

// Example input: the file must already exist; parseFile raises FileNotFoundException otherwise.
File inputFile = new File("./demo/config.ini");
ini.IniFile cfg = ini.parseFile(inputFile);
Debug.log(cfg.getOr("server", "host", "localhost"));

// Example output: writeFile replaces the whole file and keeps no comments, blank lines, or ordering from the input.
File outputFile = new File("./demo/out.ini");
cfg.set("server", "port", "9090");
ini.writeFile(outputFile, cfg);
Debug.log(cfg.stringify());
```

## Summary

### Typical Workflow

1. **Load**: `ini.parse(text)` for in-memory text, `ini.parseFile(file)` for a file, or `new ini.IniFile()` for an empty document.
2. **Query**: read with `get(section, key)` / `getOr(section, key, default)`, test existence with `has` / `hasSection`, and enumerate with `sectionNames` / `keyNames` / `sectionDict`. The global section name is `""`.
3. **Edit**: `set(section, key, value)` writes or overwrites and creates a missing section; `removeKey` deletes a key, `removeSection` deletes a whole section.
4. **Emit**: `f.stringify()` / `f._string_()` / `ini.stringify(f)` render text; `ini.writeFile(file, f)` saves it (overwriting the target).

### Choosing an API

- **Parse text** with `ini.parse`, **parse a file** with `ini.parseFile`, **empty document** with `new ini.IniFile()`.
- **Read** with `get` (missing gives `""`) or `getOr` (missing gives a default); **existence** with `has` / `hasSection`.
- **Enumerate** with `sectionNames` / `keyNames` / `sectionDict`; `sectionDict` is the internal dictionary, so edits affect the document.
- **Write/overwrite** with `set`, **delete a key** with `removeKey`, **delete a section** with `removeSection`.
- **Render** with `stringify` / `_string_`; **save** with `ini.writeFile`.

### Notes and Format Limits

- **Untyped**: all values are strings; convert numbers and booleans yourself.
- **Comments and order are not preserved**: `stringify` only emits current in-memory keys; comments, blank lines and original order are lost, and `Dict` traversal order need not match the file.
- **Duplicate keys are not preserved**: a later key overwrites an earlier one.
- **Malformed input raises**: a missing `]`, a line with neither `=` nor `:`, or an empty key raises `ValueException`.
- **Multiline and escaping**: double-quoted values support `\n`, `\t`, `\r`, `\"`, `\\`; `stringify` quotes/escapes values that need it. Backslash continuation and triple quotes remain unsupported.
- **No include / environment expansion**: resolve these yourself after reading.
- **BOM handling**: a leading UTF-8 BOM is removed before parsing.
- **Case-sensitive**: section names and key names are both case-sensitive.
- **The global section is `""`**: `sectionNames()` includes it; filter it out if you only want named sections.
- **Writing overwrites**: `writeFile` replaces the target file and preserves none of its comments or blank lines; it also does not create directories.
