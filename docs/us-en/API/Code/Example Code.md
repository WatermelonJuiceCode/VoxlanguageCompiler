# Code — Example Code

`Code` is the basic module that every Vox program ships with: integer ranges, the file wrapper, console output, executable/source path lookup, string-to-int conversion, and the 2.5.0 class reflection and `any` dynamic access. This page groups runnable examples by feature; see the [Code API reference](Code.md) for full signatures and semantics.

## Import

```vox
using Code;
```

`File`, `Debug`, `range`, `rangeReverse`, `stringToInt`, `exePath` and the other symbols live at the top level of `Code`. A single `using Code;` is enough; no extra submodule import is needed. Every snippet below includes its own import and can be copied on its own. File snippets create and clean up their own `vox_code_*` demo directory — make sure there is no directory with the same name beside your source file before running them.

## Minimal Runnable Example

```vox
using Code;

// File examples work in a separate demo directory beside the source file
File dir = new File("vox_code_example");
dir.createDirs();

File note = new File("vox_code_example/note.txt");
note.write("first\nsecond\nthird\n");

Debug.log("path:", note.path());
Debug.log("text:", note.readAll());
foreach (string line; line in note.lines()) {
    Debug.log("line:", line);
}
Debug.log("lineCount:", string(note.lineCount()));
Debug.log("bytes:", string(note.size()), "chars:", string(note.chars().size()));

foreach (int i; i in range(1, 6, 2)) {
    Debug.log("range:", string(i));
}

Debug.log("42 + 1 =", string(stringToInt("42") + 1));
Debug.log("exeDir:", exeDir());

dir.remove();    // recursively delete the directory created by this example
```

## 1. Integer Ranges: `range` / `rangeReverse`

`range(startOrN, end = 0, step = 1)` returns `FinalList<int>`. It does not reverse automatically; use `rangeReverse` for descending sequences.

```vox
using Code;

FinalList<int> a = range(5);
foreach (int i; i in a) { Debug.log("range(5):", string(i)); }          // 0 1 2 3 4

FinalList<int> b = range(2, 6);
foreach (int i; i in b) { Debug.log("range(2, 6):", string(i)); }        // 2 3 4 5

FinalList<int> c = range(1, 10, 3);
foreach (int i; i in c) { Debug.log("range(1, 10, 3):", string(i)); }    // 1 4 7

FinalList<int> d = range(6, 1, -2);
foreach (int i; i in d) { Debug.log("range(6, 1, -2):", string(i)); }    // 6 4 2

FinalList<int> none = range(0, 10, 0);                 // step == 0: empty list, never loops forever
Debug.log("range with step 0:", string(none.size()));

FinalList<int> down = rangeReverse(5, 0);
foreach (int i; i in down) { Debug.log("rangeReverse(5, 0):", string(i)); }        // 5 4 3 2 1

FinalList<int> downStep = rangeReverse(9, 1, 2);
foreach (int i; i in downStep) { Debug.log("rangeReverse(9, 1, 2):", string(i)); }  // 9 7 5 3

// end == 0 switches to one-argument mode: this is 0..4, not a descending sequence
FinalList<int> quirk = range(5, 0);
Debug.log("range(5, 0) size:", string(quirk.size()));

// step <= 0 or start <= end makes rangeReverse return an empty list
FinalList<int> emptyDown = rangeReverse(2, 5);
Debug.log("rangeReverse(2, 5) size:", string(emptyDown.size()));
```

Key points: `range(5, 0)` is the same as `range(5)`, and `range(5, 0, -1)` is empty. Use `rangeReverse` to count down, and remember its `step` must be positive.

## 2. Files: `File`

### 2.1 Construction, path mode and queries

`File(path, useExecutionDir = false)` resolves relative paths against the `.v` source directory by default; pass `true` as the second argument to resolve against the process's current working directory (CWD). The mode applies to **every** operation on that object. Query methods do not throw; they return `false` / `0` / an empty string on failure.

