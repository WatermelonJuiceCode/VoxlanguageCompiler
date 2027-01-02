/-
## INI (module)
Read and write classic .ini config files: bracketed sections, `key = value`
lines, and the usual `#` / `;` comments. Missing keys fall back to a default
you pick, so lookups stay friendly 😊

INI 配置文件解析器 + 序列化器

### 示例
```vox
using Code;
using Code.ini;

// 1. 解析
ini.IniFile f = ini.parse("[server]\nhost = localhost\nport = 8080\n\n[db]\nname = myapp");
Debug.log(f.get("server", "host"));         // localhost
Debug.log(f.get("server", "port"));         // 8080
Debug.log(f.getOr("db", "missing", "DEF")); // DEF

// 2. 修改
f.set("db", "user", "admin");
f.removeKey("server", "port");

// 3. 序列化
Debug.log(f.stringify());

// 4. 文件
ini.IniFile g = ini.parseFile(new File("./cfg.ini"));
ini.writeFile(new File("./out.ini"), g);
```

### 特性
- section、键值对、行内注释（# 与 ;）
- 引号包裹的值自动剥引号
- 空 section（无 [header] 的全局 key）
- 支持 = 与 : 两种分隔符
-/

using Code;

// ===================== 内部辅助 =====================

private string _iniTrim(string s) {
    int start = 0;
    int end = s.byteSize();
    while (start < end && ((char)s.byteAt(start) == ' ' || (char)s.byteAt(start) == '\t' || (char)s.byteAt(start) == '\r')) {
        start = start + 1;
    }
    while (end > start && ((char)s.byteAt(end - 1) == ' ' || (char)s.byteAt(end - 1) == '\t' || (char)s.byteAt(end - 1) == '\r')) {
        end = end - 1;
    }
    if (start >= end) { return ""; }
    return s.byteSubstr(start, end - start);
}

private bool _iniIsComment(string s) {
    if (s.byteSize() == 0) { return false; }
    return (char)s.byteAt(0) == ';' || (char)s.byteAt(0) == '#';
}

// 切掉行内 # 注释（但不在引号内）
private string _iniStripInlineComment(string s) {
    int i = 0;
    bool inQuote = false;
    char quoteChar = ' ';
    while (i < s.byteSize()) {
        char c = s[i];
        if (inQuote) {
            if (quoteChar == '"' && c == '\\' && i + 1 < s.byteSize()) {
                i = i + 2;
                continue;
            }
            if (c == quoteChar) { inQuote = false; }
        } else {
            if (c == '"' || c == '\'') {
                inQuote = true;
                quoteChar = c;
            } else if (c == '#' || c == ';') {
                return s.byteSubstr(0, i);
            }
        }
        i = i + 1;
    }
    return s;
}

private string _iniStripQuotes(string s) {
    if (s.byteSize() >= 2) {
        char first = (char)s.byteAt(0);
        char last = (char)s.byteAt(s.byteSize() - 1);
        if (first == '"' && last == '"') {
            string body = s.byteSubstr(1, s.byteSize() - 2);
            string r = "";
            int i = 0;
            while (i < body.byteSize()) {
                char c = (char)body.byteAt(i);
                if (c == '\\' && i + 1 < body.byteSize()) {
                    char e = (char)body.byteAt(i + 1);
                    if (e == 'n')       { r = r + "\n"; }
                    else if (e == 't')  { r = r + "\t"; }
                    else if (e == 'r')  { r = r + "\r"; }
                    else if (e == '"')  { r = r + "\""; }
                    else if (e == '\\') { r = r + "\\"; }
                    else                { r = r + string(e); }
                    i = i + 2;
                } else {
                    r = r + string(c);
                    i = i + 1;
                }
            }
            return r;
        }
        if (first == '\'' && last == '\'') {
            return s.byteSubstr(1, s.byteSize() - 2);
        }
    }
    return s;
}

// Format a value for writing; quote when needed and escape special characters.
private string _iniFormatValue(string v) {
    bool needQuote = false;
    if (v.byteSize() > 0) {
        char first = (char)v.byteAt(0);
        char last = (char)v.byteAt(v.byteSize() - 1);
        if (first == ' ' || first == '\t' || last == ' ' || last == '\t') { needQuote = true; }
    }
    int i = 0;
    while (i < v.byteSize() && !needQuote) {
        char c = (char)v.byteAt(i);
        if (c == '#' || c == ';' || c == '"' || c == '\\' || c == '\n' || c == '\r' || c == '\t') {
            needQuote = true;
        }
        i = i + 1;
    }
    if (!needQuote) { return v; }
    string r = "\"";
    i = 0;
    while (i < v.byteSize()) {
        char c = (char)v.byteAt(i);
        if (c == '\\')      { r = r + "\\\\"; }
        else if (c == '"')  { r = r + "\\\""; }
        else if (c == '\n') { r = r + "\\n"; }
        else if (c == '\r') { r = r + "\\r"; }
        else if (c == '\t') { r = r + "\\t"; }
        else                { r = r + string(c); }
        i = i + 1;
    }
    return r + "\"";
}

