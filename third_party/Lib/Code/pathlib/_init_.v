/-
`pathlib` – friendly helpers for working with file paths: normalise, join, split
and inspect them without worrying about `/` versus `\`.

`pathlib`——处理文件路径的小帮手：规范化、拼接、拆分和查看，不用再操心 `/` 和 `\` 的差别 😊
-/

using Code;
using Code.system;
using voxPathFor;

extern {
    string vox_path_separator();
}

// 常量
const char PATH_SLASH = '/';
const char PATH_BACKSLASH = '\\';

// ===================== 分隔符 =====================

/-
Returns the path separator used by the current platform.

Returns:
 - string: "/" on Unix-like systems, a backslash on Windows

返回当前平台使用的路径分隔符。

返回：
 - string：类 Unix 系统上是 "/"，Windows 上是反斜杠
-/
string separator() {
    return vox_path_separator();
}

// ===================== 内部辅助（避免和 Path 方法名冲突） =====================

private string _pathToUnix(string p) {
    string r = "";
    int i = 0;
    while (i < p.size()) {
        char c = p[i];
        if (c == PATH_BACKSLASH) {
            r = r + "/";
        } else {
            r = r + string(c);
        }
        i = i + 1;
    }
    return r;
}

private string _pathToPlatform(string p) {
    string unix = _pathToUnix(p);
    string sep = separator();
    if (sep == "/") { return unix; }

    string r = "";
    int i = 0;
    while (i < unix.size()) {
        char c = unix[i];
        if (c == PATH_SLASH) {
            r = r + sep;
        } else {
            r = r + string(c);
        }
        i = i + 1;
    }
    return r;
}

private bool _pathIsAbsolute(string p) {
    if (p.size() == 0) { return false; }
    if (p[0] == PATH_SLASH || p[0] == PATH_BACKSLASH) { return true; }
    if (p.size() >= 2) {
        char c0 = p[0];
        char c1 = p[1];
        if (c1 == ':') {
            if ((c0 >= 'A' && c0 <= 'Z') || (c0 >= 'a' && c0 <= 'z')) {
                return true;
            }
        }
    }
    return false;
}

private string _pathNormalize(string p) {
    p = _pathToUnix(p);
    if (p.size() == 0) { return "."; }

    bool abs = _pathIsAbsolute(p);

    string prefix = "";
    int startIdx = 0;
    if (p.size() >= 2 && p[1] == ':' &&
        ((p[0] >= 'A' && p[0] <= 'Z') || (p[0] >= 'a' && p[0] <= 'z'))) {
        prefix = p.substr(0, 2);
        startIdx = 2;
    }

    List<string> parts = {};
    int i = startIdx;
    int n = p.size();

    while (i < n) {
        while (i < n && p[i] == PATH_SLASH) { i = i + 1; }
        if (i >= n) { break; }
        int segStart = i;
        while (i < n && p[i] != PATH_SLASH) { i = i + 1; }
        string seg = p.substr(segStart, i - segStart);

        if (seg == ".") {
            // ignore
        } else if (seg == "..") {
            if (parts.size() > 0 && parts[parts.size() - 1] != "..") {
                parts.remove(parts.size() - 1);
            } else if (!abs) {
                parts.add("..");
            }
        } else {
            parts.add(seg);
        }
    }

    string r = prefix;
    if (abs) { r = r + "/"; }
    int j = 0;
    while (j < parts.size()) {
        if (j > 0) { r = r + "/"; }
        r = r + parts[j];
        j = j + 1;
    }

    if (r.size() == 0) { return "."; }
    if (r == prefix && prefix.size() > 0) { r = r + "."; }
    return r;
}

private string _pathJoin(string a, string b) {
    if (b.size() == 0) { return _pathNormalize(a); }
    if (_pathIsAbsolute(b)) { return _pathNormalize(b); }
    if (a.size() == 0) { return _pathNormalize(b); }
    return _pathNormalize(a + "/" + b);
}

// ===================== 拆分 / 提取 =====================

private int _pathLastSlash(string p) {
    int last = -1;
    int i = 0;
    while (i < p.size()) {
        if (p[i] == PATH_SLASH) { last = i; }
        i = i + 1;
    }
    return last;
}

private string _pathStripTrailing(string p) {
    while (p.size() > 0 && p[p.size() - 1] == PATH_SLASH) {
        p = p.substr(0, p.size() - 1);
    }
    return p;
}

private string _pathBasename(string p) {
    p = _pathToUnix(p);
    p = _pathStripTrailing(p);
    if (p.size() == 0) { return ""; }
    int last = _pathLastSlash(p);
    if (last < 0) { return p; }
    return p.substr(last + 1);
}

private string _pathDirname(string p) {
    p = _pathToUnix(p);
    p = _pathStripTrailing(p);
    if (p.size() == 0) { return "."; }
    int last = _pathLastSlash(p);
    if (last < 0)  { return "."; }
    if (last == 0) { return "/"; }
    return p.substr(0, last);
}

private string _pathExtension(string p) {
    string base = _pathBasename(p);
    if (base.size() == 0) { return ""; }
    int last = -1;
    int i = 0;
    while (i < base.size()) {
        if (base[i] == '.') { last = i; }
        i = i + 1;
    }
    if (last <= 0) { return ""; }
    return base.substr(last);
}

private string _pathStem(string p) {
    string base = _pathBasename(p);
    string ext = _pathExtension(p);
    if (ext.size() == 0) { return base; }
    return base.substr(0, base.size() - ext.size());
}

// ===================== 公开 API =====================

/-
Converts every backslash in `p` to a forward slash.

Args:
 - p (string): the path to convert

Returns:
 - string: the path in Unix style

把 `p` 里的反斜杠全部换成斜杠。

参数：
 - p (string)：要转换的路径

返回：
 - string：Unix 风格的路径
-/
string toUnix(string p)      { return _pathToUnix(p); }
/-
Converts the forward slashes in `p` to the separator this platform uses.

Args:
 - p (string): the path to convert

Returns:
 - string: the path in platform style

把 `p` 里的斜杠换成当前平台使用的分隔符。

参数：
 - p (string)：要转换的路径

返回：
 - string：平台风格的路径
-/
string toPlatform(string p)  { return _pathToPlatform(p); }
/-
Tells whether `p` starts from a root, such as "/x" or a drive letter like "C:".

Args:
 - p (string): the path to check

Returns:
 - bool: true when the path is absolute

判断 `p` 是否从根开始，例如 "/x" 或 "C:" 这样的盘符。

参数：
 - p (string)：要检查的路径

返回：
 - bool：绝对路径时为 true
-/
bool   isAbsolute(string p)  { return _pathIsAbsolute(p); }
/-
Cleans up `p`: switches to "/", drops "." segments and folds ".." where possible.

Args:
 - p (string): the path to clean

Returns:
 - string: the normalised path

整理 `p`：统一成 "/"、去掉 "." 段，并在可能时折叠 ".."。

参数：
 - p (string)：要整理的路径

返回：
 - string：规范化后的路径
-/
string normalize(string p)   { return _pathNormalize(p); }
/-
Joins two path pieces; an absolute `b` simply wins.

Args:
 - a (string): the base path
 - b (string): the piece to append

Returns:
 - string: the joined, normalised path

拼接两段路径；如果 `b` 是绝对路径，就直接以 `b` 为准。

参数：
 - a (string)：基础路径
 - b (string)：要接上的片段

返回：
 - string：拼接并规范化后的路径
-/
string join(string a, string b) { return _pathJoin(a, b); }
/-
Returns the last segment of `p` — the file name part.

Args:
 - p (string): the path to look at

Returns:
 - string: the final segment, or "" for an empty path

返回 `p` 的最后一段，也就是文件名部分。

参数：
 - p (string)：要查看的路径

返回：
 - string：最后一段；空路径时返回 ""
-/
string basename(string p)    { return _pathBasename(p); }
/-
Returns the parent part of `p`, or "." when there is none.

Args:
 - p (string): the path to look at

Returns:
 - string: the parent directory

返回 `p` 的父目录部分；没有父目录时返回 "."。

参数：
 - p (string)：要查看的路径

返回：
 - string：父目录
-/
string dirname(string p)     { return _pathDirname(p); }
/-
Returns the extension of `p`, dot included, or "" when there is none.

Args:
 - p (string): the path to look at

Returns:
 - string: something like ".txt"

返回 `p` 的扩展名（带点），没有扩展名时返回 ""。

参数：
 - p (string)：要查看的路径

返回：
 - string：类似 ".txt" 的扩展名
-/
string extension(string p)   { return _pathExtension(p); }
/-
Returns the file name of `p` without its extension.

Args:
 - p (string): the path to look at

Returns:
 - string: the name without the extension

返回 `p` 去掉扩展名后的文件名。

参数：
 - p (string)：要查看的路径

返回：
 - string：不含扩展名的文件名
-/
string stem(string p)        { return _pathStem(p); }

/-
Joins a whole list of path pieces into one normalised path.

Args:
 - parts (FinalList<string>): pieces to join, from left to right

Returns:
 - string: the joined path

把一整串路径片段拼成一个规范路径。

参数：
 - parts (FinalList<string>)：从左到右要拼接的片段

返回：
 - string：拼接后的路径
-/
string joinAll(FinalList<string> parts) {
    string r = "";
    int i = 0;
    while (i < parts.size()) {
        r = _pathJoin(r, parts[i]);
        i = i + 1;
    }
    return r;
}

/-
Splits `p` into its segments, keeping a leading "/" for absolute paths.

Args:
 - p (string): the path to split

Returns:
 - FinalList<string>: one entry per segment

把 `p` 拆成各段，绝对路径会保留开头的 "/"。

参数：
 - p (string)：要拆分的路径

返回：
 - FinalList<string>：每段一个元素
-/
FinalList<string> split(string p) {
    p = _pathToUnix(p);
    FinalList<string> r = {};
    if (_pathIsAbsolute(p)) { r.add("/"); }
    int i = 0;
    int n = p.size();
    while (i < n) {
        while (i < n && p[i] == PATH_SLASH) { i = i + 1; }
        if (i >= n) { break; }
        int segStart = i;
        while (i < n && p[i] != PATH_SLASH) { i = i + 1; }
        r.add(p.substr(segStart, i - segStart));
    }
    return r;
}

// ===================== Glob =====================

private bool _globMatchSegment(string text, string pattern) {
    int ti = 0;
    int pi = 0;
    int star = -1;
    int mark = 0;
    while (ti < text.size()) {
        if (pi < pattern.size() && (pattern[pi] == '?' || pattern[pi] == text[ti])) {
            ti = ti + 1;
            pi = pi + 1;
        } else if (pi < pattern.size() && pattern[pi] == '*') {
            star = pi;
            mark = ti;
            pi = pi + 1;
        } else if (star >= 0) {
            pi = star + 1;
            mark = mark + 1;
            ti = mark;
        } else {
            return false;
        }
    }
    while (pi < pattern.size() && pattern[pi] == '*') { pi = pi + 1; }
    return pi == pattern.size();
}

private FinalList<string> _globSplit(string p) {
    FinalList<string> parts = [];
    string cur = "";
    int i = 0;
    while (i < p.size()) {
        if (p[i] == '/') {
            if (cur.size() > 0) { parts.add(cur); cur = ""; }
        } else {
            cur = cur + string(p[i]);
        }
        i = i + 1;
    }
    if (cur.size() > 0) { parts.add(cur); }
    return parts;
}

private bool _globMatchParts(FinalList<string> text, int ti, FinalList<string> pat, int pi) {
    if (pi == pat.size()) { return ti == text.size(); }
    if (pat[pi] == "**") {
        if (_globMatchParts(text, ti, pat, pi + 1)) { return true; }
        if (ti < text.size()) { return _globMatchParts(text, ti + 1, pat, pi); }
        return false;
    }
    if (ti == text.size()) { return false; }
    if (!_globMatchSegment(text[ti], pat[pi])) { return false; }
    return _globMatchParts(text, ti + 1, pat, pi + 1);
}

/-
Find files and directories under root matching a glob pattern relative to root.
Supports `*`, `?` within one path segment and `**` across segments. Returned
paths are normalized absolute paths using `/` separators. Order is not guaranteed.
在 root 下按相对 glob 模式查找文件和目录；支持段内 `*`、`?` 和跨段 `**`。
返回使用 `/` 的规范化绝对路径，顺序不保证。
-/
List<string> globPaths(string root, string pattern) {
    List<string> result = [];
    string absBase = _pathNormalize(_pathToUnix(system.absolutePath(root)));
    string prefix = absBase;
    if (prefix.size() > 1 && prefix[prefix.size() - 1] == '/') {
        prefix = prefix.substr(0, prefix.size() - 1);
    }
    string pat = _pathToUnix(pattern);
    if (pat.size() > 0 && pat[0] == '/') { pat = pat.substr(1, pat.size() - 1); }
    FinalList<string> patParts = _globSplit(pat);
    List<string> entries = system.listDirRecursive(absBase);
    int i = 0;
    while (i < entries.size()) {
        string entry = _pathNormalize(_pathToUnix(entries[i]));
        bool inside = false;
        string rel = "";
        if (prefix == "/") {
            if (entry.size() > 1 && entry[0] == '/') { inside = true; rel = entry.substr(1, entry.size() - 1); }
        } else if (entry.size() > prefix.size() + 1 && entry.substr(0, prefix.size()) == prefix && entry[prefix.size()] == '/') {
            inside = true;
            rel = entry.substr(prefix.size() + 1, entry.size() - prefix.size() - 1);
        }
        if (inside) {
            FinalList<string> textParts = _globSplit(rel);
            if (_globMatchParts(textParts, 0, patParts, 0)) { result.add(entry); }
        }
        i = i + 1;
    }
    return result;
}

// ===================== Path 类 =====================

/-
A small object wrapper around one path string, offering the same helpers as methods.

一个包住路径字符串的小对象，把那些路径小工具变成方法用。
-/
class Path {
    private string _p;

    /-
    Wraps `s` in a `Path` object.

    Args:
     - s (string): the path to wrap

    用 `s` 创建一个 `Path` 对象。

    参数：
     - s (string)：要包装的路径
    -/
    public void _init_(string s) {
        self._p = s;
    }

    /-
    Returns the raw path string, exactly as stored.

    返回原样保存的路径字符串。
    -/
    public string raw()        { return self._p; }
    /-
    Returns the final segment of this path (the file name).

    Returns:
     - string: the last path segment

    返回这个路径的最后一段（文件名）。

    返回：
     - string：最后一段路径
    -/
    public string name()       { return _pathBasename(self._p); }
    /-
    Returns the parent directory of this path.

    Returns:
     - string: the parent path

    返回这个路径的父目录。

    返回：
     - string：父目录路径
    -/
    public string parent()     { return _pathDirname(self._p); }
    /-
    Returns this path's extension, dot included.

    Returns:
     - string: the extension, or ""

    返回这个路径的扩展名（带点）。

    返回：
     - string：扩展名，没有时为空字符串
    -/
    public string ext()        { return _pathExtension(self._p); }
    /-
    Returns this path's file name without its extension.

    Returns:
     - string: the stem of the file name

    返回这个路径去掉扩展名的文件名。

    返回：
     - string：文件名主干
    -/
    public string stem()       { return _pathStem(self._p); }
    /-
    Tells whether this path starts from a root.

    Returns:
     - bool: true when the path is absolute

    判断这个路径是否从根开始。

    返回：
     - bool：绝对路径时为 true
    -/
    public bool   isAbsolute() { return _pathIsAbsolute(self._p); }

    /-
    Appends `child` to this path and returns the result as a new `Path`.

    Args:
     - child (string): the child path to append

    Returns:
     - Path: the joined path

    把 `child` 接到这个路径后面，返回一个新的 `Path`。

    参数：
     - child (string)：要接上的子路径

    返回：
     - Path：拼接后的路径
    -/
    public Path join(string child) {
        return new Path(_pathJoin(self._p, child));
    }

    /-
    Returns a cleaned-up copy of this path.

    Returns:
     - Path: the normalised path

    返回这个路径整理后的副本。

    返回：
     - Path：规范化后的路径
    -/
    public Path normalize() {
        return new Path(_pathNormalize(self._p));
    }

    /-
    Returns a copy of this path using the platform's separators.

    Returns:
     - Path: the platform-style path

    返回使用平台分隔符的副本。

    返回：
     - Path：平台风格的路径
    -/
    public Path toPlatform() {
        return new Path(_pathToPlatform(self._p));
    }

    /-
    Returns a copy of this path using forward slashes.

    Returns:
     - Path: the Unix-style path

    返回使用斜杠的副本。

    返回：
     - Path：Unix 风格的路径
    -/
    public Path toUnix() {
        return new Path(_pathToUnix(self._p));
    }

    /-
    Checks whether this path exists on disk.

    Returns:
     - bool: true when it exists

    检查这个路径在磁盘上是否存在。

    返回：
     - bool：存在时为 true
    -/
    public bool exists() { return new File(self._p).isExists(); }
    /-
    Checks whether this path points at a regular file.

    Returns:
     - bool: true when it is a file

    检查这个路径是否指向普通文件。

    返回：
     - bool：是文件时为 true
    -/
    public bool isFile() { return new File(self._p).isFile(); }
    /-
    Checks whether this path points at a directory.

    Returns:
     - bool: true when it is a directory

    检查这个路径是否指向目录。

    返回：
     - bool：是目录时为 true
    -/
    public bool isDir()  { return new File(self._p).isDir(); }

    /-
    Find entries under this path matching a glob pattern relative to it.
    在本路径下按相对 glob 模式查找条目。
    -/
    public List<string> glob(string pattern) {
        return globPaths(self._p, pattern);
    }

    /-
    Returns the raw path when the object is printed or concatenated.

    打印或拼接时返回原始路径字符串。
    -/
    public string _string_() { return self._p; }
}