```vox
using Code;

File empty = new File();                                  // empty placeholder object
File dir = new File("vox_code_files");
dir.createDirs();
File note = new File("vox_code_files/note.txt");
note.write("hello\n");

File cwdNote = new File("vox_code_cwd_note.txt", true);   // true: resolve against the process CWD

Debug.log("empty path:", "[" + empty.path() + "]", "isNull:", string(empty.isNull()));
Debug.log("path:", note.path());
Debug.log("resolved:", note.resolvedPath());
Debug.log("cwd resolved:", cwdNote.resolvedPath());

Debug.log("exists:", string(note.isExists()));
Debug.log("empty:", string(note.isEmpty()), "missing empty:", string(empty.isEmpty()));
Debug.log("isDir:", string(dir.isDir()), "isFile:", string(note.isFile()));
Debug.log("size:", string(note.size()), "isNull:", string(note.isNull()));
Debug.log("as string:", note._string_());

dir.remove();
```

- `isExists()` also treats resources bundled into the exe as existing.
- `isEmpty()` is `true` when the file is missing or zero bytes; directories return `false`.
- `_string_()` returns `path()`, so a `File` can be printed or concatenated directly.
- `size()` returns `int`; for files over roughly 2 GB use `Code.system.fileSize()` (which returns `int64`).
- `isNull()` is always `false` today; it is only a placeholder.

### 2.2 Reading text, lines, characters and bytes

```vox
using Code;

File dir = new File("vox_code_read");
dir.createDirs();
File text = new File("vox_code_read/data.txt");
text.write("alpha\nbeta\ngamma\n");

Debug.log("readAll:", text.readAll());
foreach (string line; line in text.lines()) {
    Debug.log("line:", line);
}
Debug.log("lineCount:", string(text.lineCount()));

List<char> letters = text.chars();
Debug.log("char count:", string(letters.size()));

File bin = new File("vox_code_read/data.bin");
bin.writeBytes([0, 1, 2, 255]);                  // each int is written as its low 8 bits
List<int> bytes = bin.readBytes();
foreach (int b; b in bytes) {
    Debug.log("byte:", string(b));
}
Debug.log("byte count:", string(bytes.size()));

dir.remove();
```

- `readAll()` returns the whole UTF-8 text; `readBytes()` returns raw bytes.
- `lines()` yields one entry per line with the trailing `\n` removed; `lineCount()` counts lines without materializing them, which suits large files.
- `chars()` returns `List<char>`.
- If a file is missing or cannot be opened, the read methods throw `FileNotFoundException` / `IOException`; they do not silently return empty data.

### 2.3 Writing, creating, copying, renaming and deleting

```vox
using Code;

File dir = new File("vox_code_write");
dir.createDirs();                       // create the directory and all missing parents

File one = new File("vox_code_write/one");
one.createDir();                        // single-level directory: the parent must already exist

File deep = new File("vox_code_write/a/b/c");
deep.createDirs();

File text = new File("vox_code_write/a/b/c/data.txt");
text.create();                          // create an empty file; truncates if it already exists
text.write("one\n");                    // overwrite
text.append("two\n");                   // append to the end
Debug.log(text.readAll());

File raw = new File("vox_code_write/a/b/c/data.bin");
raw.writeBytes([86, 111, 120]);         // write the bytes "Vox"

File renamed = new File("vox_code_write/a/b/c/renamed.txt");
text.rename(renamed.path());            // destination is resolved with this File's path mode
Debug.log("old exists:", string(text.isExists()), "new exists:", string(renamed.isExists()));

File copied = new File("vox_code_write/a/b/c/copied.txt");
renamed.copyFile(copied.path());         // overwrites an existing destination
Debug.log("copied size:", string(copied.size()));

File copiedDir = new File("vox_code_write/a_copy");
new File("vox_code_write/a").copyDir(copiedDir.path());   // recursively copy the directory
Debug.log("copied dir is dir:", string(copiedDir.isDir()));

dir.remove();                           // recursively delete this example directory and its contents
```

Note: `createDirs()` creates the **path it is called on**. To create the parent of `logs/app.log`, call `createDirs()` on `new File("logs")`, not on the file path itself. `remove()` deletes directories recursively and cannot be undone; only point it at directories this example created.

