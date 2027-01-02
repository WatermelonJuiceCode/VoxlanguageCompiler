# Path Helpers (path/_init_.v)

`Code.path` is a set of pure string helpers for file paths: separator conversion, absolute-path checks, `.` / `..` normalization, joining, splitting, and extracting file names, extensions and parent directories. A small `Path` class wraps the same operations as methods. Both Windows backslashes and Unix slashes are accepted.

```vox
using Code;
using Code.path;
```

## 1. Minimal Example

```vox
using Code;
using Code.path;

Debug.log("join:", path.join("assets", "images/../logo.png"));  // assets/logo.png
Debug.log("base:", path.basename("/a/b/c.txt"));                // c.txt
Debug.log("dir:", path.dirname("/a/b/c.txt"));                  // /a/b
Debug.log("ext:", path.extension("archive.tar.gz"));            // .gz
Debug.log("stem:", path.stem("archive.tar.gz"));                // archive.tar

path.Path p = new path.Path("docs/guide/intro.md");
Debug.log(p.name(), p.ext(), p.parent());                       // intro.md .md docs/guide
Debug.log("child:", p.join("images").raw());                    // docs/guide/intro.md/images
```

## 2. Separators and Normalization

| Function | Returns | Description |
|---|---|---|
| `separator()` | `string` | Platform separator: `\` on Windows, `/` elsewhere |
| `toUnix(string p)` | `string` | Replaces every backslash with `/` |
| `toPlatform(string p)` | `string` | Replaces `/` with the platform separator |
| `isAbsolute(string p)` | `bool` | Starts with `/` or `\`, or has a drive prefix such as `C:` |
| `normalize(string p)` | `string` | Uses `/`, drops `.` segments and folds `..` where possible |

```vox
path.normalize("C:\\Temp\\..\\Windows\\.");   // C:/Windows
path.normalize("");                           // .
path.toPlatform("a/b/c.txt");                 // a\b\c.txt on Windows
```

`normalize` **always outputs `/`**; it does not switch to the platform style automatically. Call `toPlatform` when you need native separators. All other functions (`join`, `split`, `basename`, …) also work with `/`.

Common cases:

| Input | `normalize` result |
|---|---|
| `""` | `.` |
| `"a/./b"` | `a/b` |
| `"a/b/../c"` | `a/c` |
| `"../a"` (relative) | `../a` |
| `"/a/../../b"` | `/b` |
| `"C:\\a\\..\\b"` | `C:/b` |

## 3. Joining and Splitting

| Function | Returns | Description |
|---|---|---|
| `join(string a, string b)` | `string` | Joins and normalizes; an absolute `b` wins outright |
| `joinAll(FinalList<string> parts)` | `string` | Joins a list of pieces from left to right |
| `split(string p)` | `FinalList<string>` | Splits into segments; an absolute path keeps a leading `/` |
| `basename(string p)` | `string` | Last segment (file name) |
| `dirname(string p)` | `string` | Parent directory; `.` when there is none |
| `extension(string p)` | `string` | Extension including the dot; `""` when absent |
| `stem(string p)` | `string` | File name without the extension |

```vox
path.join("assets", "images/../logo.png");   // assets/logo.png
path.join("a", "C:/b");                      // C:/b (absolute path wins)
path.joinAll(["a", "b", "c.txt"]);           // a/b/c.txt

