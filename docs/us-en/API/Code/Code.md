# Core Utilities (Code/_init_.v)

`Code` is the everyday toolbox that ships with every Vox program: integer range helpers, a `File` wrapper, console/debug output, executable and source path lookup, and a couple of small conversions. It has no third-party dependencies, and `File` works the same way for files on disk and for resources bundled into the executable — so the same code works in development and in a packaged build.

```vox
using Code;
```

## 1. Minimal Example

```vox
using Code;

File f = new File("demo.txt");
f.write("hello\nvox\n");
f.append("third line\n");

Debug.log("path =", f.path());
foreach (string line; line in f.lines()) {
    Debug.log("  >", line);
}

foreach (int i; i in range(1, 6, 2)) {
    Debug.log("range:", string(i));
}
Debug.log("42 + 1 =", string(stringToInt("42") + 1));
Debug.log("exe dir:", exeDir());

f.remove();
```

## 2. Ranges

| Function | Description |
|---|---|
| `range(int startOrN, int end = 0, int step = 1)` | Builds an integer sequence as `FinalList<int>` |
| `rangeReverse(int start, int end, int step = 1)` | Builds a descending sequence as `FinalList<int>` |

`range` has two modes:

| Call | Result |
|---|---|
| `range(5)` | `0, 1, 2, 3, 4` |
| `range(2, 6)` | `2, 3, 4, 5` |
| `range(1, 10, 3)` | `1, 4, 7` |
| `range(6, 1, -2)` | `6, 4, 2` (a negative step works when `end` is not 0) |
| `range(0, 10, 0)` | empty list |

`rangeReverse` walks down from `start` and never includes `end`:

```vox
foreach (int i; i in rangeReverse(5, 0)) {
    Debug.log(i);          // 5 4 3 2 1
}
```

Keep these rules in mind:

- **`end == 0` means one-argument mode.** `range(5, 0)` returns `0..4`, not an empty list, and `range(5, 0, -1)` is empty as well. Use `rangeReverse` to count down.
- `step == 0` returns an empty list (the loop would never finish).
- `rangeReverse` requires `step > 0`; otherwise it returns an empty list. It is also empty when `start <= end`.
- Neither function guesses the direction or modifies an existing list.

## 3. `File`

```vox
File empty = new File();                    // empty placeholder
File doc = new File("docs/readme.md");      // default: relative to the .v source directory
File runFile = new File("save.json", true); // true: relative to the executable CWD
```

`File(path, useExecutionDir=false)`:

| Parameter | Default | Description |
|---|---|---|
| `path` | — | File or directory path |
| `useExecutionDir` | `false` | `false` resolves relative paths against the `.v` source directory; `true` keeps them relative to the process CWD |

The default mode applies to **all** operations (`isExists`, `readAll`, `write`, `create`, `remove`, ...). Even when the file does not exist yet, `create()` / `write()` land in the source directory. If that directory is unavailable on the target machine (for example a shipped exe), resolution falls back to the CWD.

`resolvedPath()` returns the resolved real path for debugging.

### 3.1 Queries

| Method | Returns | Description |
|---|---|---|
| `path()` | `string` | The stored path (as written) |
| `resolvedPath()` | `string` | The resolved real path for the current mode |
| `isExists()` | `bool` | Whether it exists; bundled resources count as existing |
| `isEmpty()` | `bool` | `true` when the file is missing or zero bytes; directories return `false` |
| `isDir()` | `bool` | Whether it is a directory |
| `isFile()` | `bool` | Whether it is a regular file |
| `size()` | `int` | Size in bytes; `0` when it cannot be read |
| `isNull()` | `bool` | Placeholder flag; currently always `false` |
| `_string_()` | `string` | Converts to `path()` when printed or concatenated |

Query methods never throw: invalid paths simply produce `false` or `0`. `size()` returns `int`; for files larger than roughly 2 GB use `Code.system.fileSize()`, which returns `int64`.

### 3.2 Reading

| Method | Returns | Description |
|---|---|---|
| `readAll()` | `string` | Reads the whole file as UTF-8 text |
| `readBytes()` | `List<int>` | Reads raw bytes, for images, archives and other binary data |
| `lines()` | `FinalList<string>` | Splits into lines (the trailing `\n` is removed) |
| `lineCount()` | `int` | Counts lines without materializing them; suitable for very large files |
| `chars()` | `List<char>` | Reads the file as characters |

Reading a missing or unreadable file throws `FileNotFoundException` / `IOException`; it does not silently return empty data.

### 3.3 Writing and changing

| Method | Description |
|---|---|
| `write(string text)` | Overwrites the file, creating it when needed |
| `append(string text)` | Appends to the end, creating the file when needed |
| `writeBytes(List<int> bytes)` | Writes raw bytes (each value is truncated to 8 bits) |
| `create()` | Creates (or truncates) an empty file |
| `createDir()` | Creates one directory; the parent must already exist |
| `createDirs()` | Creates the directory and all missing parents, like `mkdir -p` |
| `remove()` | Deletes a file or directory; directories are deleted **recursively** |
| `rename(string newName)` | Renames or moves the entry |
| `copyFile(string dest)` | Copies a file, overwriting an existing destination |
| `copyDir(string dest)` | Recursively copies a directory |

```vox
File log = new File("logs/app.log");
File logDir = new File("logs");
logDir.createDirs();            // create the parent first
log.write("started\n");
```

`createDirs()` creates the path it is called on, so calling it on `logs/app.log` would create a *directory* named `app.log`. Create the parent directory first, as shown above.