### 2.4 Read failures and exceptions

Query methods (`isExists`, `size`, ...) do not throw; read methods do. Check existence first when processing many files, or wrap reads in `try` / `catch`.

```vox
using Code;

File missing = new File("vox_code_missing/missing.txt");
Debug.log("exists:", string(missing.isExists()), "size:", string(missing.size()));

try {
    missing.readAll();
} catch (Exception e) {
    Debug.log("read failed:", e.message());
}
```

## 3. Console Output: `Debug`

All `Debug` methods are static and are called through the class name. The variadic arguments of `log` / `error` / `warning` / `suc` / `trace` are joined with `sep` and followed by `end`; the defaults are `sep = " "` and `end = "\n"`.

```vox
using Code;

Debug.log("loaded:", "3 files", "in 12 ms");
Debug.log("a", "b", "c", sep=" | ", end="\n");

Debug.error("missing config:", "config.ini");       // writes to stderr
Debug.warning("disk space is low");
Debug.suc("build finished");
Debug.trace("enter loadConfig");

File dir = new File("vox_code_debug");
dir.createDirs();
File logFile = new File("vox_code_debug/debug.log");
Debug.file("step 1\n", logFile);                    // appends; no newline is added automatically
Debug.file("step 2\n", logFile);
Debug.log(logFile.readAll());

dir.remove();
```

`Debug.file(text, path)` opens and closes the file on every call and adds no newline. For frequent logging, keep a `File` yourself and call `append()`.

`Debug.vin(text, ref variable)` prints a prompt and reads one line into a variable; it needs interactive standard input:

```vox
using Code;

string name = "Vox";
// Needs an interactive stdin: this waits for one line of input. Skip in non-interactive environments.
Debug.vin("Your name: ", ref name);
Debug.log("Hello,", name);
```

## 4. Executable and Source Paths

```vox
using Code;

Debug.log("exePath:", exePath());
Debug.log("exeDir:", exeDir());
Debug.log("exeName:", exeName());

File exe = exeFile();                    // wrap the current executable as a File
Debug.log("exe exists:", string(exe.isExists()), "size:", string(exe.size()));

Debug.log("sourcePath:", sourcePath());
Debug.log("sourceDir:", sourceDir());
Debug.log("sourceName:", sourceName());

// After packaging the main source may not exist; ship resources beside exeDir() or bundle them into the exe
File besideExe = new File(exeDir() + "/config.ini");
Debug.log("config path:", besideExe.resolvedPath());
```

`sourcePath()` returns the absolute main `.v` source path recorded at compile time; that file is not guaranteed to be readable on the machine running a packaged build. To find resources beside the program at runtime, use `exeDir()` or the bundled-resource interface.

## 5. String to Int: `stringToInt`

```vox
using Code;

Debug.log("42 ->", string(stringToInt("42")));          // 42
Debug.log("-7 ->", string(stringToInt("-7")));          // -7
Debug.log("12x ->", string(stringToInt("12x", -1)));    // -1
Debug.log("space ->", string(stringToInt(" 42", -1)));  // -1
Debug.log("plus ->", string(stringToInt("+42", -1)));   // -1
Debug.log("empty ->", string(stringToInt("", 9)));      // 9
```

`stringToInt` requires the whole string to be a valid decimal integer: one leading `-` is allowed, every remaining character must be a digit. Empty strings, blanks, `+`, decimal points and letters return the default `def` (or `0` when omitted); there is no partial parsing.

## 6. Class Reflection and `any` Dynamic Access (2.5.0)

`isHasAttr(obj, attrName)` checks the public members of the object's real runtime class at runtime, including public fields and public methods inherited along the base chain; non-class values and null references return `false`. `typeof(obj)` and `obj is Type` also use the runtime type, and `is` still requires a type name.

