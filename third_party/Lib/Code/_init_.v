/-
Vox standard library – the friendly everyday toolbox that ships with every Vox program.
Files, paths, console output, debug helpers and a few small utilities all live here.

Vox 标准库——每个 Vox 程序都自带的小工具箱 😊
文件、路径、控制台输出、调试助手和几个小工具都在这里。
-/

using debugFor;
using fileFor;

/-
Builds an integer list from 0 up to `startOrN - 1` in one-argument mode, or from
`startOrN` up to `end - 1` when more arguments are given.

Args:
 - startOrN (int): the stop value in one-argument mode, the start value otherwise
 - end (int): exclusive end value; keep 0 for one-argument mode
 - step (int): distance between neighbours; 0 gives an empty list

Returns:
 - FinalList<int>: the generated sequence

生成 0..startOrN-1（单参数）或 startOrN..end-1（多参数）的整数序列。
不支持自动反向遍历，反向请用 `rangeReverse(start, end, step)`。

参数：
 - startOrN (int)：单参数模式下是终点，多参数模式下是起点
 - end (int)：不包含的终点；单参数模式保持 0
 - step (int)：步长；为 0 时得到空列表

返回：
 - FinalList<int>：生成的整数序列 😊
-/
FinalList<int> range(int startOrN, int end=0, int step=1) {
    FinalList<int> result;
    if (step == 0) { return result; }           // 防死循环

    if (end == 0) {
        // 单参数模式：0..startOrN
        if (step > 0) {
            for (int n = 0; n < startOrN; n += step) result.add(n);
        }
        // step < 0 且 end==0：无法表达，返回空（用 rangeReverse）
    } else {
        if (step > 0) {
            for (int n = startOrN; n < end; n += step) result.add(n);
        } else {
            for (int n = startOrN; n > end; n += step) result.add(n);
        }
    }
    return result;
}

/-
Walks downward from `start` towards `end`, giving `start, start-step, start-2*step, ...`
but never including `end`.

Args:
 - start (int): first value of the sequence
 - end (int): exclusive lower bound
 - step (int): how far to jump each round; must be positive

Returns:
 - FinalList<int>: the descending sequence

反向遍历：start, start-step, start-2*step, ...（不包含 end），step <= 0 时返回空列表。

参数：
 - start (int)：序列的第一个值
 - end (int)：不包含的下界
 - step (int)：每轮减少的步长，必须为正数

返回：
 - FinalList<int>：递减序列
-/
FinalList<int> rangeReverse(int start, int end, int step=1) {
    FinalList<int> result;
    if (step <= 0) { return result; }
    for (int n = start; n > end; n -= step) result.add(n);
    return result;
}

// ---- extern 声明一组 C 风格标准库函数 ----
extern {
    string vox_file_resolve_path(string path, bool useExecutionDir);
    bool  vox_file_exists(string path);
    bool  vox_file_is_dir(string path);
    bool  vox_file_is_file(string path);
    int   vox_file_size(string path);

    void  vox_file_create(string path);
    void  vox_file_create_dir(string path);
    void  vox_file_create_dirs(string path);

    void  vox_file_remove(string path);
    void  vox_file_rename(string oldPath, string newPath);
    void  vox_file_copy_file(string src, string dst);
    void  vox_file_copy_dir(string src, string dst);

    string vox_file_read_all(string path);
    void   vox_file_write_all(string path, string text);
    void   vox_file_append_all(string path, string text);
    void   vox_file_write_bytes(string path, List<int> bytes);

    FinalList<string> vox_file_read_lines(string path);
    int vox_file_line_count(string path);
    List<char>        vox_file_read_chars(string path);
    List<int>         vox_file_read_bytes(string p);

    // Debug
    void   writeToConsole(string s, string end = "\n");
    void   writeToConsoleAndGet(string text, ref string variable);
    void   writeToConsoleError(string text, string end = "\n");
    void   writeToConsoleWarning(string text, string end = "\n");
    void   writeToConsoleSuc(string text, string end = "\n");
    void   writeToConsoleTrace(string text, string end = "\n");

    // Path
    string vox_exe_path();
    string vox_exe_dir();
    string vox_exe_name();
    string vox_source_path();
    string vox_source_dir();
    string vox_source_name();

    // ★ 打包资源读取接口
    bool   vox_is_bundled_resource(string path);
    string vox_read_bundled_text(string path);
    List<int> vox_read_bundled_bytes(string path);

    // Runtime class reflection: dynamically construct a class from its name and Any arguments.
    any vox_any_new(string className, List<any> args);
}