// ===================== IniFile 类 =====================

/-
An INI document: sections, keys and values you can read and edit in place.

一份 INI 文档：可以就地读取和修改的 section、键和值。
-/
class IniFile {
    public Dict<string, Dict<string, string>> sections;

    /-
    Create an empty document with a global section already present.

    创建一个空文档，并预先放好全局 section。
    -/
    public void _init_() {
        self.sections = {};
        self.sections.add("", {});
    }

    /-
    Get a value; an unknown section or key gives an empty string.
    Args:
     - section (string): the section name, "" for the global section
     - key (string): the key name
    Returns:
     - string: the value, or "" when it is missing

    取一个值；section 或键不存在时返回空字符串。
    参数：
     - section (string)：section 名，全局 section 用 ""
     - key (string)：键名
    返回：
     - string：键值；不存在时返回 ""
    -/
    public string get(string section, string key) {
        return self.getOr(section, key, "");
    }

    /-
    Get a value, or a fallback when the section or key is missing.
    Args:
     - section (string): the section name
     - key (string): the key name
     - dft (string): the value to use when it is missing
    Returns:
     - string: the stored value, or dft

    取一个值；section 或键不存在时返回你给的默认值。
    参数：
     - section (string)：section 名
     - key (string)：键名
     - dft (string)：找不到时使用的默认值
    返回：
     - string：存下来的值，或者 dft
    -/
    public string getOr(string section, string key, string dft) {
        if (!self.sections.contains(section)) { return dft; }
        Dict<string, string> sec = self.sections[section];
        if (!sec.contains(key)) { return dft; }
        return sec[key];
    }

    /-
    Check whether a key exists in a section.
    Args:
     - section (string): the section name
     - key (string): the key name
    Returns:
     - bool: true when both exist

    判断某个 section 里有没有这个键。
    参数：
     - section (string)：section 名
     - key (string)：键名
    返回：
     - bool：两者都存在时返回 true
    -/
    public bool has(string section, string key) {
        if (!self.sections.contains(section)) { return false; }
        return self.sections[section].contains(key);
    }

    /-
    Check whether a section exists.
    Args:
     - section (string): the section name
    Returns:
     - bool: true when the section exists

    判断某个 section 是否存在。
    参数：
     - section (string)：section 名
    返回：
     - bool：section 存在时返回 true
    -/
    public bool hasSection(string section) {
        return self.sections.contains(section);
    }

    /-
    Set a key, creating the section when it is not there yet.
    Args:
     - section (string): the section name
     - key (string): the key name
     - value (string): the value to store

    设置一个键，需要时自动创建 section。
    参数：
     - section (string)：section 名
     - key (string)：键名
     - value (string)：要保存的值
    -/
    public void set(string section, string key, string value) {
        if (!self.sections.contains(section)) {
            self.sections.add(section, {});
        }
        self.sections[section].add(key, value);
    }

    /-
    Remove one key; nothing happens when it is not there.
    Args:
     - section (string): the section name
     - key (string): the key name

    删除一个键；键不存在时什么也不做。
    参数：
     - section (string)：section 名
     - key (string)：键名
    -/
    public void removeKey(string section, string key) {
        if (!self.sections.contains(section)) { return; }
        self.sections[section].remove(key);
    }

    /-
    Remove a whole section and all of its keys.
    Args:
     - section (string): the section name

    删除整个 section 以及它下面的所有键。
    参数：
     - section (string)：section 名
    -/
    public void removeSection(string section) {
        if (self.sections.contains(section)) {
            self.sections.remove(section);
        }
    }

    /-
    List every section name in the document.
    Returns:
     - FinalList<string>: the section names

    列出文档里所有 section 名。
    返回：
     - FinalList<string>：所有 section 名
    -/
    public FinalList<string> sectionNames() {
        FinalList<string> r = {};
        foreach (string k; k in self.sections) {
            r.add(k);
        }
        return r;
    }

    /-
    List the keys inside one section.
    Args:
     - section (string): the section name
    Returns:
     - FinalList<string>: the key names, empty when the section is missing

    列出某个 section 里的所有键。
    参数：
     - section (string)：section 名
    返回：
     - FinalList<string>：键名列表；section 不存在时为空
    -/
    public FinalList<string> keyNames(string section) {
        FinalList<string> r = {};
        if (!self.sections.contains(section)) { return r; }
        Dict<string, string> sec = self.sections[section];
        foreach (string k; k in sec) {
            r.add(k);
        }
        return r;
    }

    /-
    Get one section as a Dict from key to value.
    Args:
     - section (string): the section name
    Returns:
     - Dict<string, string>: the key/value pairs, empty when it is missing

    把一个 section 取成「键到值」的字典。
    参数：
     - section (string)：section 名
    返回：
     - Dict<string, string>：键值对；section 不存在时为空
    -/
    public Dict<string, string> sectionDict(string section) {
        if (!self.sections.contains(section)) {
            Dict<string, string> empty = {};
            return empty;
        }
        return self.sections[section];
    }

    /-
    Render the document as INI text, global keys first.
    Returns:
     - string: the INI text

