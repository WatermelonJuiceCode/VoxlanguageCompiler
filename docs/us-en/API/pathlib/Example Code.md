# pathlib — Example Code

`Code.pathlib` exposes the same path helpers and `Path` wrapper as `Code.path`: separator conversion, absolute-path checks, normalization, joining, splitting, and file-name/extension/parent extraction. The two modules have identical APIs; only the import name differs. This page uses the `pathlib.` prefix throughout; see the [pathlib API reference](pathlib.md) for full signatures and semantics.

## Import

```vox
using Code;
using Code.pathlib;
```

Call `pathlib.join(...)`, `pathlib.Path`, and so on. Since `path` and `pathlib` export the same symbol names, do not mix them in one file without qualifying each call. Every snippet below includes its own import and can be copied on its own. File-query examples create and clean up a `vox_pathlib_demo` directory — make sure it does not exist before running them.

## Minimal Runnable Example

```vox
using Code;
using Code.pathlib;

// Create a separate demo directory beside the source file; make sure it does not exist before running
pathlib.Path base = new pathlib.Path("vox_pathlib_demo");
File dir = new File(base.raw());
dir.createDirs();

pathlib.Path file = base.join("hello.txt");
File target = new File(file.raw());
target.write("hello from pathlib\n");

Debug.log("file:", file.raw());
Debug.log("exists:", string(file.exists()));
Debug.log("parent:", file.parent());
Debug.log("name:", file.name());

dir.remove();
```

## 1. Separators and Normalization

```vox
using Code;
using Code.pathlib;

string mixed = "assets\\images/../logo.png";
string clean = pathlib.normalize(mixed);                    // assets/logo.png
Debug.log("normalize:", clean);
Debug.log("toUnix:", pathlib.toUnix("C:\\work\\vox"));      // C:/work/vox
Debug.log("toPlatform:", pathlib.toPlatform(clean));        // Windows: assets\logo.png
Debug.log("separator:", pathlib.separator());

Debug.log("abs 1:", string(pathlib.isAbsolute("/opt/vox")));       // true
Debug.log("abs 2:", string(pathlib.isAbsolute("C:\\Vox")));        // true
Debug.log("abs 3:", string(pathlib.isAbsolute("src/app.v")));      // false

Debug.log("empty:", pathlib.normalize(""));                 // .
Debug.log("dots:", pathlib.normalize("a/b/../c"));          // a/c
Debug.log("root:", pathlib.normalize("/a/../../b"));        // /b
```

`normalize` always outputs `/` and does not adapt to Windows automatically; call `toPlatform` when you need native separators. It only folds strings and never touches the disk.

## 2. Joining, Splitting and Extracting

```vox
using Code;
using Code.pathlib;

string root = pathlib.join("workspace", "project");
Debug.log("join:", root);                                  // workspace/project
Debug.log("absolute wins:", pathlib.join("workspace", "C:/other"));   // C:/other
Debug.log("joinAll:", pathlib.joinAll(["docs", "zh-cn", "index.md"]));  // docs/zh-cn/index.md

foreach (string part; part in pathlib.split("docs/zh-cn/index.md")) {
    Debug.log("part:", part);                              // docs zh-cn index.md
}

Debug.log("basename:", pathlib.basename("docs/zh-cn/index.md"));   // index.md
Debug.log("dirname:", pathlib.dirname("docs/zh-cn/index.md"));     // docs/zh-cn
Debug.log("extension:", pathlib.extension("backup.tar.gz"));        // .gz
Debug.log("stem:", pathlib.stem("backup.tar.gz"));                 // backup.tar
Debug.log("hidden ext:", "[" + pathlib.extension(".gitignore") + "]");  // []

// Combination: derive an image path in the same directory tree from a page path
string page = pathlib.join("docs/guide", "intro.md");
string asset = pathlib.joinAll([pathlib.dirname(page), "images", "logo.png"]);
Debug.log("asset:", asset);                                // docs/guide/images/logo.png
```

The behavior matches `Code.path`:

- The extension is everything after the last dot; the hidden file `.gitignore` has none (returns `""`).
- `split("C:/a/b")` returns `["/", "C:", "a", "b"]`; the drive is not a special segment.
- If the second argument of `join` is absolute, it replaces the first outright rather than appending.
- Every function returns a new string and never modifies its input.

## 3. The `pathlib.Path` Class

### 3.1 Construction, Inspection and Conversion