/-
A tiny handle around a file or directory path, with friendly helpers for reading,
writing, copying and deleting things on disk.

一个围绕文件/目录路径的小封装，读写、复制、删除都能直接用。
-/
class File {
    private string filePath;
    private bool _isNull;
    private bool _useExecutionDir;

    /-
    Creates an empty `File` object that does not point at any path yet.

    创建一个还没有路径的空 `File` 对象。
    -/
    public self _init_() {
        self.filePath = "";
        self._isNull = false;
        self._useExecutionDir = false;
    }

    /-
    Creates a `File` object that points at `path`; nothing is touched on disk yet.

    Args:
     - path (string): the file or directory path to wrap

    创建一个指向 `path` 的 `File` 对象，此时还不会碰磁盘。

    参数：
     - path (string)：要包装的文件或目录路径
    -/
    public self _init_(string path, bool useExecutionDir=false) {
        self.filePath = path;
        self._useExecutionDir = useExecutionDir;
        self._isNull = false;
    }

    /-
    Turns this object into a string when it is printed or concatenated.

    打印或拼接时，把这个对象转成字符串。
    -/
    public string _string_() {
        return self.filePath;
    }

    /-
    Tells whether this `File` is a null placeholder rather than a real path.

    判断这个 `File` 是不是一个空的占位对象，而不是真实路径。
    -/
    public bool isNull() { return self._isNull; }

    /-
    Gets the path string this object is holding.

    Returns:
     - string: the target file path

    获取这个对象保存的路径字符串。

    返回：
     - string：目标文件路径
    -/
    public string path() {
        return self.filePath;
    }

    /-
    返回按当前模式解析后的真实路径（默认按 .v 源文件目录；useExecutionDir=true 时按运行目录）。
    -/
    public string resolvedPath() {
        return vox_file_resolve_path(self.filePath, self._useExecutionDir);
    }

    private string _ioPath() {
        return vox_file_resolve_path(self.filePath, self._useExecutionDir);
    }

    /-
    Checks whether the file or directory exists on disk; resources bundled inside the
    executable count as existing too.

    Returns:
     - bool: true when the path can be used

    检查文件或目录是否存在于磁盘上（打包进 exe 的资源也算存在）。

    返回：
     - bool：路径可用时为 true
    -/
    public bool isExists() {
        // ★ 优先检查是否是打包在 exe 内部的虚拟文件
        if (vox_is_bundled_resource(self.filePath)) {
            return true;
        }
        return vox_file_exists(self._ioPath());
    }

    /-
    Reads the whole file as one UTF-8 string.

    Returns:
     - string: the full text content

    把整个文件读成一个 UTF-8 字符串。

    返回：
     - string：完整的文本内容
    -/
    public string readAll() {
        // ★ 如果命中打包资源，直接从 exe 内存中读取
        if (vox_is_bundled_resource(self.filePath)) {
            return vox_read_bundled_text(self.filePath);
        }
        return vox_file_read_all(self._ioPath());
    }

    /-
    Reads the whole file as raw bytes — the safe choice for images and other binary data.

    Returns:
     - List<int>: the file content, one integer per byte

    把整个文件读成原始字节，处理图片等二进制数据时更稳妥。

    返回：
     - List<int>：文件内容，每个字节一个整数
    -/
    public List<int> readBytes() {
        // ★ 如果命中打包资源，直接从 exe 内存中读取
        if (vox_is_bundled_resource(self.filePath)) {
            return vox_read_bundled_bytes(self.filePath);
        }
        return vox_file_read_bytes(self._ioPath());
    }

    /-
    Checks whether the path points at an existing directory.

    Returns:
     - bool: true when it is a directory

    判断路径是否指向一个已存在的目录。

    返回：
     - bool：是目录时为 true
    -/
    public bool isDir() {
        return vox_file_is_dir(self._ioPath());
    }

    /-
    Checks whether the path points at an existing regular file.

