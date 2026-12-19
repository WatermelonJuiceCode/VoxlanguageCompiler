/-
## YAML (module)

A YAML subset parser and serializer: maps, lists, scalars, inline collections
and comments, with pretty or compact output. ✨

Supported:
- Comments, nested maps and lists
- Scalars: int, double, bool, null and string
- Quoted strings, inline lists [a, b] and inline maps {a: 1}
Not supported yet: multiple documents, anchors and aliases.

**中文**

YAML 子集解析器 + 序列化器

### 示例
```vox
using Code;
using Code.yaml;

// 1. 解析字符串
yaml.YamlValue cfg = yaml.parse("name: vox\nage: 3\nserver:\n  host: localhost\n  port: 8080");
Debug.log("name = ", cfg.get("name").asString());
Debug.log("age  = ", cfg.get("age").asInt());
Debug.log("host = ", cfg.get("server").get("host").asString());

// 2. 列表
yaml.YamlValue list = yaml.parse("- a\n- b\n- c");
Debug.log("size = ", list.size());
Debug.log("0    = ", list.at(0).asString());

// 3. 映射列表
yaml.YamlValue users = yaml.parse("- name: alice\n  age: 30\n- name: bob\n  age: 25");
Debug.log("user0 = ", users.at(0).get("name").asString());
Debug.log("user1 = ", users.at(1).get("name").asString());

// 4. 构造 + 序列化
yaml.YamlValue root = yaml.YamlValue.makeMap();
root.set("name", yaml.YamlValue.makeString("vox"));
root.set("age",  yaml.YamlValue.makeInt(3));
yaml.YamlValue tags = yaml.YamlValue.makeList();
tags.add(yaml.YamlValue.makeString("admin"));
tags.add(yaml.YamlValue.makeString("dev"));
root.set("tags", tags);
Debug.log(yaml.stringify(root));

// 5. 文件
yaml.YamlValue f = yaml.parseFile(new File("./config.yaml"));
yaml.writeFile(new File("./out.yaml"), f);
```