## 4. `Debug`

All `Debug` methods are static:

| Method | Description |
|---|---|
| `Debug.log(*string texts, *, string sep = " ", string end = "\n")` | Normal output to stdout |
| `Debug.error(*string texts, *, string sep = " ", string end = "\n")` | Error output to stderr |
| `Debug.warning(*string texts, *, string sep = " ", string end = "\n")` | Warning style |
| `Debug.suc(*string texts, *, string sep = " ", string end = "\n")` | Success style |
| `Debug.trace(*string texts, *, string sep = " ", string end = "\n")` | Trace style |
| `Debug.vin(string text, ref string variable)` | Prints a prompt and reads one line into `variable` |
| `Debug.file(string text, File path)` | Appends text to a file, creating it when missing |

`texts` is variadic; the pieces are joined with `sep` and followed by `end`:

```vox
Debug.log("loaded:", "3 files", "in 12 ms");
Debug.error("missing config:", "config.ini");
```

`Debug.file()` does **not** add a newline; pass `"\n"` yourself. `Debug.log()` adds one by default.

```vox
string name = "";
Debug.vin("Your name: ", ref name);
Debug.log("Hello,", name);
```

## 5. Executable and Source Paths

| Function | Returns | Description |
|---|---|---|
| `exePath()` | `string` | Full path of the current executable |
| `exeDir()` | `string` | Directory containing the executable |
| `exeName()` | `string` | Executable file name, including the extension |
| `exeFile()` | `File` | Wraps the executable as a `File` |
| `sourcePath()` | `string` | Absolute path of the main `.v` source file |
| `sourceDir()` | `string` | Directory of the main source file |
| `sourceName()` | `string` | File name of the main source file |

These are handy for finding resources next to the program:

```vox
File config = new File(exeDir() + "/config.ini");
```

After packaging, the source file may no longer exist. `sourcePath()` still returns the path recorded at compile time, but do not assume it is readable; ship resources next to the executable or use the bundled-resource interface.

## 6. Conversions

| Function | Description |
|---|---|
| `stringToInt(string s, int def = 0)` | Parses the entire string as an `int`; returns `def` on failure |

`stringToInt` is strict: it allows one leading `-`, and every remaining character must be a digit. Empty strings, spaces, `+`, decimal points and letters all return `def`; there is no partial parsing.

```vox
stringToInt("42");        // 42
stringToInt("-7");        // -7
stringToInt("12x", -1);   // -1
stringToInt(" 42");       // 0 (the space makes it fail)
```

Other common conversions:

- `File` → `string`: use `path()`, or concatenate the object directly (`_string_()`).
- `string` → `File`: `new File(s)`.
- Text ↔ bytes: `readAll()` / `write()` for text, `readBytes()` / `writeBytes()` for binary data such as images, archives and ciphertext.

## 7. Pitfalls

1. **`range` never reverses itself** — use `rangeReverse`, and avoid an `end` of 0.
2. **`remove()` is recursive** — calling it on a directory deletes everything inside; a wrong path cannot be undone.
3. **`createDirs()` creates the path itself** — call it on the parent directory, not on the final file.
4. **Reading can throw** — queries do not; `readAll` / `readBytes` / `lines` / `chars` do. Check `isExists()` or catch exceptions when processing many files.
5. **Bundled resources** — `isExists()`, `readAll()`, `readBytes()`, `lines()` and `size()` have special handling; `chars()`, `isDir()`, `isFile()` and `write()` still go to disk. For bundled files, `size()` uses the text length, which can be wrong for binary data.
6. **`isNull()` is always `false` today** — it is a placeholder. To test for an unset path, check whether `path()` is empty.
7. **`Debug.file()` adds no newline** and opens/closes the file on every call; for frequent logging, keep a `File` and call `append()`.
8. **Separators** — Vox file APIs accept `/` on Windows too; use `Code.path`'s `normalize` / `join` when you need consistent handling.

## 8. Runtime Class Reflection (2.5.0)
`isHasAttr(obj, attrName)` checks the object's actual runtime class. `attrName` can be any `string`/`any` expression, including variables, parameters and loop variables. It checks public fields and public methods, follows inherited public members through the base chain, excludes private members and compiler-generated helper methods, and returns `false` for non-class values or null references.

```vox
Base b = new Derived();
string name = "derivedField";
Debug.log(isHasAttr(b, name)); // true
Debug.log(typeof(b), b is Derived); // Derived true
```

`typeof(obj)` and `is` on class objects also use the runtime class type; `is` still requires a type name rather than a string variable. Reflection metadata is carried by the per-class virtual `vox_reflect_has` method and the type-erased callback stored in `any`. See `docs/us-en/2.5.0+ Updates/Class Reflection.md`.

## 9. Dynamic Reflection API on any (2.5.0)
- `any newAny(string className, *any args)`: dynamically instantiates a registered concrete class by simple name; returns null on failure.
- `any.read(string name)`: reads a public field (custom read accessors included); returns null on failure.
- `bool any.write(string name, any value)`: writes a public field (write accessors included; `const`/read-only or incompatible value types return false).
- `any any.call(string name, *any args)`: calls a public method and returns its result; failure or void returns null. Methods with `ref`/variadic parameters are not supported by dynamic call yet.
- `bool any.destroy()`: clears the any and releases its object (runs the destructor/`_del_` when it is the last owner).

```vox
any box = newAny("Box", 7);
Debug.log(box.read("x"));
box.write("x", 9);
Debug.log(box.call("get"));
box.destroy();
```