    Returns:
     - bool: true when it is a regular file

    判断路径是否指向一个已存在的普通文件。

    返回：
     - bool：是普通文件时为 true
    -/
    public bool isFile() {
        return vox_file_is_file(self._ioPath());
    }

    /-
    Tells how large the file is.

    Returns:
     - int: the file size in bytes

    返回文件的大小。

    返回：
     - int：文件的字节数
    -/
    public int size() {
        if (vox_is_bundled_resource(self.filePath)) {
            // 简单粗暴一点：如果打包了，读出来算长度
            return vox_read_bundled_text(self.filePath).size();
        }
        return vox_file_size(self._ioPath());
    }

    /-
    Checks whether this file is missing or zero bytes long.
    Returns:
     - bool: true when the file does not exist or has size 0; directories return false

    文件不存在或大小为 0 时返回 true；目录返回 false。
    -/
    public bool isEmpty() {
        if (!self.isExists()) return true;
        if (self.isDir()) return false;
        return self.size() == 0;
    }

    /-
    Reads the file and splits it into a list of lines.

    Returns:
     - FinalList<string>: one entry per line

    读取文件并按行拆成列表。

    返回：
     - FinalList<string>：每行一个元素
    -/
    /-
    Counts lines without keeping them all in memory.
    Returns:
     - int: number of lines in the file.

    只统计行数，不把每一行都读进列表，适合几万行的大文件。
    -/
    public int lineCount() {
        if (vox_is_bundled_resource(self.filePath)) {
            string text = vox_read_bundled_text(self.filePath);
            return text.split("\n").size();
        }
        return vox_file_line_count(self._ioPath());
    }

    public FinalList<string> lines() {
        if (vox_is_bundled_resource(self.filePath)) {
            string text = vox_read_bundled_text(self.filePath);
            // 按 \n 切割（这里直接借用 String 的 split）
            return text.split("\n");
        }
        return vox_file_read_lines(self._ioPath());
    }

    /-
    Creates an empty regular file at this path.

    在这个路径创建一个空文件。
    -/
    public void create() {
        vox_file_create(self._ioPath());
    }

    /-
    Creates a single directory at this path; its parent must already exist.

    在当前路径创建单层目录（父目录需要已存在）。
    -/
    public void createDir() {
        vox_file_create_dir(self._ioPath());
    }

    /-
    Creates the directory and every missing parent along the way, like `mkdir -p`.

    创建目录以及沿途缺失的父目录，相当于 `mkdir -p`。
    -/
    public void createDirs() {
        vox_file_create_dirs(self._ioPath());
    }

    /-
    Deletes the file or directory at this path.

    删除当前路径的文件或目录。
    -/
    public void remove() {
        vox_file_remove(self._ioPath());
    }

    /-
    Renames or moves this file or directory to a new path.

    Args:
     - newName (string): the new name or destination path

    把当前文件/目录重命名或移动到新路径。

    参数：
     - newName (string)：新的名字或目标路径
    -/
    public void rename(string newName) {
        vox_file_rename(self._ioPath(), vox_file_resolve_path(newName, self._useExecutionDir));
    }

    /-
    Copies this file's content to the given destination.

    Args:
     - dest (string): where the copy should go

    把文件内容复制到指定目标。

    参数：
     - dest (string)：复制到哪里
    -/
    public void copyFile(string dest) {
        vox_file_copy_file(self._ioPath(), vox_file_resolve_path(dest, self._useExecutionDir));
    }

    /-
    Recursively copies this directory and everything inside it to the target path.

    Args:
     - dest (string): the destination directory path

    把这个目录连同里面的内容递归复制到目标路径。

    参数：
     - dest (string)：目标目录路径
    -/
    public void copyDir(string dest) {
        vox_file_copy_dir(self._ioPath(), vox_file_resolve_path(dest, self._useExecutionDir));
    }

    /-
    Overwrites the file content with `text`.

    Args:
     - text (string): the new content

    用 `text` 覆盖写入文件内容。

    参数：
     - text (string)：新的文件内容
    -/
    public void write(string text) {
        vox_file_write_all(self._ioPath(), text);
    }

    /-
    Adds `text` to the end of the file.

    Args:
     - text (string): the content to append

