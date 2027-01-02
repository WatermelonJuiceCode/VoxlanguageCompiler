# path — Example Code

`Code.path` is a set of pure string helpers for file paths: separator conversion, absolute-path checks, `.` / `..` normalization, joining, splitting, and extracting file names, extensions and parent directories. It also provides a small `Path` class that wraps these operations. This page uses the `path.` prefix throughout; see the [path API reference](path.md) for full signatures and semantics.

## Import

```vox
using Code;
using Code.path;
```

`path` is the module name: call `path.join(...)`, `path.basename(...)`, and refer to the class as `path.Path`. Every snippet includes the import above and can be copied on its own. The path functions are pure string operations and never touch the disk (except `Path.exists()` / `isFile()` / `isDir()`). File-query examples only work in the `vox_path_demo` directory they create — make sure that directory does not exist before running them.

## Minimal Runnable Example

```vox
using Code;
using Code.path;

string config = path.join("config", "app.ini");
Debug.log("join:", config);                       // config/app.ini
Debug.log("dirname:", path.dirname(config));      // config
Debug.log("basename:", path.basename(config));    // app.ini
Debug.log("stem:", path.stem(config));            // app
Debug.log("extension:", path.extension(config));  // .ini
Debug.log("separator:", path.separator());

path.Path p = new path.Path(config);
Debug.log("raw:", p.raw(), "name:", p.name(), "parent:", p.parent());
Debug.log("ext:", p.ext(), "stem:", p.stem());
Debug.log("normalized:", p.normalize().raw());
Debug.log("child:", p.join("backup").raw());      // config/app.ini/backup
```

## 1. Separators and Normalization

```vox
using Code;
using Code.path;

Debug.log("separator:", path.separator());                             // Windows: \ , Unix-like: /
Debug.log("toUnix:", path.toUnix("C:\\work\\vox\\main.v"));            // C:/work/vox/main.v
Debug.log("toPlatform:", path.toPlatform("assets/images/logo.png"));   // Windows: assets\images\logo.png

Debug.log("abs 1:", string(path.isAbsolute("/etc/hosts")));            // true
Debug.log("abs 2:", string(path.isAbsolute("C:/work")));               // true
Debug.log("abs 3:", string(path.isAbsolute("src/main.v")));            // false

Debug.log("normalize:", path.normalize("C:\\Temp\\..\\Windows\\."));   // C:/Windows
Debug.log("normalize empty:", path.normalize(""));                     // .
Debug.log("normalize dots:", path.normalize("a/b/../c"));              // a/c
Debug.log("normalize root:", path.normalize("/a/../../b"));            // /b
```

`normalize` always outputs `/` and never switches to the platform style automatically; call `toPlatform` when you need native separators. It only folds strings, never checks whether a directory exists, and drops `..` that would escape the root of an absolute path.

## 2. Joining, Splitting and Extracting

```vox
using Code;
using Code.path;

Debug.log(path.join("assets", "images/../logo.png"));   // assets/logo.png
Debug.log(path.join("a", "C:/b"));                      // C:/b — an absolute second argument replaces the result
Debug.log(path.joinAll(["a", "b", "c.txt"]));           // a/b/c.txt

foreach (string part; part in path.split("/a/b/c.txt")) {
    Debug.log("part:", part);                           // / a b c.txt
}

Debug.log(path.basename("/a/b/c.txt"));                 // c.txt
Debug.log(path.dirname("/a/b/c.txt"));                  // /a/b
Debug.log(path.dirname("c.txt"));                       // .
Debug.log(path.extension("archive.tar.gz"));            // .gz
Debug.log(path.stem("archive.tar.gz"));                 // archive.tar
Debug.log(path.extension(".gitignore"));                // "" (a hidden file has no extension)

// Common combination: derive a backup name next to a config file
string config = path.join("config", "app.ini");
string backup = path.join(path.dirname(config), path.stem(config) + ".bak");
Debug.log("backup:", backup);                           // config/app.bak
```

Details:

- The extension is everything after the last dot, so `archive.tar.gz` has extension `.gz` and stem `archive.tar`.
- `split("C:/a/b")` is not drive-aware; the drive appears as an ordinary segment.
- If the second argument of `join` is absolute, it wins outright rather than being appended.
- `dirname("/a")` is `/`, while the single-segment `dirname("c.txt")` is `.`.

## 3. The `path.Path` Class

### 3.1 Construction, Inspection and Conversion

`Path` only wraps a path string. `join` / `normalize` / `toPlatform` / `toUnix` all return **new** `Path` objects and never modify the original.