    把文档渲染成 INI 文本，全局键排在最前面。
    返回：
     - string：INI 文本
    -/
    public string stringify() {
        string r = "";

        // 先输出全局 section（不带 [header]）
        if (self.sections.contains("")) {
            Dict<string, string> glob = self.sections[""];
            foreach (string k; k in glob) {
                r = r + k + " = " + _iniFormatValue(glob[k]) + "\n";
            }
            if (glob.size() > 0) { r = r + "\n"; }
        }

        // 再输出各命名 section
        foreach (string sec; sec in self.sections) {
            if (sec == "") { continue; }
            r = r + "[" + sec + "]\n";
            Dict<string, string> kv = self.sections[sec];
            foreach (string k; k in kv) {
                r = r + k + " = " + _iniFormatValue(kv[k]) + "\n";
            }
            r = r + "\n";
        }

        return r;
    }

    /-
    Let the document be printed directly; same as stringify().

    让文档可以直接被打印，等价于 stringify()。
    -/
    public string _string_() {
        return self.stringify();
    }
}

// ===================== 顶层 API =====================

/-
Parse INI text into an IniFile.
Args:
 - text (string): the INI text
Returns:
 - IniFile: the parsed document
Raises:
 - ValueException: on a broken section header or a line without a separator

把 INI 文本解析成 IniFile。
参数：
 - text (string)：INI 文本
返回：
 - IniFile：解析出来的文档
异常：
 - ValueException：section 头不完整或某行缺少分隔符时抛出
-/
IniFile parse(string text) {
    if (text.byteSize() >= 3 && text.byteAt(0) == 239 && text.byteAt(1) == 187 && text.byteAt(2) == 191) { text = text.byteSubstr(3); }
    IniFile f = new IniFile();
    string currentSection = "";

    int i = 0;
    int n = text.byteSize();

    while (i < n) {
        // 读一行
        int lineStart = i;
        while (i < n && (char)text.byteAt(i) != '\n' && (char)text.byteAt(i) != '\r') {
            i = i + 1;
        }
        string line = text.byteSubstr(lineStart, i - lineStart);

        // 跳过行尾的换行（\r\n 或 \n 或 \r）
        if (i < n && (char)text.byteAt(i) == '\r') { i = i + 1; }
        if (i < n && (char)text.byteAt(i) == '\n') { i = i + 1; }

        // 去行内注释，再 trim
        line = _iniStripInlineComment(line);
        line = _iniTrim(line);

        // 空行 / 注释
        if (line.byteSize() == 0) { continue; }
        if (_iniIsComment(line)) { continue; }

        // Section 头 [name]
        if ((char)line.byteAt(0) == '[') {
            int close = -1;
            int j = 1;
            while (j < line.byteSize()) {
                if ((char)line.byteAt(j) == ']') { close = j; break; }
                j = j + 1;
            }
            if (close < 0) {
                raise ValueException("INI: missing ']' in section header: " + line);
            }
            string name = _iniTrim(line.byteSubstr(1, close - 1));
            currentSection = name;
            if (!f.sections.contains(name)) {
                f.sections.add(name, {});
            }
            continue;
        }

        // key = value 或 key : value
        int sep = -1;
        int k = 0;
        while (k < line.byteSize()) {
            if ((char)line.byteAt(k) == '=' || (char)line.byteAt(k) == ':') {
                sep = k;
                break;
            }
            k = k + 1;
        }
        if (sep < 0) {
            raise ValueException("INI: missing '=' or ':' in line: " + line);
        }

        string key = _iniTrim(line.byteSubstr(0, sep));
        string value = _iniTrim(line.byteSubstr(sep + 1, line.byteSize() - sep - 1));

        if (key.size() == 0) {
            raise ValueException("INI: empty key in line: " + line);
        }

        // 剥引号
        value = _iniStripQuotes(value);

        f.sections[currentSection].add(key, value);
    }

    return f;
}

/-
Read and parse an INI file.
Args:
 - file (File): the file to read
Returns:
 - IniFile: the parsed document
Raises:
 - FileNotFoundException: when the file does not exist

读取并解析一个 INI 文件。
参数：
 - file (File)：要读取的文件
返回：
 - IniFile：解析出来的文档
异常：
 - FileNotFoundException：文件不存在时抛出
-/
IniFile parseFile(File file) {
    if (!file.isExists()) {
        raise FileNotFoundException("INI file does not exist: " + file.path());
    }
    string content = file.readAll();
    return parse(content);
}

/-
Write the document to a file as INI text.
Args:
 - file (File): the target file
 - f (IniFile): the document to write

把文档以 INI 文本写入文件。
参数：
 - file (File)：目标文件
 - f (IniFile)：要写入的文档
-/
void writeFile(File file, IniFile f) {
    file.write(f.stringify());
}

/-
Render a document as INI text.
Args:
 - f (IniFile): the document to render
Returns:
 - string: the INI text

把文档渲染成 INI 文本。
参数：
 - f (IniFile)：要渲染的文档
返回：
 - string：INI 文本
-/
string stringify(IniFile f) {
    return f.stringify();
}