    把 `text` 追加到文件末尾。

    参数：
     - text (string)：要追加的内容
    -/
    public void append(string text) {
        vox_file_append_all(self._ioPath(), text);
    }

    /-
    Writes raw bytes into the file.

    Args:
     - bytes (List<int>): the byte values to write

    把原始字节写进文件。

    参数：
     - bytes (List<int>)：要写入的字节值
    -/
    public void writeBytes(List<int> bytes) {
        vox_file_write_bytes(self._ioPath(), bytes);
    }

    /-
    Reads the file as a list of characters.

    Returns:
     - List<char>: the characters of the file content

    把文件读成字符列表。

    返回：
     - List<char>：文件内容里的字符
    -/
    public List<char> chars() {
        return vox_file_read_chars(self._ioPath());
    }
}

// ============================================================
// ★ 获取当前程序（.exe / 可执行文件）自身的信息
// ============================================================

/-
Returns the full absolute path of the current executable file.

返回当前可执行文件的完整绝对路径。
-/
string exePath() {
    return vox_exe_path();
}

/-
Returns the directory that holds the current executable (absolute path).

返回当前可执行文件所在的目录（绝对路径）。
-/
string exeDir() {
    return vox_exe_dir();
}

/-
Returns the current executable's file name, extension included.

返回当前可执行文件的文件名（含扩展名）。
-/
string exeName() {
    return vox_exe_name();
}

/-
Wraps the current executable in a `File` object, so `readAll` and `lines` just work.

Returns:
 - File: the executable as a `File`

把当前可执行文件包装成 `File`，可以直接 `readAll` / `lines`。

返回：
 - File：可执行文件对应的 `File` 对象
-/
File exeFile() {
    return new File(vox_exe_path());
}

/-
Returns the absolute path of the main program's `.v` source file.

返回主程序 `.v` 文件的绝对路径。
-/
string sourcePath() {
    return vox_source_path();
}

/-
Returns the directory of the main program's `.v` source file.

返回主程序 `.v` 文件所在的目录。
-/
string sourceDir() {
    return vox_source_dir();
}

/-
Returns the file name of the main program's `.v` source file.

返回主程序 `.v` 文件的文件名。
-/
string sourceName() {
    return vox_source_name();
}

/-
Parses a whole string into an `int`, allowing a leading `-`.
Any stray character makes it fall back to `def` instead of guessing.

Args:
 - s (string): the text to parse
 - def (int): value returned when parsing fails

Returns:
 - int: the parsed number, or `def`

把整段字符串解析成 `int`，支持开头的负号。
遇到非法字符时直接返回 `def`，不做猜测 😊

参数：
 - s (string)：要解析的文本
 - def (int)：解析失败时返回的值

返回：
 - int：解析结果，或 `def`
-/
int stringToInt(string s, int def=0) {
    if (s.size() == 0) return def;
    int res = 0;
    bool isNeg = false;
    int start = 0;
    
    if (s.charAt(0) == "-") {
        isNeg = true;
        start = 1;
    }
    
    for (int i = start; i < s.size(); i++) {
        char c = s.charAt(i);
        if (c >= '0' && c <= '9') {
            res = res * 10 + (c - '0');
        } else {
            // 如果输入了非法字符（比如字母），直接返回默认值
            return def; 
        }
    }
    
    if (isNeg) res = -res;
    return res;
}

/-
Console helpers for quick logging and debugging — the friendly way to peek at what
your program is doing.

控制台调试小助手——想看看程序在干什么，用它最方便。
-/
class Debug {
    /-
    Joins `texts` with `sep`, then writes the result to the console followed by `end`.

    Args:
     - texts (string*): the values to join and print
     - sep (string): text placed between the values
     - end (string): text appended at the very end (a newline by default)

    用 `sep` 把 `texts` 拼起来写到控制台，最后再加上 `end`。

    参数：
     - texts (string*)：要拼接打印的内容
     - sep (string)：各段之间的分隔符
     - end (string)：末尾追加的文本（默认换行）
    -/
    public static void log(*string texts, *, string sep=" ", string end="\n") {
        string result = "";
        for (int i = 0; i < texts.size(); i++) {
            if (i == 0) {
                result += texts[i];
            } else {
                result += sep + texts[i];
            }
        }
        writeToConsole(result, end);
    }

