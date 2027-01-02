/-
`ziplib` – read and write ZIP archives through a small handle-based API, powered by miniz.

`ziplib`——基于 miniz 的 ZIP 归档读写，小巧的句柄式 API。
-/

using Code;
using Code.edit;
// extract uses absolute canonical paths; keep the module cache key fresh when the C++ bridge changes.
using ziplibFor;

extern {
    int64  vox_zip_open(string path, string mode);
    int64  vox_zip_open_from_memory(List<byte> data, string mode);
    void   vox_zip_close(int64 handle);

    FinalList<string> vox_zip_list(int64 handle);
    bool   vox_zip_contains(int64 handle, string entry);
    string vox_zip_get_info(int64 handle, string entry);

    string     vox_zip_read_text(int64 handle, string entry);
    List<byte> vox_zip_read_bytes(int64 handle, string entry);

    void   vox_zip_write_text(int64 handle, string entry, string content);
    void   vox_zip_write_bytes(int64 handle, string entry, List<byte> data);
    void   vox_zip_add_file(int64 handle, string srcPath, string archivePath);
    void   vox_zip_set_compression_level(int64 handle, int level);

    void   vox_zip_extract(int64 handle, string entry, string destPath);
    void   vox_zip_extract_all(int64 handle, string destDir);
}

/-
One entry inside a ZIP archive: path, sizes, directory flag and modification time.

ZIP 归档里的一项：路径、大小、是否目录、修改时间。
-/
class ZipEntry {
    public string path;
    public int64  size;
    public int64  compressedSize;
    public bool   isDir;
    public int64  mtime;

    /-
    Describes one archive entry.

    Args:
     - p (string): path inside the archive
     - s (int64): uncompressed size
     - cs (int64): compressed size
     - d (bool): true when the entry is a directory
     - m (int64): modification time

    创建一条归档项信息。

    参数：
     - p (string)：归档内的路径
     - s (int64)：未压缩大小
     - cs (int64)：压缩后大小
     - d (bool)：是目录时为 true
     - m (int64)：修改时间
    -/
    public self _init_(string p, int64 s, int64 cs, bool d, int64 m) {
        self.path = p;
        self.size = s;
        self.compressedSize = cs;
        self.isDir = d;
        self.mtime = m;
    }
}

/-
A handle to an open ZIP archive; open it once, then list, read, write or extract.

一个已打开 ZIP 归档的句柄；打开一次，之后就能列举、读写、解压。
-/
class Zip {
    private int64 _handle;

    /-
    Opens an existing archive for reading.

    Args:
     - path (File): the archive file

    打开一个已有归档用于读取。

    参数：
     - path (File)：归档文件
    -/
    public self _init_(File path) {
        self._handle = vox_zip_open(path.path(), "r");
    }

    /-
    Opens an archive with an explicit mode: "r" for reading, "w" for writing.

    Args:
     - path (File): the archive file
     - mode (string): "r" or "w"

    用明确的模式打开归档："r" 读取，"w" 写入。

    参数：
     - path (File)：归档文件
     - mode (string)："r" 或 "w"
    -/
    public self _init_(File path, string mode -> edit.Equal["r", "w"] & edit.Literal["r", "w"]) {
        self._handle = vox_zip_open(path.path(), mode);
    }

    // ★ 核心：从内存字节流加载
    /-
    Opens an archive straight from memory, no temporary file needed.

    Args:
     - data (List<byte>): the archive bytes

    直接从内存打开归档，不需要临时文件。

    参数：
     - data (List<byte>)：归档字节内容
    -/
    public self _init_(List<byte> data) {
        self._handle = vox_zip_open_from_memory(data, "r");
    }

    /-
    Closes the archive and frees the native handle.

    关闭归档并释放底层句柄。
    -/
    public void _del_() {
        if (self._handle >= 0) {
            vox_zip_close(self._handle);
            self._handle = -1;
        }
    }

    /-
    Called automatically when a `with` block starts; there is nothing to set up here.

    `with` 块开始时自动调用，这里不需要做任何准备。
    -/
    public void _startWith_() {
        
    }

    /-
    Called automatically when a `with` block ends, so the archive closes itself.

    `with` 块结束时自动调用，让它自动关闭归档。
    -/
    public void _endWith_() {
        self._del_();
    }

    /-
    Tells whether the archive handle is valid.

    Returns:
     - bool: true while the archive is open

    判断归档句柄是否有效。

    返回：
     - bool：归档处于打开状态时为 true
    -/
    public bool isOpen() { return self._handle >= 0; }

    /-
    Lists every entry in the archive.

    Returns:
     - FinalList<ZipEntry>: all entries, with sizes and times

    列出归档里的所有项。