```vox
using Code;
using Code.path;

path.Path p = new path.Path("docs/guide/../guide/intro.md");
Debug.log("raw:", p.raw());
Debug.log("name:", p.name());             // intro.md
Debug.log("parent:", p.parent());         // docs/guide/../guide
Debug.log("ext:", p.ext());               // .md
Debug.log("stem:", p.stem());             // intro
Debug.log("isAbsolute:", string(p.isAbsolute()));
Debug.log("string:", p._string_());

path.Path clean = p.normalize();           // a new object; p is unchanged
Debug.log("clean:", clean.raw());          // docs/guide/intro.md
Debug.log("clean platform:", clean.toPlatform().raw());
Debug.log("clean unix:", clean.toUnix().raw());

path.Path child = clean.join("images");    // a new object
Debug.log("child:", child.raw());          // docs/guide/intro.md/images
Debug.log("original:", p.raw());           // still the original spelling
```

### 3.2 Disk Queries: `exists` / `isFile` / `isDir`

These three methods delegate to `Code.File`, so they do touch the disk; resources bundled into the exe also count as existing for `exists()`. Each call queries the filesystem again — a `Path` caches nothing.

```vox
using Code;
using Code.path;

File dir = new File("vox_path_demo");
dir.createDirs();
File f = new File("vox_path_demo/note.txt");
f.write("path demo\n");

path.Path dirPath = new path.Path("vox_path_demo");
path.Path filePath = new path.Path("vox_path_demo/note.txt");

Debug.log("file exists:", string(filePath.exists()));
Debug.log("file isFile:", string(filePath.isFile()), "isDir:", string(filePath.isDir()));
Debug.log("dir exists:", string(dirPath.exists()));
Debug.log("dir isFile:", string(dirPath.isFile()), "isDir:", string(dirPath.isDir()));

dir.remove();    // only remove the directory this example created
```

## 4. Working with `Code.File` and `Code.system`

Path output uses `/`; Vox's `File` and `system` filesystem APIs accept `/` on Windows too. Call `toPlatform()` only when handing a path to an external program that expects backslashes.

```vox
using Code;
using Code.path;
using Code.system;

// Use a unique directory named with the pid under the system temp directory
string dir = path.join(system.getTempDir(), "vox_path_example_" + string(system.getPid()));
system.createDirs(dir);

string file = path.join(dir, "data.txt");
File f = new File(file);
f.write("hello\n");
Debug.log("size:", string(system.fileSize(file)));

system.removeAll(dir);
```

## Summary

**Typical workflow**: use `normalize` / `join` internally to get `/`-style strings; call `toPlatform()` only when handing the path to an external tool that expects native backslashes. For chaining, use `path.Path`: `raw()` keeps the original spelling while `normalize()` / `toPlatform()` return new objects. To check the disk, use `Path.exists()` / `isFile()` / `isDir()`, which delegate to `Code.File`.

**Choosing the right call**:

- Join two pieces with `join`, many pieces with `joinAll`; split with `split`.
- Get the final segment with `basename` / `Path.name()`; the parent with `dirname` / `Path.parent()`; the extension and extension-less name with `extension` / `stem` or `Path.ext()` / `Path.stem()`.
- Use `isAbsolute` (the top-level function or the `Path.isAbsolute()` method) to test for an absolute path.
- Normalization is pure string folding: `normalize`, `toUnix` and `toPlatform` all return new values and never modify their input.

**Notes and platform limitations**:

1. **Output style is `/`**: `normalize` and `join` do not adapt to Windows backslashes; call `toPlatform()` before handing a path to an external program.
2. **`dirname` returns `.` for a single segment**: `dirname("c.txt")` is `.`; `dirname("/")` is also `.`, while `dirname("/a")` is `/`.
3. **`normalize` never touches the disk**: it only folds strings (dropping `..` at the root of an absolute path) and never checks whether the path exists.
4. **`join` resets on an absolute second argument**: `join("/a", "/b")` is `/b`; be careful when joining user input.
5. **Extensions and hidden files**: `extension("archive.tar.gz")` is `.gz`; `extension(".gitignore")` is `""`.
6. **`split` is not drive-aware**: `split("C:/a/b")` treats `C:` as an ordinary segment; handle drives yourself if you need that.
7. **`normalize` does not resolve symlinks** — it only works on strings. For real filesystem queries use `Path.exists()` / `isFile()` / `isDir()` or the matching `Code.system` functions.
8. **`Code.path` and `Code.pathlib` have the same API**: if you import both, qualify `Path` and the functions with `path.` / `pathlib.`.
9. `Path` caches nothing on disk; every `exists()` and similar call queries the filesystem again.