    /-
    Prints `text` and stores whatever the user types into `variable`.

    Args:
     - text (string): the prompt shown to the user
     - variable (string, ref): receives the user's input

    打印提示文字，并把用户输入的内容写进 `variable`。

    参数：
     - text (string)：显示给用户的提示
     - variable (string, ref)：接收用户输入
    -/
    public static void vin(string text, ref string variable) {
        writeToConsoleAndGet(text, ref variable);
    }

    /-
    Appends `text` to the given file, creating it first when it is missing.

    Args:
     - text (string): the content to append
     - path (File): the file to write into

    把 `text` 追加到指定文件；文件不存在时会先创建。

    参数：
     - text (string)：要追加的内容
     - path (File)：要写入的文件
    -/
    public static void file(string text, File path) {
        if (!path.isExists()) {
            path.create();
        }
        path.append(text);
    }

    /-
    Joins `texts` with `sep` and writes them to stderr as one error line.

    Args:
     - texts (string*): the values to join and print
     - sep (string): text placed between the values
     - end (string): text appended at the very end

    用 `sep` 拼接 `texts`，作为一行错误信息写到 stderr。

    参数：
     - texts (string*)：要拼接的内容
     - sep (string)：各段之间的分隔符
     - end (string)：末尾追加的文本
    -/
    public static void error(*string texts, *, string sep=" ", string end="\n") {
        string result = "";
        for (int i = 0; i < texts.size(); i++) {
            if (i == 0) {
                result += texts[i];
            } else {
                result += sep + texts[i];
            }
        }
        writeToConsoleError(result, end);
    }

    /-
    Joins `texts` with `sep` and writes them to the console as a warning line.

    Args:
     - texts (string*): the values to join and print
     - sep (string): text placed between the values
     - end (string): text appended at the very end

    用 `sep` 拼接 `texts`，作为一行警告写到控制台。

    参数：
     - texts (string*)：要拼接的内容
     - sep (string)：各段之间的分隔符
     - end (string)：末尾追加的文本
    -/
    public static void warning(*string texts, *, string sep=" ", string end="\n") {
        string result = "";
        for (int i = 0; i < texts.size(); i++) {
            if (i == 0) {
                result += texts[i];
            } else {
                result += sep + texts[i];
            }
        }
        writeToConsoleWarning(result, end);
    }

    /-
    Joins `texts` with `sep` and writes them to the console as a success line.

    Args:
     - texts (string*): the values to join and print
     - sep (string): text placed between the values
     - end (string): text appended at the very end

    用 `sep` 拼接 `texts`，作为一行成功信息写到控制台。

    参数：
     - texts (string*)：要拼接的内容
     - sep (string)：各段之间的分隔符
     - end (string)：末尾追加的文本
    -/
    public static void suc(*string texts, *, string sep=" ", string end="\n") {
        string result = "";
        for (int i = 0; i < texts.size(); i++) {
            if (i == 0) {
                result += texts[i];
            } else{
                result += sep + texts[i];
            }
        }
        writeToConsoleSuc(result, end);
    }

    /-
    Joins `texts` with `sep` and writes them to the console as a trace line.

    Args:
     - texts (string*): the values to join and print
     - sep (string): text placed between the values
     - end (string): text appended at the very end

    用 `sep` 拼接 `texts`，作为一行追踪信息写到控制台。

    参数：
     - texts (string*)：要拼接的内容
     - sep (string)：各段之间的分隔符
     - end (string)：末尾追加的文本
    -/
    public static void trace(*string texts, *, string sep=" ", string end="\n") {
        string result = "";
        for (int i = 0; i < texts.size(); i++) {
            if (i == 0) {
                result += texts[i];
            } else {
                result += sep + texts[i];
            }
        }
        writeToConsoleTrace(result, end);
    }
}

/-
Dynamically construct a class from its registered class name and runtime arguments.
Returns an `any` holding the new object, or null if the class is unknown/no constructor matches.

按类名和运行时参数动态实例化类，返回装有所创建对象的 `any`；类不存在或没有匹配构造函数时返回 null。
-/
any newAny(string className, *any args) {
    return vox_any_new(className, args);
}
