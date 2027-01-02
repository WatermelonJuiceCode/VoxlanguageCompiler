/-
## toml (module)

A small TOML reader/writer: tables, arrays of tables, inline tables, strings, numbers,
booleans and datetimes. Parse some text or a file, walk the TomlValue tree with
get / at / asInt, and write it back with stringify / writeFile. 😊

## toml（配置）
小巧的 TOML 读写器：表、表数组、内联表、字符串、数字、布尔和日期时间都能读写。
把文本或文件解析成 TomlValue 树，用 get / at / asInt 取值，再通过 stringify / writeFile 写回。
-/

using Code;

// ===================== 数据模型 =====================

/-
One parsed TOML value: null, bool, int, double, string, array, table or datetime.
一个解析出来的 TOML 值：空、布尔、整数、浮点、字符串、数组、表或日期时间。
-/
class TomlValue {
    public int kind;    // 0=null, 1=bool, 2=int, 3=double, 4=string, 5=array, 6=table, 7=datetime
    public bool b;
    public int64 i;
    public double d;
    public string s;
    public List<TomlValue> arr;
    public Dict<string, TomlValue> tbl;

    /-
    Starts as null, with an empty array and table ready to use.
    初始化为 null，数组和表都是空的。
    -/
    public void _init_() {
        self.kind = 0;
        self.b = false;
        self.i = 0;
        self.d = 0.0;
        self.s = "";
        self.arr = {};
        self.tbl = {};
    }

    /-
    True when this value is null.
    这个值是 null 时为 true。
    -/
    public bool isNull()     { return self.kind == 0; }
    /-
    True for a boolean.
    布尔值时返回 true。
    -/
    public bool isBool()     { return self.kind == 1; }
    /-
    True for an integer.
    整数时返回 true。
    -/
    public bool isInt()      { return self.kind == 2; }
    /-
    True for a double.
    浮点数时返回 true。
    -/
    public bool isDouble()   { return self.kind == 3; }
    /-
    True for a string.
    字符串时返回 true。
    -/
    public bool isString()   { return self.kind == 4; }
    /-
    True for an array.
    数组时返回 true。
    -/
    public bool isArray()    { return self.kind == 5; }
    /-
    True for a table.
    表时返回 true。
    -/
    public bool isTable()    { return self.kind == 6; }
    /-
    True for a datetime.
    日期时间时返回 true。
    -/
    public bool isDateTime() { return self.kind == 7; }

    /-
    Value as a bool; anything that is not a bool gives false.
    取布尔值，不是布尔就给 false。
    -/
    public bool   asBool()   { if (self.kind == 1) { return self.b; } return false; }
    /-
    Value as int64; a double is truncated, other kinds give 0.
    取整数，double 会被截断，其他类型给 0。
    -/
    public int64  asInt()    { if (self.kind == 2) { return self.i; } if (self.kind == 3) { return (int64)self.d; } return 0; }
    /-
    Value as double; an int is widened, other kinds give 0.0.
    取浮点数，整数会转成 double，其他类型给 0.0。
    -/
    public double asDouble() { if (self.kind == 3) { return self.d; } if (self.kind == 2) { return (double)self.i; } return 0.0; }
    /-
    String or datetime as text, other kinds give an empty string.
    取字符串或日期时间文本，其他类型返回空串。
    -/
    public string asString() {
        if (self.kind == 4) { return self.s; }
        if (self.kind == 7) { return self.s; }
        return "";
    }

    /-
    Child value by key; a missing key gives null.
    按键取子值，没有这个键就返回 null。
    参数：
     - key (string)：键名
    -/
    public TomlValue get(string key) {
        if (self.kind != 6) { return TomlValue.makeNull(); }
        if (self.tbl.contains(key)) { return self.tbl[key]; }
        return TomlValue.makeNull();
    }
    /-
    True when this table has the given key.
    表里有这个键时为 true。
    -/
    public bool has(string key) {
        if (self.kind != 6) { return false; }
        return self.tbl.contains(key);
    }
    /-
    Array element by index; out of range gives null.
    按下标取数组元素，越界返回 null。
    -/
    public TomlValue at(int idx) {
        if (self.kind != 5) { return TomlValue.makeNull(); }
        if (idx < 0 || idx >= self.arr.size()) { return TomlValue.makeNull(); }
        return self.arr[idx];
    }
    /-
    Length of an array, table or string; other kinds give 0.
    数组、表或字符串的长度，其他类型给 0。
    -/
    public int size() {
        if (self.kind == 5) { return self.arr.size(); }
        if (self.kind == 6) { return self.tbl.size(); }
        if (self.kind == 4) { return self.s.size(); }
        return 0;
    }