path.basename("/a/b/c.txt");                 // c.txt
path.basename("/");                          // "" (empty)
path.dirname("c.txt");                       // .
path.split("a/b");                           // ["a", "b"]
path.split("/a/b");                          // ["/", "a", "b"]
```

A few details worth remembering:

- **The extension is everything after the last dot**: `archive.tar.gz` gives `.gz` and a stem of `archive.tar`.
- **Hidden files have no extension**: `extension(".gitignore")` returns `""` because the dot is the first character.
- **`split` is not drive-aware**: it converts `\` to `/` first, then splits. `split("C:/a/b")` gives `["/", "C:", "a", "b"]`, with the drive as an ordinary segment.
- **`join` replaces the base when `b` is absolute**: it does not append.
- Every function returns a new string and never modifies its input.

**Common combination:** derive a backup file next to a config file.

```vox
string config = path.join(exeDir(), "config/app.ini");
string dir = path.dirname(config);          // <exe dir>/config
string name = path.stem(config);            // app
string backup = path.join(dir, name + ".bak");
Debug.log(backup);
```

### 3.1 Filesystem Glob

```vox
List<string> txt = path.globPaths("assets", "**/*.txt");
path.Path dir = new path.Path("assets");
List<string> md = dir.glob("docs/*.md");
```

| Function / Method | Returns | Description |
|---|---|---|
| `globPaths(string root, string pattern)` | `List<string>` | Find entries under root matching a relative glob; normalized absolute `/` paths |
| `Path.glob(string pattern)` | `List<string>` | Equivalent to `globPaths(this.raw(), pattern)` |

- Supports segment `*`, `?` (one byte) and cross-segment `**` (zero or more directory segments).
- Patterns are relative to root; `**/*.txt` recurses txt files and `sub/**/*.txt` recurses under sub.
- Returned paths are absolute and normalized; order is not guaranteed. It walks real filesystem entries via `Code.system.listDirRecursive`; bundled resources are not included.

## 4. The `path.Path` Class

```vox
path.Path p = new path.Path("docs/guide/intro.md");
Debug.log(p.name());          // intro.md
Debug.log(p.parent());        // docs/guide
Debug.log(p.ext());           // .md
Debug.log(p.stem());          // intro
Debug.log(string(p));         // docs/guide/intro.md
```

| Member | Returns | Description |
|---|---|---|
| `new Path(string s)` | `Path` | Wraps `s` |
| `raw()` | `string` | The stored path |
| `name()` | `string` | Last segment (file name) |
| `parent()` | `string` | Parent directory; `.` when there is none |
| `ext()` | `string` | Extension including the dot |
| `stem()` | `string` | File name without the extension |
| `isAbsolute()` | `bool` | Whether the path is absolute |
| `join(string child)` | `Path` | Returns a **new** `Path` with `child` appended |
| `normalize()` | `Path` | Returns a new normalized `Path` |
| `toPlatform()` | `Path` | Returns a new path using platform separators |
| `toUnix()` | `Path` | Returns a new path using `/` |
| `exists()` | `bool` | Whether the path exists on disk |
| `isFile()` | `bool` | Whether it is a regular file |
| `isDir()` | `bool` | Whether it is a directory |
| `glob(string pattern)` | `List<string>` | Find entries under this path by relative glob; normalized absolute `/` paths |
| `_string_()` | `string` | Returns `raw()` when printed or concatenated |

`join` / `normalize` / `toPlatform` / `toUnix` **do not mutate** the original object; keep the returned value. `exists()`, `isFile()` and `isDir()` delegate to `Code.File`, so resources bundled into the executable count as existing.

## 5. Pitfalls

1. **Output style is always `/`**: `normalize` and `join` return Unix-style paths; call `toPlatform` before handing a path to a program that expects backslashes.
2. **`dirname` returns `.` for a single segment**: `dirname("c.txt")` is `.`, not an empty string. `dirname("/")` is also `.` (the trailing slash is stripped first), while `dirname("/a")` is `/`.
3. **`normalize` never touches the disk**: it only folds strings; `..` at the root of an absolute path is discarded without checking what actually exists.
4. **`join` resets on an absolute second argument**: `join("/a", "/b")` is `/b`. Be careful when joining user input.
5. **`Path` caches nothing**: every `exists()` call queries the filesystem again.
6. **`Code.path` and `Code.pathlib` have the same API**: both define `Path`, `separator` and friends, so qualify calls with `path.` / `pathlib.` if both modules are imported.
