# ZIP Archive Example Code

This page demonstrates `Code.ziplib` with runnable Vox examples: opening archives, listing and reading entries, writing entries, extracting, and opening an archive from in-memory bytes. See [ziplib.md](./ziplib.md) for detailed signatures.

## Imports

```vox
using Code;
using Code.ziplib;
```

Call through the `ziplib.` prefix, for example `ziplib.Zip` or `ziplib.ZipEntry`. Every code block below includes both imports and can be copied and run on its own. The examples use a dedicated directory `./vox_zip_demo/` (create it first) so they do not touch your own files. They never delete anything; clean up that directory yourself when done.

> **Field and mode note**: `ZipEntry.size` is a public `int64` field, not a method, so use `e.size` (the API docs have been corrected to match). Also, the mode argument of `new Zip(File, "w")` must be a string literal: `"w"` for writing and `"r"` for reading.

## 1. Minimal Runnable Example

```vox
using Code;
using Code.ziplib;

// The example directory ./vox_zip_demo must exist; only this example's own files are written.
File zipFile = new File("./vox_zip_demo/demo.zip");
File note = new File("./vox_zip_demo/note.txt");
note.write("hello zip\n");

// Writing: the archive builds up in memory and is flushed when with ends (or at _del_())
ziplib.Zip writer = new ziplib.Zip(zipFile, "w");
with (writer) {
    writer.writeText("readme.txt", "hello archive");
    writer.addFile(note, "docs/note.txt");
}

// Reading
ziplib.Zip reader = new ziplib.Zip(zipFile);
with (reader) {
    foreach (ziplib.ZipEntry e; e in reader.list()) {
        Debug.log(e.path, string(e.size));   // e.size is a field, not e.size()
    }
    Debug.log("text:", reader.readText("readme.txt"));
}
```

A `with` block calls `_endWith_()` to close the archive automatically; `"w"` mode only produces the final file once it is closed.

## 2. `ziplib.ZipEntry`: Fields and Constructor

```vox
using Code;
using Code.ziplib;

// Constructor signature: (string path, int64 size, int64 compressedSize, bool isDir, int64 mtime)
ziplib.ZipEntry e = new ziplib.ZipEntry("docs/a.txt", 10, 8, false, 0);

Debug.log(e.path);            // docs/a.txt
Debug.log(e.size);            // 10: uncompressed size in bytes
Debug.log(e.compressedSize);  // 8: compressed size in bytes
Debug.log(e.isDir);           // false
Debug.log(e.mtime);           // 0: modification time provided by miniz

Debug.log(string(e.isDir));
```

Normally you do not construct `ZipEntry` yourself: `list()` and `get()` return them. `size`, `compressedSize`, and `mtime` all have type `int64`.

## 3. Opening and Closing: Three Constructors, `isOpen`, `_del_`, and `with` Hooks

```vox
using Code;
using Code.ziplib;

// 1) Open an existing archive on disk for reading (equivalent to mode "r")
File archiveFile = new File("./vox_zip_demo/demo.zip"); // created by example 1
ziplib.Zip byPath = new ziplib.Zip(archiveFile);
Debug.log(byPath.isOpen());  // true
byPath._del_();              // close the archive and release the handle
Debug.log(byPath.isOpen());  // false

// 2) Explicit mode: mode must be the literal "r" or "w"
ziplib.Zip explicitRead = new ziplib.Zip(archiveFile, "r");
explicitRead._del_();

// 3) Open directly from ZIP bytes in memory, read-only; no temporary file needed
List<byte> raw = archiveFile.readBytes();
ziplib.Zip fromMemory = new ziplib.Zip(raw);
with (fromMemory) {
    Debug.log(fromMemory.list().size());
}

// with calls _startWith_() / _endWith_() automatically; call them by hand only to see the hook order
ziplib.Zip manual = new ziplib.Zip(new File("./vox_zip_demo/manual.zip"), "w");
manual._startWith_();          // start hook (no-op); with calls it automatically at entry
manual.writeText("a.txt", "a");
manual._endWith_();            // end hook calls _del_() and flushes; with calls it automatically at exit
Debug.log(manual.isOpen());    // false: already closed
```

- `new Zip(File)` opens read-only; `new Zip(File, "w")` creates or replaces a write archive; `new Zip(List<byte>)` opens read-only from memory.
- `_del_()` closes manually; `_startWith_()` / `_endWith_()` are normally left to `with`.
- In write mode, make sure the archive is closed before exit (`with` or `_del_()`), or the complete archive may never reach disk.

## 4. Reading: `list`, `contains`, `get`, `readText`, `readBytes`, `extract`, `extractAll`