    /-
    Readable text for this value.
    把这个值转成方便阅读的文本。
    -/
    public string _string_() {
        if (self.kind == 0) { return "null"; }
        if (self.kind == 1) { return self.b ? "true" : "false"; }
        if (self.kind == 2) { return string(self.i); }
        if (self.kind == 3) { return string(self.d); }
        if (self.kind == 4) { return self.s; }
        if (self.kind == 5) { return "[array]"; }
        if (self.kind == 6) { return "{table}"; }
        if (self.kind == 7) { return self.s; }
        return "?";
    }

    private static bool _isBareKey(string k) {
        if (k.size() == 0) { return false; }
        int i = 0;
        while (i < k.byteSize()) {
            char c = (char)k.byteAt(i);
            if ((c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') ||
                (c >= '0' && c <= '9') || c == '_' || c == '-') {
                i = i + 1;
            } else {
                return false;
            }
        }
        return true;
    }

    private static string _quoteString(string x) {
        string r = "\"";
        int i = 0;
        while (i < x.byteSize()) {
            char c = (char)x.byteAt(i);
            if (c == '\\')      { r = r + "\\\\"; }
            else if (c == '"')  { r = r + "\\\""; }
            else if (c == '\n') { r = r + "\\n"; }
            else if (c == '\r') { r = r + "\\r"; }
            else if (c == '\t') { r = r + "\\t"; }
            else if (c == '\b') { r = r + "\\b"; }
            else if (c == '\f') { r = r + "\\f"; }
            else if ((int)c >= 0 && (int)c < 32) {
                int code = (int)c;
                int hi = code / 16;
                int lo = code % 16;
                r = r + "\\u00";
                if (hi < 10) { r = r + string(char('0' + hi)); }
                else         { r = r + string(char('a' + hi - 10)); }
                if (lo < 10) { r = r + string(char('0' + lo)); }
                else         { r = r + string(char('a' + lo - 10)); }
            }
            else { r = r + string(c); }
            i = i + 1;
        }
        return r + "\"";
    }

    private static string _quoteKey(string k) {
        if (TomlValue._isBareKey(k)) { return k; }
        return TomlValue._quoteString(k);
    }

    private string _inlineValue() {
        if (self.kind == 0) {
            raise ValueException("TOML cannot represent null values");
        }
        if (self.kind == 1) { return self.b ? "true" : "false"; }
        if (self.kind == 2) { return string(self.i); }
        if (self.kind == 3) {
            string r = string(self.d);
            if (r.find(".") == -1 && r.find("e") == -1 && r.find("E") == -1 &&
                r.find("inf") == -1 && r.find("nan") == -1) {
                r = r + ".0";
            }
            return r;
        }
        if (self.kind == 4) { return TomlValue._quoteString(self.s); }
        if (self.kind == 7) { return self.s; }
        if (self.kind == 5) {
            string r = "[";
            int i = 0;
            while (i < self.arr.size()) {
                if (i > 0) { r = r + ", "; }
                r = r + self.arr[i]._inlineValue();
                i = i + 1;
            }
            return r + "]";
        }
        if (self.kind == 6) {
            if (self.tbl.size() == 0) { return "{}"; }
            string r = "{ ";
            List<string> ks = self.tbl.keys();
            int i = 0;
            while (i < ks.size()) {
                if (i > 0) { r = r + ", "; }
                r = r + TomlValue._quoteKey(ks[i]) + " = " + self.tbl[ks[i]]._inlineValue();
                i = i + 1;
            }
            return r + " }";
        }
        return "";
    }

    /-
    Serialize a TOML table to valid TOML text. Top-level keys are written one
    per line; nested tables and arrays use inline tables/arrays so arbitrary
    key names and arrays of tables round-trip through toml.parse().
    把 TOML 表序列化为合法文本：顶层键逐行写出，嵌套表和数组使用内联写法，
    任意键名和表数组都可以由 toml.parse() 读回。
    -/
    public string stringify() {
        if (self.kind != 6) {
            raise ValueException("TOML root must be a table");
        }
        string r = "";
        List<string> ks = self.tbl.keys();
        int i = 0;
        while (i < ks.size()) {
            r = r + TomlValue._quoteKey(ks[i]) + " = " + self.tbl[ks[i]]._inlineValue() + "\n";
            i = i + 1;
        }
        return r;
    }

    /-
    A fresh null value.
    新建一个 null 值。
    -/
    public static TomlValue makeNull() {
        TomlValue v = new TomlValue(); v.kind = 0; return v;
    }
    /-
    Wraps a bool into a value.
    把布尔值包成一个 TOML 值。
    -/
    public static TomlValue makeBool(bool x) {
        TomlValue v = new TomlValue(); v.kind = 1; v.b = x; return v;
    }
    /-
    Wraps an int64 into a value.
    把整数包成一个 TOML 值。
    -/
    public static TomlValue makeInt(int64 x) {
        TomlValue v = new TomlValue(); v.kind = 2; v.i = x; return v;
    }
    /-
    Wraps a double into a value.
    把浮点数包成一个 TOML 值。
    -/
    public static TomlValue makeDouble(double x) {
        TomlValue v = new TomlValue(); v.kind = 3; v.d = x; return v;
    }
    /-
    Wraps a string into a value.
    把字符串包成一个 TOML 值。
    -/
    public static TomlValue makeString(string x) {
        TomlValue v = new TomlValue(); v.kind = 4; v.s = x; return v;
    }
    /-
    A new empty array.
    新建一个空数组。
    -/
    public static TomlValue makeArray() {
        TomlValue v = new TomlValue(); v.kind = 5; return v;
    }
    /-
    A new empty table.
    新建一个空表。
    -/
    public static TomlValue makeTable() {
        TomlValue v = new TomlValue(); v.kind = 6; return v;
    }
    /-
    Wraps an ISO datetime string into a value.
    把 ISO 日期时间字符串包成一个 TOML 值。
    -/
    public static TomlValue makeDateTime(string iso) {
        TomlValue v = new TomlValue(); v.kind = 7; v.s = iso; return v;
    }
}

// ===================== 解析器 =====================

/-
A hand-written TOML parser; most code should just call the top-level parse().
手写的 TOML 解析器，一般代码直接用顶层的 parse() 就好。
-/
class TomlParser {
    private string text;
    private int pos;
    private int len;
    private FinalList<string> currentPath;
    private bool currentIsArrayTable;

