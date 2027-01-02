# Path Helpers (pathlib/_init_.v)

`Code.pathlib` exposes the same path utilities as `Code.path`: separator conversion, absolute-path checks, normalization, joining, splitting, file-name/extension/parent extraction, and a `Path` wrapper class. The two modules have identical public APIs and behavior — only the import name differs, so pick one and stay consistent.

```vox
using Code;
using Code.pathlib;
```

## 1. Minimal Example

```vox
using Code;
using Code.pathlib;

string dirName = "demo_output";
pathlib.Path base = new pathlib.Path(dirName);
pathlib.Path file = base.join("hello.txt");

File parentDir = new File(file.parent());
if (!parentDir.isExists()) {
    parentDir.createDirs();
}

File target = new File(file.raw());
target.write("hello from pathlib");
Debug.log("file:", file.raw());          // demo_output/hello.txt
Debug.log("exists:", string(file.exists()));
```

## 2. Functions

### 2.1 Separators and normalization

| Function | Returns | Description |
|---|---|---|
| `separator()` | `string` | Platform separator: `\` on Windows, `/` elsewhere |
| `toUnix(string p)` | `string` | Replaces every backslash with `/` |
| `toPlatform(string p)` | `string` | Replaces `/` with the platform separator |
| `isAbsolute(string p)` | `bool` | Starts with `/` or `\`, or has a drive prefix |
| `normalize(string p)` | `string` | Uses `/`, drops `.` and folds `..` where possible |

```vox
pathlib.normalize("C:\\Temp\\..\\Windows\\.");   // C:/Windows
pathlib.normalize("");                           // .
pathlib.toPlatform("a/b/c.txt");                 // a\b\c.txt on Windows
```

`normalize` always outputs `/`; call `toPlatform` when you need native separators.

| Input | `normalize` result |
|---|---|
| `""` | `.` |
| `"a/./b"` | `a/b` |
| `"a/b/../c"` | `a/c` |
| `"../a"` (relative) | `../a` |
| `"/a/../../b"` | `/b` |
| `"C:\\a\\..\\b"` | `C:/b` |

### 2.2 Joining, splitting and extracting

| Function | Returns | Description |
|---|---|---|
| `join(string a, string b)` | `string` | Joins and normalizes; an absolute `b` wins |
| `joinAll(FinalList<string> parts)` | `string` | Joins a list of pieces in order |
| `split(string p)` | `FinalList<string>` | Splits into segments; absolute paths keep a leading `/` |
| `basename(string p)` | `string` | Last segment (file name) |
| `dirname(string p)` | `string` | Parent directory; `.` when there is none |
| `extension(string p)` | `string` | Extension including the dot; `""` when absent |
| `stem(string p)` | `string` | File name without the extension |

```vox
pathlib.join("assets", "images/../logo.png");   // assets/logo.png
pathlib.join("a", "C:/b");                      // C:/b
pathlib.joinAll(["a", "b", "c.txt"]);           // a/b/c.txt

pathlib.basename("/a/b/c.txt");                 // c.txt
pathlib.dirname("c.txt");                       // .
pathlib.extension("archive.tar.gz");            // .gz
pathlib.stem("archive.tar.gz");                 // archive.tar
pathlib.split("/a/b");                          // ["/", "a", "b"]
```

Behavior matches `Code.path` exactly:

- The extension is everything after the last dot (`archive.tar.gz` → `.gz`).
- Hidden files such as `.gitignore` have no extension and return `""`.
- `split("C:/a/b")` gives `["/", "C:", "a", "b"]`; the drive is an ordinary segment.
- When the second argument of `join` is absolute, it replaces the first rather than appending.

### 2.3 Filesystem Glob

```vox
List<string> txt = pathlib.globPaths("assets", "**/*.txt");
pathlib.Path dir = new pathlib.Path("assets");
List<string> md = dir.glob("docs/*.md");
```

| Function / Method | Returns | Description |
|---|---|---|
| `globPaths(string root, string pattern)` | `List<string>` | Find entries under root matching a relative glob; normalized absolute `/` paths |
| `Path.glob(string pattern)` | `List<string>` | Equivalent to `globPaths(this.raw(), pattern)`, matching relative to this path |

- Supports segment `*` (any chars), `?` (one byte) and cross-segment `**` (zero or more directory segments).
- The pattern is relative to `root`; `**/*.txt` matches root and descendants, while `sub/**/*.txt` matches any depth under sub.
- Returned paths are absolute and normalized; order is not guaranteed.
- Walks real files and directories via `Code.system.listDirRecursive`, not bundled resources; directories can match too.

## 3. The `pathlib.Path` Class

```vox
pathlib.Path p = new pathlib.Path("docs/guide/intro.md");
Debug.log(p.name());       // intro.md
Debug.log(p.parent());     // docs/guide
Debug.log(p.ext());        // .md
Debug.log(p.stem());       // intro
```

| Member | Returns | Description |
|---|---|---|
| `new Path(string s)` | `Path` | Wraps a path string |
| `raw()` | `string` | The stored path |
| `name()` | `string` | Last segment (file name) |
| `parent()` | `string` | Parent directory; `.` when there is none |
| `ext()` | `string` | Extension including the dot |
| `stem()` | `string` | File name without the extension |
| `isAbsolute()` | `bool` | Whether the path is absolute |
| `join(string child)` | `Path` | New `Path` with `child` appended |
| `normalize()` | `Path` | New normalized `Path` |
| `toPlatform()` | `Path` | New `Path` with platform separators |
| `toUnix()` | `Path` | New `Path` with `/` |
| `exists()` | `bool` | Whether the path exists on disk |
| `isFile()` | `bool` | Whether it is a regular file |
| `isDir()` | `bool` | Whether it is a directory |
| `glob(string pattern)` | `List<string>` | Find entries under this path by relative glob; normalized absolute `/` paths |
| `_string_()` | `string` | Returns `raw()` when printed or concatenated |

`join` / `normalize` / `toPlatform` / `toUnix` return new objects and leave the original untouched. `exists()`, `isFile()` and `isDir()` delegate to `Code.File`, so bundled resources count as existing.

```vox
pathlib.Path dir = new pathlib.Path("assets").join("images");
Debug.log(dir.normalize().toPlatform().raw());
```

## 4. Pitfalls

1. **`pathlib` and `path` are duplicate implementations**: same functions, same `Path` class, same behavior. Do not import both just to get another namespace; if you must, qualify everything as `path.Path` / `pathlib.Path` and `path.join` / `pathlib.join`.
2. **Returned paths use `/`**: `normalize` and `join` do not adapt to Windows; call `toPlatform` before passing paths to external tools.
3. **`dirname` returns `.` for a single segment**: `dirname("c.txt")` is `.`; `dirname("/")` is also `.`, while `dirname("/a")` is `/`.
4. **`normalize` does not inspect the filesystem**: it only folds strings and never checks whether the directory exists.
5. **`split` treats the drive as a normal segment**: parse it yourself if you need drive-aware behavior.
6. **Everything returns new values**: strings are never modified, and `Path` methods do not mutate the receiver.