    返回：
     - FinalList<ZipEntry>：所有项，包含大小和时间
    -/
    public FinalList<ZipEntry> list() {
        FinalList<string> raw = vox_zip_list(self._handle);
        List<ZipEntry> result;
        foreach (string line; line in raw) {
            List<string> p = line.split("\t");
            result.add(new ZipEntry(
                p[0], p[1].toInt64(), p[2].toInt64(), p[3] == "1", p[4].toInt64()
            ));
        }
        return result;
    }

    /-
    Checks whether an entry exists.

    Args:
     - archivePath (string): path inside the archive

    Returns:
     - bool: true when the entry is there

    判断某个项是否存在。

    参数：
     - archivePath (string)：归档内的路径

    返回：
     - bool：存在时为 true
    -/
    public bool contains(string archivePath) {
        return vox_zip_contains(self._handle, archivePath);
    }

    /-
    Looks up one entry's details.

    Args:
     - archivePath (string): path inside the archive

    Returns:
     - ZipEntry?: the entry, or null when it is not found

    查一个项的详细信息。

    参数：
     - archivePath (string)：归档内的路径

    返回：
     - ZipEntry?：对应的项，找不到时为 null
    -/
    public ZipEntry? get(string archivePath) {
        string raw = vox_zip_get_info(self._handle, archivePath);
        if (raw == "") return null;
        List<string> p = raw.split("\t");
        return new ZipEntry(p[0], p[1].toInt64(), p[2].toInt64(), p[3] == "1", p[4].toInt64());
    }

    /-
    Reads one entry as a UTF-8 string.

    Args:
     - archivePath (string): path inside the archive

    Returns:
     - string: the entry's text content

    把一个项读成 UTF-8 字符串。

    参数：
     - archivePath (string)：归档内的路径

    返回：
     - string：该项的文本内容
    -/
    public string readText(string archivePath) {
        return vox_zip_read_text(self._handle, archivePath);
    }

    /-
    Reads one entry as raw bytes.

    Args:
     - archivePath (string): path inside the archive

    Returns:
     - List<byte>: the entry's bytes

    把一个项读成原始字节。

    参数：
     - archivePath (string)：归档内的路径

    返回：
     - List<byte>：该项的字节内容
    -/
    public List<byte> readBytes(string archivePath) {
        return vox_zip_read_bytes(self._handle, archivePath);
    }

    /-
    Set the compression level for entries written after this call.
    Valid levels: -1 (default), 0 (store, no compression), 1..9 (deflate levels).
    Only valid in writer mode ("w"); calling it on a reader raises IOException.
    设置之后写入条目的压缩等级：-1 默认、0 存储、1..9 deflate 等级；只能在写入模式调用。
    -/
    public void setCompressionLevel(int level) {
        vox_zip_set_compression_level(self._handle, level);
    }

    /-
    Writes a text entry into the archive.

    Args:
     - archivePath (string): path to store inside the archive
     - content (string): the text to store

    把一段文本写进归档。

    参数：
     - archivePath (string)：在归档里的路径
     - content (string)：要写入的文本
    -/
    public void writeText(string archivePath, string content) {
        vox_zip_write_text(self._handle, archivePath, content);
    }

    /-
    Writes a byte entry into the archive.

    Args:
     - archivePath (string): path to store inside the archive
     - data (List<byte>): the bytes to store

    把一段字节写进归档。

    参数：
     - archivePath (string)：在归档里的路径
     - data (List<byte>)：要写入的字节
    -/
    public void writeBytes(string archivePath, List<byte> data) {
        vox_zip_write_bytes(self._handle, archivePath, data);
    }

    /-
    Adds a file from disk into the archive.

    Args:
     - src (File): the file on disk
     - archivePath (string): path to store inside the archive

    把磁盘上的文件加入归档。

    参数：
     - src (File)：磁盘上的文件
     - archivePath (string)：在归档里的路径
    -/
    public void addFile(File src, string archivePath) {
        vox_zip_add_file(self._handle, src.path(), archivePath);
    }

    /-
    Extracts one entry to a destination file.

    Args:
     - archivePath (string): path inside the archive
     - dest (File): where to write the extracted file

    把一个项解压到目标文件。

    参数：
     - archivePath (string)：归档内的路径
     - dest (File)：解压到哪里
    -/
    public void extract(string archivePath, File dest) {
        vox_zip_extract(self._handle, archivePath, dest.path());
    }

    /-
    Extracts the whole archive into a destination directory.

    Args:
     - destDir (File): the directory to unpack into

    把整个归档解压到目标目录。

    参数：
     - destDir (File)：解压到的目录
    -/
    public void extractAll(File destDir) {
        vox_zip_extract_all(self._handle, destDir.path());
    }
}