    /-
    Prepares a parser for the given text.
    为这段文本准备一个解析器。
    参数：
     - t (string)：TOML 文本
    -/
    public void _init_(string t) {
        if (t.byteSize() >= 3 && t.byteAt(0) == 239 && t.byteAt(1) == 187 && t.byteAt(2) == 191) { t = t.byteSubstr(3); }
        self.text = t;
        self.pos = 0;
        self.len = t.byteSize();
        self.currentPath = {};
        self.currentIsArrayTable = false;
    }

    // ---------- 底层 ----------

    private bool eof() { return self.pos >= self.len; }
    private char peek() { if (self.eof()) { return '\0'; } return (char)self.text.byteAt(self.pos); }
    private char next() { if (self.eof()) { return '\0'; } char c = (char)self.text.byteAt(self.pos); self.pos = self.pos + 1; return c; }
    private bool isDigit(char c) { return c >= '0' && c <= '9'; }

    private void skipWs() {
        while (!self.eof()) {
            char c = self.peek();
            if (c == ' ' || c == '\t') { self.pos = self.pos + 1; } else { break; }
        }
    }
    private void skipWsAndNewlines() {
        while (!self.eof()) {
            char c = self.peek();
            if (c == ' ' || c == '\t' || c == '\r' || c == '\n') { self.pos = self.pos + 1; }
            else if (c == '#') { while (!self.eof() && self.peek() != '\n') { self.pos = self.pos + 1; } }
            else { break; }
        }
    }

    // ---------- 入口 ----------