```vox
using Code;
using Code.pathlib;

pathlib.Path root = new pathlib.Path("assets");
pathlib.Path joined = root.join("images/logo.png");
Debug.log("joined:", joined.raw());           // assets/images/logo.png

pathlib.Path img = new pathlib.Path("assets/images/../images/logo.png");

Debug.log("raw:", img.raw());                 // assets/images/../images/logo.png
Debug.log("name:", img.name());               // logo.png
Debug.log("parent:", img.parent());           // assets/images/../images
Debug.log("ext:", img.ext());                 // .png
Debug.log("stem:", img.stem());               // logo
Debug.log("isAbsolute:", string(img.isAbsolute()));
Debug.log("string:", img._string_());

pathlib.Path clean = img.normalize();         // returns a new Path
Debug.log("clean:", clean.raw());             // assets/images/logo.png
Debug.log("unix:", clean.toUnix().raw());
Debug.log("platform:", clean.toPlatform().raw());
Debug.log("root unchanged:", root.raw());     // assets
```

`join` / `normalize` / `toUnix` / `toPlatform` all return new `Path` objects and leave the original untouched; keep the returned value if you need it.

Note that `join` normalizes first: `root.join("images/../images/logo.png")` gives `assets/images/logo.png`. To keep an unnormalized spelling in `raw()`, pass it straight to the constructor (as with `img` above).

### 3.2 Disk Queries: `exists` / `isFile` / `isDir`

```vox
using Code;
using Code.pathlib;

pathlib.Path dir = new pathlib.Path("vox_pathlib_demo");
File dirFile = new File(dir.raw());
dirFile.createDirs();

pathlib.Path file = dir.join("sample.txt");
new File(file.raw()).write("sample\n");

pathlib.Path sub = dir.join("sub");
new File(sub.raw()).createDir();              // single-level directory: dir already exists

Debug.log("file exists:", string(file.exists()));
Debug.log("file isFile:", string(file.isFile()), "isDir:", string(file.isDir()));
Debug.log("dir exists:", string(dir.exists()), "isDir:", string(dir.isDir()), "isFile:", string(dir.isFile()));
Debug.log("sub exists:", string(sub.exists()), "isDir:", string(sub.isDir()));

dirFile.remove();                             // recursively delete the directory this example created
```

`exists()`, `isFile()` and `isDir()` delegate to `Code.File`, so resources bundled into the exe also count as existing for `exists()`. Each call queries the filesystem again; a `Path` caches nothing.

## 4. Working with `Code.system`

```vox
using Code;
using Code.pathlib;
using Code.system;

string dir = pathlib.join(system.getTempDir(), "vox_pathlib_example_" + string(system.getPid()));
system.createDirs(dir);

pathlib.Path file = new pathlib.Path(dir).join("data.txt");
File f = new File(file.raw());
f.write("hello\n");
Debug.log("size:", string(system.fileSize(file.raw())));

system.removeAll(dir);
```

`pathlib` output uses `/`; Vox's file APIs accept `/` on Windows too. Only call `toPlatform()` when passing a path to an external program that expects backslashes.

## Summary

**Typical workflow**: use `pathlib.join` / `normalize` to get `/`-style paths; use `pathlib.Path` for chaining and when you want to keep the original spelling; hand `new File(path.raw())` to `Code.File` for file access, or query with `Path.exists()` / `isFile()` / `isDir()`. Every write in these examples stays inside a demo directory the example creates and then deletes.

**Choosing the right call**:

- `join` joins two pieces, `joinAll` joins many, and `split` splits.
- `basename` / `name` returns the last segment, `dirname` / `parent` the parent directory, `extension` / `ext` the extension, and `stem` the extension-less name.
- `isAbsolute` (the top-level function or the `Path` method) tests for an absolute path.
- `normalize` folds `.` / `..`; `toUnix` / `toPlatform` only convert separators. All four `Path` conversion methods return new objects.

**Notes and platform limitations**:

1. **`pathlib` and `path` are duplicate implementations of the same API**: same functions, same `Path` class, same behavior — only the module name differs. Pick one; if you need both, qualify with `path.Path` / `pathlib.Path` and `path.join` / `pathlib.join`.
2. **Output style is `/`**: `normalize` and `join` do not produce Windows backslashes automatically; call `toPlatform()` before handing a path to an external tool.
3. **`dirname` returns `.` for a single segment**: `dirname("c.txt")` is `.`; `dirname("/")` is also `.`, while `dirname("/a")` is `/`.
4. **`normalize` never touches the disk**: it only folds strings and neither checks existence nor resolves symlinks.
5. **Extensions and drive letters**: `extension("archive.tar.gz")` is `.gz`; the hidden file `.gitignore` gives `""`; `split` treats a drive as an ordinary segment.
6. **`join` resets on an absolute second argument**: `join("/a", "/b")` is `/b`; be careful when joining user input.
7. **`Path` methods never mutate the object and cache nothing on disk**: every `exists()` call queries the filesystem again.
8. `exists()` / `isFile()` / `isDir()` depend on `Code.File`; pure string functions such as `normalize` never touch the filesystem.