```vox
using Code;
using Code.ziplib;

// The example archive must exist (example 1 creates ./vox_zip_demo/demo.zip)
File archiveFile = new File("./vox_zip_demo/demo.zip");
ziplib.Zip z = new ziplib.Zip(archiveFile);

with (z) {
    FinalList<ziplib.ZipEntry> entries = z.list();
    foreach (ziplib.ZipEntry e; e in entries) {
        if (!e.isDir) {
            Debug.log(e.path, " ", string(e.size), " -> ", string(e.compressedSize));
        }
    }

    Debug.log(z.contains("readme.txt"));  // true
    Debug.log(z.contains("missing.txt")); // false

    if (z.contains("readme.txt")) {
        string text = z.readText("readme.txt");       // read a text entry as UTF-8
        List<byte> bytes = z.readBytes("readme.txt"); // read a binary entry
        Debug.log(text, string(bytes.size()));
    }

    // get returns ZipEntry?: null when missing, so check before use
    ziplib.ZipEntry info = z.get("readme.txt");
    if (info != null) {
        Debug.log(info.path, string(info.size));
    }
    if (z.get("missing.txt") == null) {
        Debug.log("missing entry");
    }

    // Extract one entry: dest may be a bare file name; missing parent directories are created
    File singleDest = new File("./vox_zip_demo/out/readme.txt");
    z.extract("readme.txt", singleDest);

    // Extract the whole archive into a destination directory (assumed to exist in the example)
    File outDir = new File("./vox_zip_demo/out_all");
    z.extractAll(outDir);
}
```

- `list()` returns all entries; `contains(path)` tests existence; `get(path)` returns `null` when missing.
- Reading a missing entry with `readText` / `readBytes` raises `FileNotFoundException`. `extract` / `extractAll` refuse entries that would land outside the destination (zip-slip protection).
- `extract` accepts a bare file name such as `out.txt` or a path with directories; missing parent directories are created.

## 5. Writing: `writeText`, `writeBytes`, `addFile`

```vox
using Code;
using Code.ziplib;

// Write mode: the archive is written at close time and replaces an existing target
File outZip = new File("./vox_zip_demo/out.zip");
File src = new File("./vox_zip_demo/note.txt"); // must exist (example 1 creates note.txt)
List<byte> payload = [1, 2, 3];

ziplib.Zip w = new ziplib.Zip(outZip, "w");
with (w) {
    w.writeText("config/settings.ini", "[main]\nlevel=1");
    w.writeBytes("data/payload.bin", payload);
    w.addFile(src, "docs/note.txt");
}
```

- `writeText(archivePath, content)` writes a text entry; `writeBytes(archivePath, data)` writes a byte entry; `addFile(src, archivePath)` adds a disk file to the archive.
- These methods work only in `"w"` mode; calling them in read mode raises `IOException`.
- In write mode, `list()`, `readText()`, `readBytes()`, and `extract()` are unavailable; `contains()` returns `false` and `get()` returns `null`.
- There is no delete or replace-entry API; to modify an archive, create a new one and write back the entries you want to keep.

## Summary

### Typical Workflow

1. **Write**: `ziplib.Zip w = new ziplib.Zip(new File("./.../out.zip"), "w");` then add entries inside `with (w)` using `writeText` / `writeBytes` / `addFile`; leaving `with` closes and flushes automatically.
2. **Read**: open with `new ziplib.Zip(new File("./.../demo.zip"))`; inside `with`, browse with `list()`, check entries with `contains` / `get`, and fetch contents with `readText` / `readBytes`.
3. **Extract**: one entry with `extract(path, destFile)`, the whole archive with `extractAll(destDir)`; missing parent directories are created automatically.
4. **In-memory archives**: `new ziplib.Zip(listOfBytes)` opens read-only directly from bytes, useful for decrypted or embedded resources; pair it with `with` for automatic closing.

### Choosing an API

- **Open**: `new Zip(File)` (read-only), `new Zip(File, "r")` / `new Zip(File, "w")` (explicit mode, must be a literal), `new Zip(List<byte>)` (read-only from memory).
- **Lifecycle**: `isOpen()` to check state, `_del_()` to close manually, `with` to drive `_startWith_()` / `_endWith_()`.
- **Browse/query**: `list()`, `contains()`, `get()`.
- **Read**: `readText()` (UTF-8 text), `readBytes()` (binary), `extract()` (one entry), `extractAll()` (whole archive).
- **Write**: `writeText()`, `writeBytes()`, `addFile()`.
- **Entry details**: the `ZipEntry` fields `path`, `size`, `compressedSize`, `isDir`, `mtime` (`size` is a field, not a method).

### Notes and Format Limits

- **Writing must be closed**: `"w"` mode writes the real file at close time; forgetting `with` / `_del_()` leaves an incomplete or missing ZIP.
- **Existing files are overwritten**: `new Zip(File, "w")` replaces the target when it closes.
- **`extract` creates parent directories**: `dest` can be a bare file name or a path with directories.
- **A read-only archive cannot be written**: writing and reading are separate modes; create a new archive to modify contents.
- **`readText` decodes as UTF-8**: use `readBytes()` for binary entries.
- **`get()` may return `null`**: check before use, or use `contains()`.
- **zip-slip protection**: `extract` / `extractAll` reject entries that would escape the destination directory (for example paths containing `../`).
- **Entry time**: `mtime` comes from miniz; its time zone and precision depend on the archive, so do not rely on it for exact time arithmetic.
- **Compression level**: writer mode exposes `setCompressionLevel(level)`: `-1` default, `0` store, `1..9` deflate; it affects later writes only.
- **Use one archive sequentially**: do not read/write the same `Zip` from multiple threads; give each thread its own archive.
- **Field note**: `ZipEntry.size` is a public field (use `e.size`); the API reference and examples now agree.