    /-
    Parses the text and returns the root table.
    解析文本并返回根表。
    返回：
     - TomlValue：根表
    异常：
     - ValueException：语法有问题时抛出
    -/
    public TomlValue parse() {
        TomlValue root = TomlValue.makeTable();
        self.currentPath = {};
        self.currentIsArrayTable = false;

        while (true) {
            self.skipWsAndNewlines();
            if (self.eof()) { break; }
            char c = self.peek();

            if (c == '[') {
                self.next();
                bool isArrayTable = false;
                if (self.peek() == '[') {
                    isArrayTable = true;
                    self.next();
                }
                self.skipWs();
                string pathStr = self.readTablePath();
                self.skipWs();
                if (self.peek() != ']') {
                    raise ValueException("TOML: expected ']' in table header");
                }
                self.next();
                if (isArrayTable) {
                    if (self.peek() != ']') {
                        raise ValueException("TOML: expected ']]' in array-of-tables header");
                    }
                    self.next();
                }

                self.currentPath = self.splitPath(pathStr);
                self.currentIsArrayTable = isArrayTable;
                self.setupPathRec(root, self.currentPath, 0, isArrayTable);

                self.skipToLineEnd();
                continue;
            }

            FinalList<string> keyPath = self.readKeyPath();
            self.skipWs();
            if (self.peek() != '=') {
                raise ValueException("TOML: expected '=' after key");
            }
            self.next();
            self.skipWs();
            TomlValue val = self.parseValue();

            // 拼接 currentPath + keyPath
            FinalList<string> fullPath = {};
            int i = 0;
            while (i < self.currentPath.size()) { fullPath.add(self.currentPath[i]); i = i + 1; }
            i = 0;
            while (i < keyPath.size()) { fullPath.add(keyPath[i]); i = i + 1; }

            self.writeByPathRec(root, fullPath, 0, val);
            self.skipToLineEnd();
        }
        return root;
    }

    // ---------- 路径建立（表头） ----------

    // 确保 path 存在（不是数组表）
    // 如果是 isArrayTable，最后一段是数组并追加新表
    private void setupPathRec(ref TomlValue cur, FinalList<string> path, int idx, bool isArrayTable) {
        if (idx >= path.size()) { return; }
        string k = path[idx];
        bool isLast = (idx == path.size() - 1);

        // 数组表最后一段——追加新元素
        if (isLast && isArrayTable) {
            if (cur.tbl.contains(k) && cur.tbl[k].kind != 5) {
                raise ValueException("TOML: '" + k + "' already defined as non-array");
            }
            if (!cur.tbl.contains(k)) {
                cur.tbl.add(k, TomlValue.makeArray());
            }
            cur.tbl[k].arr.add(TomlValue.makeTable());
            return;
        }

        // 普通表——确保存在
        if (!cur.tbl.contains(k)) {
            cur.tbl.add(k, TomlValue.makeTable());
        }

        // 若 k 是数组（之前 [[k]]），用最后一个元素继续
        if (cur.tbl[k].kind == 5 && cur.tbl[k].arr.size() > 0) {
            int last = cur.tbl[k].arr.size() - 1;
            self.setupPathRec(cur.tbl[k].arr[last], path, idx + 1, isArrayTable);
        } else {
            self.setupPathRec(cur.tbl[k], path, idx + 1, isArrayTable);
        }
    }

    // ---------- 路径写入（键值对） ----------

    private void writeByPathRec(ref TomlValue cur, FinalList<string> path, int idx, TomlValue val) {
        string k = path[idx];
        bool isLast = (idx == path.size() - 1);

        if (isLast) {
            if (cur.tbl.contains(k)) {
                raise ValueException("TOML: duplicate key '" + k + "'");
            }
            cur.tbl.add(k, val);
            return;
        }

        // 中间路径——确保是表
        if (!cur.tbl.contains(k)) {
            cur.tbl.add(k, TomlValue.makeTable());
        }

        // 若 k 是数组（之前 [[k]]），取最后一个元素
        if (cur.tbl[k].kind == 5 && cur.tbl[k].arr.size() > 0) {
            int last = cur.tbl[k].arr.size() - 1;
            self.writeByPathRec(cur.tbl[k].arr[last], path, idx + 1, val);
        } else {
            self.writeByPathRec(cur.tbl[k], path, idx + 1, val);
        }
    }

