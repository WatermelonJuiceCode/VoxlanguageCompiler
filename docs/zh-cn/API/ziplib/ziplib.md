# ZIP 归档（ziplib/_init_.v）

`Code.ziplib` 用 miniz 提供一套句柄式的 ZIP 读写接口：打开归档后可以列举条目、读取文本/字节、写入新条目、把磁盘文件加进归档，或把内容解压到目录。它既支持磁盘上的 `.zip`，也支持直接从内存字节打开——配合 `Code.cryptolib` 做加密资源包很方便。

```vox
using Code;
using Code.ziplib;
```

## 1. 最小示例

```vox
using Code;
using Code.ziplib;

File zipFile = new File("demo.zip");
File note = new File("note.txt");
note.write("hello zip\n");

// 写入：归档先放在内存里，关闭时才落盘
ziplib.Zip writer = new ziplib.Zip(zipFile, "w");
with (writer) {
    writer.writeText("readme.txt", "hello archive");
    writer.writeBytes("data.bin", [1, 2, 3]);
    writer.addFile(note, "docs/note.txt");
}

// 读取
ziplib.Zip reader = new ziplib.Zip(zipFile);
with (reader) {
    foreach (ziplib.ZipEntry e; e in reader.list()) {
        Debug.log(e.path, string(e.size));
    }
    Debug.log("text:", reader.readText("readme.txt"));
}

note.remove();
zipFile.remove();
```

`with` 块结束时会自动关闭归档；写入模式必须在关闭时才生成最终文件，所以不要漏掉 `with` 或手动 `_del_()`。

## 2. `ziplib.ZipEntry`

归档中的一条记录：

| 字段 | 类型 | 说明 |
|---|---|---|
| `path` | `string` | 归档内的路径 |
| `size` | `int64` | 未压缩大小（字节） |
| `compressedSize` | `int64` | 压缩后大小（字节） |
| `isDir` | `bool` | 是否是目录条目 |
| `mtime` | `int64` | 修改时间（由 miniz 提供） |

```vox
ziplib.ZipEntry e = new ziplib.ZipEntry("a.txt", 10, 8, false, 0);
Debug.log(e.path, string(e.size));
```

通常不需要自己构造 `ZipEntry`，`list()` 和 `get()` 会返回它们。

## 3. 打开与关闭

| 构造 / 方法 | 说明 |
|---|---|
| `new Zip(File path)` | 以只读模式打开磁盘归档（`"r"`） |
| `new Zip(File path, string mode)` | 指定模式：`"r"` 读取，`"w"` 写入；`mode` 必须是字面量 |
| `new Zip(List<byte> data)` | 直接从内存中的 ZIP 字节打开，只读 |
| `isOpen()` | 句柄是否仍然有效 |
| `_del_()` | 关闭归档并释放句柄 |
| `_startWith_()` / `_endWith_()` | `with` 块自动调用的钩子，不需要手动调用 |

```vox
List<byte> bytes = new File("assets.zip").readBytes();
ziplib.Zip z = new ziplib.Zip(bytes);
Debug.log("open:", string(z.isOpen()));
z._del_();
```

`new Zip(File, string)` 的模式参数带编译期字面量约束，只能写 `"r"` 或 `"w"`；传其他值会在编译期或运行期报错。

## 4. 读取

| 方法 | 返回 | 说明 |
|---|---|---|
| `list()` | `FinalList<ZipEntry>` | 列出所有条目 |
| `contains(string archivePath)` | `bool` | 条目是否存在 |
| `get(string archivePath)` | `ZipEntry?` | 查单条信息，不存在时返回 `null` |
| `readText(string archivePath)` | `string` | 按 UTF-8 读取文本条目 |
| `readBytes(string archivePath)` | `List<byte>` | 读取二进制条目 |
| `extract(string archivePath, File dest)` | `void` | 把单个条目解压到目标文件 |
| `extractAll(File destDir)` | `void` | 把整个归档解压到目标目录 |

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

读取不存在的条目时，`readText` / `readBytes` 会抛 `FileNotFoundException`，`get` 返回 `null`，`contains` 返回 `false`。单条 `extract` 可以直接给裸文件名（例如 `out.txt`），也可以给带目录的路径；目标父目录不存在时会自动创建。

## 5. 写入

| 方法 | 说明 |
|---|---|
| `writeText(string archivePath, string content)` | 写入文本条目 |
| `writeBytes(string archivePath, List<byte> data)` | 写入字节条目 |
| `addFile(File src, string archivePath)` | 把磁盘文件加入归档 |
| `setCompressionLevel(int level)` | 设置后续写入的压缩等级：`-1` 默认、`0` 存储、`1..9` deflate 等级；仅写入模式可用，非法值抛 `ArgumentException` |

```vox
ziplib.Zip w = new ziplib.Zip(new File("out.zip"), "w");
with (w) {
    w.writeText("config/settings.ini", "[main]\nlevel=1");
    w.addFile(new File("logo.png"), "images/logo.png");
}
```

写入注意事项：

- 这些方法只能在 `"w"` 模式下调用；在读取模式调用会抛 `IOException`。
- 写入模式下 `list()`、`readText()`、`readBytes()`、`extract()` 都不可用；`contains()` 返回 `false`，`get()` 返回 `null`。
- 归档内容在内存中累积，`_del_()`（或 `with` 结束）时才一次性写入磁盘；程序异常退出会丢失未关闭的写入。
- 模块没有删除或替换条目的接口；需要删改时只能新建归档，把保留的条目重新写进去。
- `setCompressionLevel` 只影响调用之后写入的条目；例如 `setCompressionLevel(0)` 可做不压缩的 store 归档。

## 6. 内存归档与资源保护

`Zip(List<byte>)` 让整个流程可以留在内存里，典型用法是解密后直接打开：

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

读取模式还支持打包进 exe 的资源：如果 `new Zip(File)` 的路径命中打包资源，会直接从内存打开；`addFile` 的源文件如果被打包，也会从内存加入归档。

## 7. 注意事项

1. **写入必须关闭**：`"w"` 模式关闭时才真正写文件；忘记 `with` / `_del_()` 会得到一个不完整或根本不存在的 ZIP。
2. **会覆盖同名文件**：`new Zip(File, "w")` 关闭时用新归档覆盖目标路径，原文件内容不会保留。
3. **`extract` 目标目录会自动创建**：`dest` 可以是裸文件名（例如 `"out.txt"`）或带目录的路径，不存在的父目录会自动创建。
4. **只读归档不能写**：写入和读取是两种模式，不能边读边改；要修改就新建一个归档重新写入。
5. **`readText` 按 UTF-8 解码**：二进制条目请用 `readBytes()`，不要把图片、密文当文本读取。
6. **`get()` 可能返回 `null`**：用之前先判断，或改用 `contains()`。
7. **zip-slip 防护**：`extract` / `extractAll` 会拒绝解压到目标目录之外的条目（如包含 `../` 的路径）。
8. **条目时间**：`mtime` 由 miniz 提供，具体时区和精度取决于归档；不要用它做精确时间计算。
9. **压缩级别**：通过 `setCompressionLevel(level)` 选择后续条目的压缩等级；`-1` 是默认、`0` 是存储（store）、`1..9` 是 deflate 等级。只能在 `"w"` 模式下调用。
10. **同一归档请顺序使用**：不要多个线程同时读写同一个 `Zip`；需要并发时每个线程各开各的归档。