### 支持
- 注释 (#)
- 键值对、嵌套映射、列表
- 标量：int / double / bool / null / string
- 引号字符串（"..." 和 '...'）
- 内联列表 [a, b, c] 和内联映射 {a: 1, b: 2}
- 多文档（--- 分隔）暂不支持
- 锚点 & 别名 * 暂不支持
-/

using Code;

// ===================== YamlValue =====================

/-
One YAML value: null, bool, int, double, string, list or map.
一个 YAML 值：空、布尔、整数、浮点、字符串、列表或映射。
-/
class YamlValue {
    public int kind;      // 0=null 1=bool 2=int 3=double 4=string 5=list 6=map
    public bool b;
    public int64 i;
    public double d;
    public string s;
    public List<YamlValue> lst;
    public Dict<string, YamlValue> mp;

    /-
    Starts as null, with an empty list and map ready to use.
    初始化为 null，列表和映射都是空的。
    -/
    public void _init_() {
        self.kind = 0;
        self.b = false;
        self.i = 0;
        self.d = 0.0;
        self.s = "";
        self.lst = {};
        self.mp = {};
    }

    // ---------- 工厂 ----------
    /-
    A fresh null value.
    新建一个 null 值。
    -/
    public static YamlValue makeNull() {
        YamlValue v = new YamlValue();
        v.kind = 0;
        return v;
    }
    /-
    Wraps a bool into a value.
    把布尔值包成一个 YAML 值。
    -/
    public static YamlValue makeBool(bool x) {
        YamlValue v = new YamlValue();
        v.kind = 1; v.b = x;
        return v;
    }
    /-
    Wraps an int64 into a value.
    把整数包成一个 YAML 值。
    -/
    public static YamlValue makeInt(int64 x) {
        YamlValue v = new YamlValue();
        v.kind = 2; v.i = x;
        return v;
    }
    /-
    Wraps a double into a value.
    把浮点数包成一个 YAML 值。
    -/
    public static YamlValue makeDouble(double x) {
        YamlValue v = new YamlValue();
        v.kind = 3; v.d = x;
        return v;
    }
    /-
    Wraps a string into a value.
    把字符串包成一个 YAML 值。
    -/
    public static YamlValue makeString(string x) {
        YamlValue v = new YamlValue();
        v.kind = 4; v.s = x;
        return v;
    }
    /-
    A new empty list.
    新建一个空列表。
    -/
    public static YamlValue makeList() {
        YamlValue v = new YamlValue();
        v.kind = 5;
        return v;
    }
    /-
    A new empty map.
    新建一个空映射。
    -/
    public static YamlValue makeMap() {
        YamlValue v = new YamlValue();
        v.kind = 6;
        return v;
    }

    // ---------- 类型判断 ----------
    /-
    True when this value is null.
    这个值是 null 时为 true。
    -/
    public bool isNull()   { return self.kind == 0; }
    /-
    True for a bool.
    布尔值时返回 true。
    -/
    public bool isBool()   { return self.kind == 1; }
    /-
    True for an int.
    整数时返回 true。
    -/
    public bool isInt()    { return self.kind == 2; }
    /-
    True for a double.
    浮点数时返回 true。
    -/
    public bool isDouble() { return self.kind == 3; }
    /-
    True for a string.
    字符串时返回 true。
    -/
    public bool isString() { return self.kind == 4; }
    /-
    True for a list.
    列表时返回 true。
    -/
    public bool isList()   { return self.kind == 5; }
    /-
    True for a map.
    映射时返回 true。
    -/
    public bool isMap()    { return self.kind == 6; }

    // ---------- 取值 ----------
    /-
    Value as a bool; an int counts as true when it is not zero.
    取布尔值，整数按非 0 算 true。
    -/
    public bool asBool() {
        if (self.kind == 1) { return self.b; }
        if (self.kind == 2) { return self.i != 0; }
        return false;
    }
    /-
    Value as int64; doubles are truncated and bools give 0 or 1.
    取整数，double 会被截断，布尔给 0 或 1。
    -/
    public int64 asInt() {
        if (self.kind == 2) { return self.i; }
        if (self.kind == 3) { return (int64)self.d; }
        if (self.kind == 1) { return self.b ? 1 : 0; }
        return 0;
    }
    /-
    Value as double; ints are widened, other kinds give 0.0.
    取浮点数，整数会转成 double，其他类型给 0.0。
    -/
    public double asDouble() {
        if (self.kind == 3) { return self.d; }
        if (self.kind == 2) { return (double)self.i; }
        return 0.0;
    }
    /-
    Value as text; null comes back as the word null.
    取值文本，null 会变成字符串 null。
    -/
    public string asString() {
        if (self.kind == 4) { return self.s; }
        if (self.kind == 2) { return string(self.i); }
        if (self.kind == 3) { return string(self.d); }
        if (self.kind == 1) { return self.b ? "true" : "false"; }
        if (self.kind == 0) { return "null"; }
        return "";
    }

    // ---------- 访问 ----------
    /-
    Map value by key; a missing key gives null.
    按键取映射里的值，没有这个键就返回 null。
    参数：
     - key (string)：键名
    -/
    public YamlValue get(string key) {
        if (self.kind != 6) { return YamlValue.makeNull(); }
        if (self.mp.contains(key)) { return self.mp[key]; }
        return YamlValue.makeNull();
    }
    /-
    True when this map has the given key.
    映射里有这个键时为 true。
    -/
    public bool has(string key) {
        if (self.kind != 6) { return false; }
        return self.mp.contains(key);
    }
    /-
    List element by index; out of range gives null.
    按下标取列表元素，越界返回 null。
    -/
    public YamlValue at(int idx) {
        if (self.kind != 5) { return YamlValue.makeNull(); }
        if (idx < 0 || idx >= self.lst.size()) { return YamlValue.makeNull(); }
        return self.lst[idx];
    }
    /-
    Length of a list or map; other kinds give 0.
    列表或映射的长度，其他类型给 0。
    -/
    public int size() {
        if (self.kind == 5) { return self.lst.size(); }
        if (self.kind == 6) { return self.mp.size(); }
        return 0;
    }

    // ---------- 修改 ----------
    /-
    Sets a key in the map; does nothing when this value is not a map.
    往映射里写一个键；不是映射时什么也不做。
    -/
    public void set(string key, YamlValue v) {
        if (self.kind != 6) { return; }
        self.mp.add(key, v);
    }
    /-
    Appends to the list; does nothing when this value is not a list.
    往列表末尾加一个值；不是列表时什么也不做。
    -/
    public void add(YamlValue v) {
        if (self.kind != 5) { return; }
        self.lst.add(v);
    }
    /-
    All keys of the map; other kinds give an empty list.
    映射里的所有键，其他类型返回空列表。
    -/
    public List<string> keys() {
        if (self.kind != 6) { List<string> r = {}; return r; }
        return self.mp.keys();
    }

    // ---------- 序列化 ----------
    /-
    Pretty YAML text with a 2-space indent.
    带 2 空格缩进的漂亮 YAML 文本。
    -/
    public string stringify()        { return self._serialize(0, 2); }
    /-
    Compact YAML text without extra indentation.
    紧凑的 YAML 文本，不带多余缩进。
    -/
    public string stringifyCompact() { return self._serialize(0, 0); }

    private string _serialize(int depth, int indent) {
        if (self.kind == 0) { return "null"; }
        if (self.kind == 1) { return self.b ? "true" : "false"; }
        if (self.kind == 2) { return string(self.i); }
        if (self.kind == 3) { return string(self.d); }
        if (self.kind == 4) { return YamlValue._quoteIfNeeded(self.s); }

        if (self.kind == 5) {
            if (self.lst.size() == 0) { return "[]"; }
            string r = "";
            int i = 0;
            while (i < self.lst.size()) {
                if (i > 0) { r = r + "\n"; }
                YamlValue v = self.lst[i];
                if (v.kind == 6) {
                    // 列表里的映射：- key: value
                    string inner = v._serialize(depth + 1, indent);
                    string padD1 = YamlValue._pad(depth + 1, indent);
                    if (inner.byteSize() >= padD1.byteSize()) {
                        inner = YamlValue._pad(depth, indent) + "- " + inner.byteSubstr(padD1.byteSize());
                    }
                    r = r + inner;
                } else if (v.kind == 5) {
                    // 嵌套列表（罕见）—— 用 "-" 换行
                    r = r + YamlValue._pad(depth, indent) + "-\n" + v._serialize(depth + 1, indent);
                } else {
                    r = r + YamlValue._pad(depth, indent) + "- " + v._serialize(depth + 1, indent);
                }
                i = i + 1;
            }
            return r;
        }

        if (self.kind == 6) {
            if (self.mp.size() == 0) { return "{}"; }
            string r = "";
            List<string> ks = self.mp.keys();
            int i = 0;
            while (i < ks.size()) {
                if (i > 0) { r = r + "\n"; }
                YamlValue v = self.mp[ks[i]];
                if (v.kind == 5 && v.lst.size() > 0) {
                    // 嵌套列表
                    r = r + YamlValue._pad(depth, indent) + ks[i] + ":\n"
                          + v._serialize(depth + 1, indent);
                } else if (v.kind == 6 && v.mp.size() > 0) {
                    // 嵌套映射
                    r = r + YamlValue._pad(depth, indent) + ks[i] + ":\n"
                          + v._serialize(depth + 1, indent);
                } else {
                    // 标量或空容器
                    r = r + YamlValue._pad(depth, indent) + ks[i] + ": "
                          + v._serialize(depth + 1, indent);
                }
                i = i + 1;
            }
            return r;
        }
        return "null";
    }

    private static string _pad(int depth, int indent) {
        if (indent <= 0 || depth <= 0) { return ""; }
        string r = "";
        int i = 0;
        while (i < depth * indent) { r = r + " "; i = i + 1; }
        return r;
    }

    private static string _quoteIfNeeded(string s) {
        bool needQuote = false;
        if (s.byteSize() == 0) { needQuote = true; }
        if (s == "null" || s == "true" || s == "false" ||
            s == "~" || s == "Null" || s == "TRUE" || s == "FALSE") {
            needQuote = true;
        }
        int i = 0;
        while (i < s.byteSize()) {
            char c = (char)s.byteAt(i);
            if (c == ':' || c == '#' || c == '\n' || c == '\t' ||
                c == '"' || c == '\'' || c == '[' || c == ']' ||
                c == '{' || c == '}' || c == ',' || c == '&' ||
                c == '*' || c == '!' || c == '|' || c == '>' ||
                c == '%' || c == '@' || c == '`') {
                needQuote = true;
                break;
            }
            if (i == 0 && (c == ' ' || c == '-' || c == '?')) {
                needQuote = true;
                break;
            }
            if (i == s.byteSize() - 1 && c == ' ') {
                needQuote = true;
                break;
            }
            i = i + 1;
        }
        if (!needQuote) { return s; }

        string r = "\"";
        i = 0;
        while (i < s.byteSize()) {
            char c = (char)s.byteAt(i);
            if (c == '"')       { r = r + "\\\""; }
            else if (c == '\\') { r = r + "\\\\"; }
            else if (c == '\n') { r = r + "\\n"; }
            else if (c == '\t') { r = r + "\\t"; }
            else if (c == '\r') { r = r + "\\r"; }
            else                { r = r + string(c); }
            i = i + 1;
        }
        r = r + "\"";
        return r;
    }
}

// ===================== 解析器 =====================

/-
A hand-written YAML parser; most code just calls parse() or parseFile().
手写的 YAML 解析器，一般代码直接用 parse() 或 parseFile()。
-/
class YamlParser {
    private FinalList<string> lines;
    private int idx;

    /-
    Splits the text into lines and gets ready to parse.
    先把文本切成一行一行，准备解析。
    参数：
     - text (string)：YAML 文本
    -/
    public void _init_(string text) {
        self.lines = self._split(text);
        self.idx = 0;
    }

    private FinalList<string> _split(string text) {
        FinalList<string> r = {};
        string cur = "";
        int i = 0;
        int n = text.byteSize();
        while (i < n) {
            char c = (char)text.byteAt(i);
            if (c == '\n') {
                r.add(cur);
                cur = "";
                i = i + 1;
            } else if (c == '\r') {
                r.add(cur);
                cur = "";
                i = i + 1;
                if (i < n && (char)text.byteAt(i) == '\n') { i = i + 1; }
            } else {
                cur = cur + string(c);
                i = i + 1;
            }
        }
        if (cur.size() > 0) { r.add(cur); }
        return r;
    }

    // ---------- 工具 ----------
    private string _stripComment(string line) {
        string r = "";
        int i = 0;
        bool inS = false;
        bool inD = false;
        while (i < line.byteSize()) {
            char c = (char)line.byteAt(i);
            if (inS) {
                if (c == '\'') { inS = false; }
                r = r + string(c);
            } else if (inD) {
                if (c == '"') { inD = false; }
                r = r + string(c);
            } else if (c == '\'') {
                inS = true;
                r = r + string(c);
            } else if (c == '"') {
                inD = true;
                r = r + string(c);
            } else if (c == '#') {
                break;
            } else {
                r = r + string(c);
            }
            i = i + 1;
        }
        return r;
    }

    private int _indentOf(string line) {
        int i = 0;
        while (i < line.byteSize() && (char)line.byteAt(i) == ' ') { i = i + 1; }
        return i;
    }

    private string _trim(string s) {
        int a = 0;
        int b = s.byteSize();
        while (a < b && ((char)s.byteAt(a) == ' ' || (char)s.byteAt(a) == '\t')) { a = a + 1; }
        while (b > a && ((char)s.byteAt(b - 1) == ' ' || (char)s.byteAt(b - 1) == '\t')) { b = b - 1; }
        if (a >= b) { return ""; }
        return s.byteSubstr(a, b - a);
    }

    private void _skipBlank() {
        while (self.idx < self.lines.size()) {
            string l = self._stripComment(self.lines[self.idx]);
            if (self._trim(l).size() == 0) {
                self.idx = self.idx + 1;
            } else {
                break;
            }
        }
    }

    private int _findMapColon(string s) {
        int i = 0;
        bool inS = false;
        bool inD = false;
        while (i < s.byteSize()) {
            char c = (char)s.byteAt(i);
            if (inS) {
                if (c == '\'') { inS = false; }
            } else if (inD) {
                if (c == '"') { inD = false; }
            } else if (c == '\'') {
                inS = true;
            } else if (c == '"') {
                inD = true;
            } else if (c == ':') {
                if (i + 1 >= s.byteSize() || (char)s.byteAt(i + 1) == ' ') { return i; }
            }
            i = i + 1;
        }
        return -1;
    }

    private string _unquote(string s) {
        if (s.byteSize() >= 2) {
            char a = (char)s.byteAt(0);
            char b = (char)s.byteAt(s.byteSize() - 1);
            if ((a == '"' && b == '"') || (a == '\'' && b == '\'')) {
                string body = s.byteSubstr(1, s.byteSize() - 2);
                if (a == '"') { return self._unescapeDouble(body); }
                return body;
            }
        }
        return s;
    }

    private string _unescapeDouble(string s) {
        string r = "";
        int i = 0;
        while (i < s.byteSize()) {
            char c = (char)s.byteAt(i);
            if (c == '\\' && i + 1 < s.byteSize()) {
                char e = (char)s.byteAt(i + 1);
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

    // ---------- 入口 ----------
    /-
    Parses the text into a value tree.
    把文本解析成值树。
    返回：
     - YamlValue：根值
    -/
    public YamlValue parse() {
        self._skipBlank();
        if (self.idx >= self.lines.size()) { return YamlValue.makeNull(); }
        return self._parseNode(-1);
    }

    private YamlValue _parseNode(int parentIndent) {
        self._skipBlank();
        if (self.idx >= self.lines.size()) { return YamlValue.makeNull(); }

        string raw = self._stripComment(self.lines[self.idx]);
        int myIndent = self._indentOf(raw);
        if (myIndent <= parentIndent) { return YamlValue.makeNull(); }

        string content = raw.byteSubstr(myIndent);
        if (content.size() == 0) { return YamlValue.makeNull(); }

        // 列表？
        if ((char)content.byteAt(0) == '-' && (content.byteSize() == 1 || (char)content.byteAt(1) == ' ')) {
            return self._parseList(myIndent);
        }
        return self._parseMap(myIndent);
    }

    private YamlValue _parseMap(int indent) {
        YamlValue result = YamlValue.makeMap();
        while (self.idx < self.lines.size()) {
            string raw = self._stripComment(self.lines[self.idx]);
            int ind = self._indentOf(raw);
            if (ind < indent) { break; }
            if (ind > indent) { break; }
            string content = raw.byteSubstr(ind);
            if (content.size() == 0) { self.idx = self.idx + 1; continue; }
            if ((char)content.byteAt(0) == '-') { break; }

            int colon = self._findMapColon(content);
            if (colon < 0) { self.idx = self.idx + 1; continue; }

            string key = self._unquote(self._trim(content.byteSubstr(0, colon)));
            string valStr = self._trim(content.byteSubstr(colon + 1));
            self.idx = self.idx + 1;

            if (valStr.size() == 0) {
                YamlValue child = self._parseNode(indent);
                result.set(key, child);
            } else {
                result.set(key, self._parseScalarOrInline(valStr));
            }
        }
        return result;
    }

    private YamlValue _parseList(int indent) {
        YamlValue result = YamlValue.makeList();
        while (self.idx < self.lines.size()) {
            self._skipBlank();
            if (self.idx >= self.lines.size()) { break; }
            string raw = self._stripComment(self.lines[self.idx]);
            int ind = self._indentOf(raw);
            if (ind < indent) { break; }
            if (ind > indent) { break; }
            string content = raw.byteSubstr(ind);
            if (content.size() == 0) { self.idx = self.idx + 1; continue; }
            if ((char)content.byteAt(0) != '-') { break; }

            string rest = "";
            if (content.size() > 1) {
                rest = self._trim(content.byteSubstr(1));
            }

            if (rest.size() == 0) {
                self.idx = self.idx + 1;
                YamlValue item = self._parseNode(indent);
                result.add(item);
            } else if (self._findMapColon(rest) >= 0) {
                YamlValue item = self._parseMapInline(indent, rest);
                result.add(item);
            } else {
                result.add(self._parseScalarOrInline(rest));
                self.idx = self.idx + 1;
            }
        }
        return result;
    }

    private YamlValue _parseMapInline(int listIndent, string firstContent) {
        YamlValue result = YamlValue.makeMap();
        int mapIndent = listIndent + 2;

        int colon = self._findMapColon(firstContent);
        string key = self._unquote(self._trim(firstContent.byteSubstr(0, colon)));
        string valStr = self._trim(firstContent.byteSubstr(colon + 1));
        self.idx = self.idx + 1;

        if (valStr.size() == 0) {
            YamlValue child = self._parseNode(listIndent + 1);
            result.set(key, child);
        } else {
            result.set(key, self._parseScalarOrInline(valStr));
        }

        while (self.idx < self.lines.size()) {
            string raw = self._stripComment(self.lines[self.idx]);
            int ind = self._indentOf(raw);
            if (ind < mapIndent) { break; }
            if (ind > mapIndent) { break; }
            string content = raw.byteSubstr(ind);
            if (content.size() == 0) { self.idx = self.idx + 1; continue; }
            if ((char)content.byteAt(0) == '-') { break; }

            int colon2 = self._findMapColon(content);
            if (colon2 < 0) { break; }
            string key2 = self._unquote(self._trim(content.byteSubstr(0, colon2)));
            string valStr2 = self._trim(content.byteSubstr(colon2 + 1));
            self.idx = self.idx + 1;
            if (valStr2.size() == 0) {
                YamlValue child = self._parseNode(mapIndent);
                result.set(key2, child);
            } else {
                result.set(key2, self._parseScalarOrInline(valStr2));
            }
        }
        return result;
    }

    // ---------- 标量 / 内联 ----------
    private YamlValue _parseScalarOrInline(string s) {
        s = self._trim(s);
        if (s.byteSize() == 0) { return YamlValue.makeNull(); }

        if ((char)s.byteAt(0) == '[' && (char)s.byteAt(s.byteSize() - 1) == ']') {
            return self._parseInlineList(s.byteSubstr(1, s.byteSize() - 2));
        }
        if ((char)s.byteAt(0) == '{' && (char)s.byteAt(s.byteSize() - 1) == '}') {
            return self._parseInlineMap(s.byteSubstr(1, s.byteSize() - 2));
        }
        if (s.byteSize() >= 2) {
            char a = (char)s.byteAt(0);
            char b = (char)s.byteAt(s.byteSize() - 1);
            if (a == '"' && b == '"') {
                return YamlValue.makeString(self._unescapeDouble(s.byteSubstr(1, s.byteSize() - 2)));
            }
            if (a == '\'' && b == '\'') {
                return YamlValue.makeString(s.byteSubstr(1, s.byteSize() - 2));
            }
        }

        if (s == "null" || s == "Null" || s == "NULL" || s == "~") {
            return YamlValue.makeNull();
        }
        if (s == "true" || s == "True" || s == "TRUE") {
            return YamlValue.makeBool(true);
        }
        if (s == "false" || s == "False" || s == "FALSE") {
            return YamlValue.makeBool(false);
        }
        if (self._isInt(s))   { return YamlValue.makeInt(s.toInt64()); }
        if (self._isFloat(s)) { return YamlValue.makeDouble(s.toDouble()); }
        return YamlValue.makeString(s);
    }

    private bool _isInt(string s) {
        if (s.byteSize() == 0) { return false; }
        int i = 0;
        if ((char)s.byteAt(0) == '-' || (char)s.byteAt(0) == '+') { i = 1; }
        if (i >= s.byteSize()) { return false; }
        while (i < s.byteSize()) {
            char c = (char)s.byteAt(i);
            if (c < '0' || c > '9') { return false; }
            i = i + 1;
        }
        return true;
    }

    private bool _isFloat(string s) {
        if (s.byteSize() == 0) { return false; }
        int i = 0;
        if ((char)s.byteAt(0) == '-' || (char)s.byteAt(0) == '+') { i = 1; }
        bool hasDot = false;
        bool hasE = false;
        bool hasDigit = false;
        while (i < s.byteSize()) {
            char c = (char)s.byteAt(i);
            if (c >= '0' && c <= '9') { hasDigit = true; i = i + 1; }
            else if (c == '.' && !hasDot) { hasDot = true; i = i + 1; }
            else if ((c == 'e' || c == 'E') && !hasE && hasDigit) {
                hasE = true;
                i = i + 1;
                if (i < s.byteSize() && ((char)s.byteAt(i) == '-' || (char)s.byteAt(i) == '+')) { i = i + 1; }
            }
            else { return false; }
        }
        return hasDot || hasE;
    }

    private YamlValue _parseInlineList(string s) {
        YamlValue result = YamlValue.makeList();
        FinalList<string> parts = self._splitTop(s, ',');
        int i = 0;
        while (i < parts.size()) {
            string p = self._trim(parts[i]);
            if (p.size() > 0) { result.add(self._parseScalarOrInline(p)); }
            i = i + 1;
        }
        return result;
    }

    private YamlValue _parseInlineMap(string s) {
        YamlValue result = YamlValue.makeMap();
        FinalList<string> parts = self._splitTop(s, ',');
        int i = 0;
        while (i < parts.size()) {
            string p = self._trim(parts[i]);
            if (p.size() > 0) {
                int colon = self._findMapColon(p);
                if (colon >= 0) {
                    string k = self._unquote(self._trim(p.byteSubstr(0, colon)));
                    string v = self._trim(p.byteSubstr(colon + 1));
                    result.set(k, self._parseScalarOrInline(v));
                }
            }
            i = i + 1;
        }
        return result;
    }

    private FinalList<string> _splitTop(string s, char delim) {
        FinalList<string> r = {};
        int depth = 0;
        bool inS = false;
        bool inD = false;
        string cur = "";
        int i = 0;
        while (i < s.byteSize()) {
            char c = (char)s.byteAt(i);
            if (inS) {
                if (c == '\'') { inS = false; }
                cur = cur + string(c);
            } else if (inD) {
                if (c == '"') { inD = false; }
                cur = cur + string(c);
            } else if (c == '\'') {
                inS = true;
                cur = cur + string(c);
            } else if (c == '"') {
                inD = true;
                cur = cur + string(c);
            } else if (c == '[' || c == '{') {
                depth = depth + 1;
                cur = cur + string(c);
            } else if (c == ']' || c == '}') {
                depth = depth - 1;
                cur = cur + string(c);
            } else if (c == delim && depth == 0) {
                r.add(cur);
                cur = "";
            } else {
                cur = cur + string(c);
            }
            i = i + 1;
        }
        r.add(cur);
        return r;
    }
}

// ===================== 顶层 API =====================

/-
Parses YAML text into a value tree.
把 YAML 文本解析成值树。
参数：
 - text (string)：YAML 文本
返回：
 - YamlValue：根值
-/
YamlValue parse(string text) {
    return new YamlParser(text).parse();
}

/-
Reads a YAML file and parses it.
读取 YAML 文件并解析。
参数：
 - file (File)：要读的文件
返回：
 - YamlValue：根值
异常：
 - FileNotFoundException：文件不存在时抛出
-/
YamlValue parseFile(File file) {
    if (!file.isExists()) {
        raise FileNotFoundException("YAML file does not exist: " + file.path());
    }
    string content = file.readAll();
    return new YamlParser(content).parse();
}

/-
Writes a value to a file as YAML.
把值以 YAML 格式写进文件。
参数：
 - file (File)：目标文件
 - v (YamlValue)：要写的值
-/
void writeFile(File file, YamlValue v) {
    file.write(v.stringify());
}

/-
Writes a value to a file as compact YAML.
把值以紧凑 YAML 格式写进文件。
参数：
 - file (File)：目标文件
 - v (YamlValue)：要写的值
-/
void writeFileCompact(File file, YamlValue v) {
    file.write(v.stringifyCompact());
}

/-
YAML text for a value.
返回某个值的 YAML 文本。
-/
string stringify(YamlValue v) {
    return v.stringify();
}

/-
Compact YAML text for a value.
返回某个值的紧凑 YAML 文本。
-/
string stringifyCompact(YamlValue v) {
    return v.stringifyCompact();
}