    private FinalList<string> splitPath(string s) {
        FinalList<string> r = {};
        string cur = "";
        int i = 0;
        while (i < s.byteSize()) {
            char c = (char)s.byteAt(i);
            if (c == '.') {
                if (cur.size() > 0) { r.add(cur); cur = ""; }
            } else {
                cur = cur + string(c);
            }
            i = i + 1;
        }
        if (cur.size() > 0) { r.add(cur); }
        return r;
    }

    // ---------- 键 ----------

    private string readKey() {
        self.skipWs();
        if (self.peek() == '"') { return self.readBasicString(); }
        string r = "";
        while (!self.eof()) {
            char c = self.peek();
            if ((c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') ||
                (c >= '0' && c <= '9') || c == '_' || c == '-') {
                r = r + string(c); self.pos = self.pos + 1;
            } else { break; }
        }
        if (r.size() == 0) { raise ValueException("TOML: expected key"); }
        return r;
    }

    private FinalList<string> readKeyPath() {
        FinalList<string> r = {};
        r.add(self.readKey());
        self.skipWs();
        while (self.peek() == '.') {
            self.next();
            self.skipWs();
            r.add(self.readKey());
            self.skipWs();
        }
        return r;
    }

    private string readTablePath() {
        string r = "";
        while (!self.eof()) {
            char c = self.peek();
            if (c == ']') { break; }
            if (c == ' ' || c == '\t') { self.pos = self.pos + 1; continue; }
            r = r + string(c); self.pos = self.pos + 1;
        }
        return r;
    }

    private void skipToLineEnd() {
        while (!self.eof()) {
            char c = self.peek();
            if (c == '\n') { self.pos = self.pos + 1; return; }
            if (c == '\r' || c == ' ' || c == '\t') { self.pos = self.pos + 1; continue; }
            if (c == '#') {
                while (!self.eof() && self.peek() != '\n') { self.pos = self.pos + 1; }
                continue;
            }
            raise ValueException("TOML: unexpected character after value");
        }
    }

    // ---------- 值 ----------

    private TomlValue parseValue() {
        self.skipWs();
        char c = self.peek();

        if (c == '"') {
            if (self.pos + 2 < self.len &&
                (char)self.text.byteAt(self.pos+1) == '"' &&
                (char)self.text.byteAt(self.pos+2) == '"') {
                return TomlValue.makeString(self.readMultilineBasicString());
            }
            return TomlValue.makeString(self.readBasicString());
        }
        if (c == '\'') {
            if (self.pos + 2 < self.len &&
                (char)self.text.byteAt(self.pos+1) == '\'' &&
                (char)self.text.byteAt(self.pos+2) == '\'') {
                return TomlValue.makeString(self.readMultilineLiteralString());
            }
            return TomlValue.makeString(self.readLiteralString());
        }
        if (c == '[')  { return self.parseArray(); }
        if (c == '{')  { return self.parseInlineTable(); }
        if (c == 't' || c == 'f') { return self.parseBool(); }

        if (c >= '0' && c <= '9') {
            int dtLen = self.matchDateTime();
            if (dtLen > 0) {
                string dt = self.text.byteSubstr(self.pos - dtLen, dtLen);
                return TomlValue.makeDateTime(dt);
            }
        }
        if (c == '-' || c == '+' || c == 'i' || c == 'n' || (c >= '0' && c <= '9')) {
            return self.parseNumber();
        }

        raise ValueException("TOML: unexpected value start");
        return TomlValue.makeNull();
    }

    // ---------- 字符串 ----------

    private string readBasicString() {
        self.next();
        string r = "";
        while (!self.eof()) {
            char c = self.next();
            if (c == '"') { return r; }
            if (c == '\\') {
                r = r + self.readEscape();
            } else {
                r = r + string(c);
            }
        }
        raise ValueException("TOML: unterminated string");
        return r;
    }

    private string readLiteralString() {
        self.next();
        string r = "";
        while (!self.eof()) {
            char c = self.next();
            if (c == '\'') { return r; }
            r = r + string(c);
        }
        raise ValueException("TOML: unterminated literal string");
        return r;
    }

    // 多行基础串 """..."""（支持转义 + 行尾反斜杠）
    private string readMultilineBasicString() {
        // 消耗 """
        self.next(); self.next(); self.next();
        // 跳过第一个换行
        if (self.peek() == '\n') { self.next(); }
        else if (self.peek() == '\r') {
            self.next();
            if (self.peek() == '\n') { self.next(); }
        }

        string r = "";
        while (!self.eof()) {
            if (self.pos + 2 < self.len &&
                (char)self.text.byteAt(self.pos) == '"' &&
                (char)self.text.byteAt(self.pos+1) == '"' &&
                (char)self.text.byteAt(self.pos+2) == '"') {
                self.next(); self.next(); self.next();
                return r;
            }
            char c = self.next();
            if (c == '\\') {
                // 行尾反斜杠——吞掉换行 + 后续空白
                if (self.peek() == '\n' || self.peek() == '\r') {
                    while (!self.eof() &&
                           (self.peek() == ' ' || self.peek() == '\t' ||
                            self.peek() == '\n' || self.peek() == '\r')) {
                        self.next();
                    }
                    continue;
                }
                r = r + self.readEscape();
            } else {
                r = r + string(c);
            }
        }
        raise ValueException("TOML: unterminated multiline string");
        return r;
    }

    // 多行字面串 '''...'''
    private string readMultilineLiteralString() {
        self.next(); self.next(); self.next();
        if (self.peek() == '\n') { self.next(); }
        else if (self.peek() == '\r') {
            self.next();
            if (self.peek() == '\n') { self.next(); }
        }

        string r = "";
        while (!self.eof()) {
            if (self.pos + 2 < self.len &&
                (char)self.text.byteAt(self.pos) == '\'' &&
                (char)self.text.byteAt(self.pos+1) == '\'' &&
                (char)self.text.byteAt(self.pos+2) == '\'') {
                self.next(); self.next(); self.next();
                return r;
            }
            r = r + string(self.next());
        }
        raise ValueException("TOML: unterminated multiline literal");
        return r;
    }

    // 处理 `\` 后一个转义（不含 `\` 本身）
    private string readEscape() {
        if (self.eof()) { raise ValueException("TOML: bad escape"); }
        char e = self.next();
        if (e == 'n') { return "\n"; }
        if (e == 't') { return "\t"; }
        if (e == 'r') { return "\r"; }
        if (e == '"') { return "\""; }
        if (e == '\\') { return "\\"; }
        if (e == 'b') { return "\b"; }
        if (e == 'f') { return "\f"; }
        if (e == 'u') {
            int cp = 0;
            int k = 0;
            while (k < 4 && !self.eof()) {
                char h = self.next();
                int dv = -1;
                if (h >= '0' && h <= '9') { dv = int(h) - int('0'); }
                else if (h >= 'a' && h <= 'f') { dv = int(h) - int('a') + 10; }
                else if (h >= 'A' && h <= 'F') { dv = int(h) - int('A') + 10; }
                if (dv < 0) { raise ValueException("TOML: bad \\u escape"); }
                cp = cp * 16 + dv;
                k = k + 1;
            }
            return self.cpToUtf8(cp);
        }
        raise ValueException("TOML: unknown escape '\\" + string(e) + "'");
        return "";
    }

    private string cpToUtf8(int cp) {
        string r = "";
        if (cp < 128) {
            r = r + string(char(cp & 0x7F));
        } else if (cp < 2048) {
            r = r + string(char(0xC0 | ((cp >> 6) & 0x1F)));
            r = r + string(char(0x80 | (cp & 0x3F)));
        } else if (cp < 65536) {
            r = r + string(char(0xE0 | ((cp >> 12) & 0x0F)));
            r = r + string(char(0x80 | ((cp >> 6) & 0x3F)));
            r = r + string(char(0x80 | (cp & 0x3F)));
        } else {
            r = r + string(char(0xF0 | ((cp >> 18) & 0x07)));
            r = r + string(char(0x80 | ((cp >> 12) & 0x3F)));
            r = r + string(char(0x80 | ((cp >> 6) & 0x3F)));
            r = r + string(char(0x80 | (cp & 0x3F)));
        }
        return r;
    }

    // ---------- 日期时间 ----------

    private bool tryDigits(int n) {
        int k = 0;
        while (k < n) {
            if (self.eof()) { return false; }
            if (!self.isDigit(self.peek())) { return false; }
            self.next();
            k = k + 1;
        }
        return true;
    }

    private int matchDateTime() {
        int save = self.pos;

        // YYYY-MM-DD
        if (self.tryDigits(4)) {
            if (self.peek() == '-') {
                self.next();
                if (self.tryDigits(2) && self.peek() == '-') {
                    self.next();
                    if (self.tryDigits(2)) {
                        // 可选 T + 时间
                        if (self.peek() == 'T' || self.peek() == 't' || self.peek() == ' ') {
                            int tPos = self.pos;
                            self.next();
                            if (self.tryDigits(2) && self.peek() == ':') {
                                self.next();
                                if (self.tryDigits(2) && self.peek() == ':') {
                                    self.next();
                                    if (self.tryDigits(2)) {
                                        if (self.peek() == '.') {
                                            self.next();
                                            while (!self.eof() && self.isDigit(self.peek())) { self.next(); }
                                        }
                                        if (self.peek() == 'Z' || self.peek() == 'z') { self.next(); }
                                        else if (self.peek() == '+' || self.peek() == '-') {
                                            self.next();
                                            self.tryDigits(2);
                                            if (self.peek() == ':') {
                                                self.next();
                                                self.tryDigits(2);
                                            }
                                        }
                                        return self.pos - save;
                                    }
                                }
                            }
                            self.pos = tPos;
                        }
                        return self.pos - save;
                    }
                }
            }
        }
        self.pos = save;

        // HH:MM:SS
        if (self.tryDigits(2) && self.peek() == ':') {
            self.next();
            if (self.tryDigits(2) && self.peek() == ':') {
                self.next();
                if (self.tryDigits(2)) {
                    if (self.peek() == '.') {
                        self.next();
                        while (!self.eof() && self.isDigit(self.peek())) { self.next(); }
                    }
                    return self.pos - save;
                }
            }
        }
        self.pos = save;
        return 0;
    }

    // ---------- 数字 / bool ----------

    private TomlValue parseBool() {
        if (self.pos + 4 <= self.len && self.text.byteSubstr(self.pos, 4) == "true") {
            self.pos = self.pos + 4; return TomlValue.makeBool(true);
        }
        if (self.pos + 5 <= self.len && self.text.byteSubstr(self.pos, 5) == "false") {
            self.pos = self.pos + 5; return TomlValue.makeBool(false);
        }
        raise ValueException("TOML: bad boolean literal");
        return TomlValue.makeNull();
    }

    private TomlValue parseNumber() {
        int start = self.pos;
        bool negative = false;
        if (self.peek() == '-' || self.peek() == '+') {
            if (self.peek() == '-') { negative = true; }
            self.pos = self.pos + 1;
        }
        if (self.pos + 3 <= self.len && self.text.byteSubstr(self.pos, 3) == "inf") {
            self.pos = self.pos + 3;
            if (negative) { return TomlValue.makeDouble("-inf".toDouble()); }
            return TomlValue.makeDouble("inf".toDouble());
        }
        if (self.pos + 3 <= self.len && self.text.byteSubstr(self.pos, 3) == "nan") {
            self.pos = self.pos + 3;
            return TomlValue.makeDouble("nan".toDouble());
        }
        if (self.pos + 2 <= self.len) {
            string prefix = self.text.byteSubstr(self.pos, 2);
            int base = 0;
            if (prefix == "0x") { base = 16; }
            else if (prefix == "0o") { base = 8; }
            else if (prefix == "0b") { base = 2; }
            if (base > 0) {
                self.pos = self.pos + 2;
                int64 acc = 0;
                int digits = 0;
                while (!self.eof()) {
                    char h = self.peek();
                    int dv = -1;
                    if (h >= '0' && h <= '9') { dv = int(h) - int('0'); }
                    else if (h >= 'a' && h <= 'f') { dv = int(h) - int('a') + 10; }
                    else if (h >= 'A' && h <= 'F') { dv = int(h) - int('A') + 10; }
                    if (dv < 0 || dv >= base) { break; }
                    acc = acc * (int64)base + (int64)dv;
                    self.pos = self.pos + 1;
                    digits = digits + 1;
                }
                if (digits == 0) { raise ValueException("TOML: invalid based integer"); }
                if (negative) { acc = 0 - acc; }
                return TomlValue.makeInt(acc);
            }
        }
        while (!self.eof()) {
            char c = self.peek();
            if ((c >= '0' && c <= '9') || c == '_') { self.pos = self.pos + 1; }
            else { break; }
        }
        bool isFloat = false;
        if (self.peek() == '.') {
            isFloat = true;
            self.pos = self.pos + 1;
            while (!self.eof()) {
                char c = self.peek();
                if ((c >= '0' && c <= '9') || c == '_') { self.pos = self.pos + 1; }
                else { break; }
            }
        }
        if (self.peek() == 'e' || self.peek() == 'E') {
            isFloat = true;
            self.pos = self.pos + 1;
            if (self.peek() == '+' || self.peek() == '-') { self.pos = self.pos + 1; }
            while (!self.eof()) {
                char c = self.peek();
                if (c >= '0' && c <= '9') { self.pos = self.pos + 1; }
                else { break; }
            }
        }

        string tok = self.text.byteSubstr(start, self.pos - start);
        string cleaned = "";
        int i = 0;
        while (i < tok.byteSize()) {
            if (tok[i] != '_') { cleaned = cleaned + string((char)tok.byteAt(i)); }
            i = i + 1;
        }

        if (isFloat) { return TomlValue.makeDouble(cleaned.toDouble()); }
        return TomlValue.makeInt(cleaned.toInt64());
    }

    // ---------- 数组 / 内联表 ----------

    private TomlValue parseArray() {
        self.next();
        TomlValue r = TomlValue.makeArray();
        self.skipWsAndNewlines();
        if (self.peek() == ']') { self.next(); return r; }
        while (true) {
            self.skipWsAndNewlines();
            TomlValue v = self.parseValue();
            r.arr.add(v);
            self.skipWsAndNewlines();
            if (self.peek() == ',') { self.next(); continue; }
            if (self.peek() == ']') { self.next(); return r; }
            raise ValueException("TOML: expected ',' or ']' in array");
        }
        return r;
    }

    private TomlValue parseInlineTable() {
        self.next();
        TomlValue r = TomlValue.makeTable();
        self.skipWs();
        if (self.peek() == '}') { self.next(); return r; }
        while (true) {
            self.skipWs();
            FinalList<string> keyPath = self.readKeyPath();
            self.skipWs();
            if (self.peek() != '=') { raise ValueException("TOML: expected '=' in inline table"); }
            self.next();
            self.skipWs();
            TomlValue v = self.parseValue();
            self.writeByPathRec(r, keyPath, 0, v);
            self.skipWs();
            if (self.peek() == ',') { self.next(); continue; }
            if (self.peek() == '}') { self.next(); return r; }
            raise ValueException("TOML: expected ',' or '}' in inline table");
        }
        return r;
    }
}

// ===================== 顶层 API =====================

/-
Parses TOML text into a value tree.
把 TOML 文本解析成值树。
参数：
 - text (string)：TOML 文本
返回：
 - TomlValue：根表
异常：
 - ValueException：语法错误时抛出
-/
TomlValue parse(string text) {
    return new TomlParser(text).parse();
}

/-
Serialize a TOML value tree (root must be a table) to TOML text.
把 TOML 值树（根必须是表）序列化成 TOML 文本。
-/
string stringify(TomlValue v) {
    return v.stringify();
}

/-
Write a TOML value tree to a file (overwrites the file, does not create a missing directory).
把 TOML 值树写入文件（覆盖文件，不会创建缺失的目录）。
-/
void writeFile(File file, TomlValue v) {
    file.write(v.stringify());
}

/-
Reads a TOML file and parses it.
读取 TOML 文件并解析。
参数：
 - file (File)：要读的文件
返回：
 - TomlValue：根表
异常：
 - FileNotFoundException：文件不存在时抛出
-/
TomlValue parseFile(File file) {
    if (!file.isExists()) {
        raise FileNotFoundException("TOML file does not exist: " + file.path());
    }
    string content = file.readAll();
    return parse(content);
}