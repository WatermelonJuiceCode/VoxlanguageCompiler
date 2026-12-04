# ZIP Archives (ziplib/_init_.v)

`Code.ziplib` provides handle-based ZIP reading and writing on top of miniz: open an archive, list entries, read text or bytes, add new entries, pull in files from disk, or extract everything to a directory. It works with `.zip` files on disk and with in-memory ZIP bytes — useful for encrypted resource packs together with `Code.cryptolib`.

```vox
using Code;
using Code.ziplib;
```

## 1. Minimal Example

```vox
using Code;
using Code.ziplib;

File zipFile = new File("demo.zip");
File note = new File("note.txt");
note.write("hello zip\n");

// Writing: the archive is built in memory and flushed on close
ziplib.Zip writer = new ziplib.Zip(zipFile, "w");
with (writer) {
    writer.writeText("readme.txt", "hello archive");
    writer.writeBytes("data.bin", [1, 2, 3]);
    writer.addFile(note, "docs/note.txt");
}

// Reading
ziplib.Zip reader = new ziplib.Zip(zipFile);
with (reader) {
    foreach (ziplib.ZipEntry e; e in reader.list()) {
        Debug.log(e.path, string(e.size()));
    }
    Debug.log("text:", reader.readText("readme.txt"));
}

note.remove();
zipFile.remove();
```

A `with` block closes the archive automatically. In write mode the final file only appears on close, so never skip the `with` block or the manual `_del_()`.

## 2. `ziplib.ZipEntry`

One record inside an archive:

| Field | Type | Description |
|---|---|---|
| `path` | `string` | Path inside the archive |
| `size` | `int64` | Uncompressed size in bytes |
| `compressedSize` | `int64` | Compressed size in bytes |
| `isDir` | `bool` | Whether the entry is a directory |
| `mtime` | `int64` | Modification time as reported by miniz |

```vox
ziplib.ZipEntry e = new ziplib.ZipEntry("a.txt", 10, 8, false, 0);
Debug.log(e.path, string(e.size));
```

You rarely construct `ZipEntry` yourself; `list()` and `get()` return them.

## 3. Opening and Closing

| Constructor / Method | Description |
|---|---|
| `new Zip(File path)` | Opens a disk archive read-only (`"r"`) |
| `new Zip(File path, string mode)` | Explicit mode: `"r"` to read, `"w"` to write; the mode must be a literal |
| `new Zip(List<byte> data)` | Opens in-memory ZIP bytes, read-only |
| `isOpen()` | Whether the handle is still valid |
| `_del_()` | Closes the archive and releases the handle |
| `_startWith_()` / `_endWith_()` | Hooks called by `with`; do not call them manually |

```vox
List<byte> bytes = new File("assets.zip").readBytes();
ziplib.Zip z = new ziplib.Zip(bytes);
Debug.log("open:", string(z.isOpen()));
z._del_();
```

The mode argument of `new Zip(File, string)` is constrained to the literals `"r"` and `"w"`; anything else fails at compile time or throws at runtime.

## 4. Reading

| Method | Returns | Description |
|---|---|---|
| `list()` | `FinalList<ZipEntry>` | Lists every entry |
| `contains(string archivePath)` | `bool` | Whether an entry exists |
| `get(string archivePath)` | `ZipEntry?` | Entry details, or `null` when missing |
| `readText(string archivePath)` | `string` | Reads an entry as UTF-8 text |
| `readBytes(string archivePath)` | `List<byte>` | Reads an entry as raw bytes |
| `extract(string archivePath, File dest)` | `void` | Extracts one entry to a destination file |
| `extractAll(File destDir)` | `void` | Extracts the whole archive into a directory |

```vox
ziplib.Zip z = new ziplib.Zip(new File("assets.zip"));

foreach (ziplib.ZipEntry e; e in z.list()) {
    if (!e.isDir) {
        Debug.log(e.path, string(e.size), "->", string(e.compressedSize));
    }
}

if (z.contains("config.ini")) {
    string cfg = z.readText("config.ini");
}
```

For a missing entry, `readText` / `readBytes` throw `FileNotFoundException`, `get` returns `null`, and `contains` returns `false`. Give `extract` a destination **with a parent directory** (for example `out/config.ini`): the current implementation uses the destination's parent as the zip-slip root, and a bare file name may be rejected.

## 5. Writing

| Method | Description |
|---|---|
| `writeText(string archivePath, string content)` | Writes a text entry |
| `writeBytes(string archivePath, List<byte> data)` | Writes a byte entry |
| `addFile(File src, string archivePath)` | Adds a file from disk |

```vox
ziplib.Zip w = new ziplib.Zip(new File("out.zip"), "w");
with (w) {
    w.writeText("config/settings.ini", "[main]\nlevel=1");
    w.addFile(new File("logo.png"), "images/logo.png");
}
```

Writing rules:

- These methods only work in `"w"` mode; calling them on a reader throws `IOException`.
- A writer cannot list or read: `list()`, `readText()`, `readBytes()` and `extract()` are unavailable; `contains()` returns `false` and `get()` returns `null`.
- Archive data accumulates in memory and is written to disk once on `_del_()` (or when the `with` block ends). If the program exits first, the archive is lost.
- There is no delete or replace operation; to remove an entry, rebuild the archive with the entries you want to keep.

## 6. In-Memory Archives and Resource Protection

`Zip(List<byte>)` keeps the whole flow in memory, which pairs naturally with decryption:

```vox
using Code;
using Code.ziplib;
using Code.cryptolib;

List<byte> raw = cryptolib.Crypt.decrypt(pakFile.readBytes(), "GameKey");
ziplib.Zip assets = new ziplib.Zip(raw);
with (assets) {
    Debug.log(assets.readText("config.ini"));
}
```

Read mode also supports resources bundled into the executable: if the `File` passed to `new Zip(File)` resolves to a bundled resource, it is opened from memory. Likewise, `addFile` pulls bundled source files from memory instead of disk.

## 7. Pitfalls

1. **A writer must be closed**: `"w"` mode writes the file on close; without `with` or `_del_()` you get an incomplete archive or no file at all.
2. **Existing files are overwritten**: closing `new Zip(File, "w")` replaces the destination file with the new archive.
3. **`extract` needs a real parent path**: passing just `"out.txt"` may fail the zip-slip check; prefer `"out/out.txt"` or `extractAll`.
4. **Readers cannot write**: reading and writing are separate modes, and you cannot edit an archive in place. Rebuild it instead.
5. **`readText` assumes UTF-8**: use `readBytes()` for binary entries; do not read images or ciphertext as text.
6. **`get()` can return `null`**: check before using the result, or use `contains()` first.
7. **Zip-slip protection**: `extract` / `extractAll` refuse entries that would escape the destination directory (for example paths containing `../`).
8. **Entry time**: `mtime` comes from miniz; its time zone and precision depend on the archive. Do not use it for precise time arithmetic.
9. **No compression-level option**: all writes use the default compression; you cannot select store mode or a custom level.
10. **Use one archive per thread**: do not read and write the same `Zip` from multiple threads at once; open a separate archive per thread when you need concurrency.