```vox
using Code;

class Base {
    public int baseField = 1;
}

class Derived(Base) {
    public int derivedField = 2;
    public string kind() { return "derived"; }
}

Base b = new Derived();                  // static type Base, runtime type Derived
string attr = "derivedField";

Debug.log("typeof:", typeof(b));          // Derived
Debug.log("is Derived:", string(b is Derived));
Debug.log("is Base:", string(b is Base));
Debug.log("has derivedField:", string(isHasAttr(b, attr)));
Debug.log("has baseField:", string(isHasAttr(b, "baseField")));
Debug.log("has kind:", string(isHasAttr(b, "kind")));
Debug.log("has missing:", string(isHasAttr(b, "missing")));
```

`any` can instantiate a registered concrete class dynamically by class name and public constructor arguments, then read/write public members and call public methods by name:

```vox
using Code;

class Box {
    public int x;
    public void _init_(int value) { self.x = value; }
    public int get() { return self.x; }
}

any box = newAny("Box", 7);          // create by simple class name + public constructor arguments
Debug.log(box.read("x"));            // 7
Debug.log(box.write("x", 9));        // true
Debug.log(box.call("get"));          // 9
Debug.log(box.destroy());            // true: release the object held by the any
```

- `newAny` returns null when the class is missing, no constructor matches, or the argument types are incompatible.
- `any.read(name)` reads a public field and returns null on failure; `any.write(name, value)` writes a public field and returns `true` on success, `false` on incompatible types or read-only fields.
- `any.call(name, args...)` calls a public method; failure or a `void` method yields null. Methods with `ref` parameters or variadic parameters are not supported by dynamic call yet.
- `any.destroy()` clears the `any`; when it is the last owner, the object's destructor / `_del_` runs.
- Dynamic access does not bypass visibility, `const`, or custom `read` / `write` accessors.
- Generic classes, interfaces and abstract classes are not supported for dynamic instantiation. Classes are registered by simple name; when names collide, the last registered class wins.

## Summary

**Typical workflow**: choose the path mode (source directory by default, or the process CWD with `useExecutionDir = true`) → check with `isExists()` / `isDir()` → create parent directories with `createDirs()`/`createDir()` when needed → write with `write()` / `append()` / `writeBytes()` → read with `readAll()`, `lines()`, `readBytes()` or `chars()` depending on the job. Always restrict `remove()` to directories your own example created.

**Choosing the right call**:

- Text: `readAll()` / `write()`; raw bytes: `readBytes()` / `writeBytes()`. Use `lineCount()` to count lines and `lines()` to process them.
- Count up with `range`, down with `rangeReverse`. For `range`, `end == 0` means one-argument mode and `step == 0` gives an empty list.
- For files larger than `int` can hold, use `Code.system.fileSize()`; `File.size()` is `int`.
- Use `Debug.log` and friends for debug output; to persist logs use `Debug.file()` or your own `File.append()`. `Debug.vin` reads a line interactively.
- In 2.5.0, use `isHasAttr` to check a member by string name, and `newAny` + `any.read/write/call/destroy` to create objects and access members by name. Prefer `typeof` / `is` when a type name is known at compile time.

**Notes and platform limitations**:

1. Relative paths in `File` resolve against the `.v` source directory by default; if that directory is absent on the running machine, resolution falls back to the CWD. For packaged builds use `exeDir()` or bundled resources.
2. `remove()` deletes directories recursively; calling `createDirs()` on a file path would make that path a directory — call it on the parent directory first.
3. Query methods do not throw; read methods do. Check existence first or catch the exception.
4. Bundled resources take special read paths: `isExists()`, `readAll()`, `readBytes()`, `lines()` and `size()` handle bundled resources; `chars()`, `isDir()`, `isFile()` and `write()` still work only on disk paths. For bundled text resources `size()` counts text length, which may be wrong for binary data.
5. `Debug.file()` adds no newline and opens/closes the file on each call; `Debug.log()` adds a newline by default. `Debug.vin()` (like other input APIs) needs usable standard input; in a non-interactive terminal it blocks or reads EOF immediately.
6. `stringToInt` parses the entire string strictly: it trims nothing and does no partial parsing.
7. Reflection covers public members only; private members and compiler-generated helpers do not count. `newAny` registers only concrete, non-generic user classes.
