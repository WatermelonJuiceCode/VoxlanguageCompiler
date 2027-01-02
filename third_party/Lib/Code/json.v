/-
## JSON (module)
Parse JSON text into a JsonValue tree and write it back out. Values know
their own type, lookups stay calm when a key is missing, and you can print
pretty or compact as you like ✨

基于 re 的 JSON 解析器 + 序列化器

### 示例（外部资源）
```vox
using Code;
using Code.json;

// 1. 解析（这一步才真正读文件）
json.JsonValue root = json.parseFile(File("./jsonFile.json"));

// 2. 取值
string name = root.get("Person").get("name").asString();
int    age  = root.get("Person").get("age").asInt();
int64  id   = root.get("Person").get("id").asInt();

Debug.log("name = ", name);
Debug.log("age  = ", age);
Debug.log("id   = ", id);
```

### 示例（字符串）
```vox
using Code;
using Code.json;

// 直接传字符串
json.JsonValue v = json.parse("{\"name\":\"vox\",\"age\":3}");

Debug.log("name = ", v.get("name").asString());
Debug.log("age  = ", v.get("age").asInt());
```

### 示例（综合）
```vox
using Code;
using Code.json;

Debug.log("=== 1. 简单字符串 ===");
json.JsonValue v1 = json.parse("{\"name\":\"vox\",\"age\":3}");
Debug.log("name = ", v1.get("name").asString());
Debug.log("age  = ", v1.get("age").asInt());

Debug.log("=== 2. 多行拼接 ===");
string jsonText = string("{")
    + "\"user\": {"
    +   "\"name\": \"alice\","
    +   "\"roles\": [\"admin\", \"dev\"]"
    + "}"
    + "}";
json.JsonValue v2 = json.parse(jsonText);
Debug.log("user.name = ", v2.get("user").get("name").asString());
Debug.log("roles[0]  = ", v2.get("user").get("roles").at(0).asString());

Debug.log("=== 3. 转义字符 ===");
json.JsonValue v3 = json.parse("{\"msg\":\"line1\\nline2\\ttab\"}");
string msg = v3.get("msg").asString();
Debug.log("msg = [", msg, "]");

Debug.log("=== 4. \\u 转义 ===");
json.JsonValue v4 = json.parse("{\"name\":\"\\u5c0f\\u660e\"}");
Debug.log("name = ", v4.get("name").asString());  // 小明

Debug.log("=== 5. 构造 + 序列化 ===");
Dict<string, json.JsonValue> obj = {};
obj.add("name", json.JsonValue.makeString("小明"));
obj.add("age",  json.JsonValue.makeInt(12));
json.JsonValue v5 = json.JsonValue.makeObject(obj);
string s5 = v5.stringifyCompact();
Debug.log("stringify = ", s5);

Debug.log("=== 6. 往返验证 ===");
json.JsonValue v6 = json.parse(s5);
Debug.log("name = ", v6.get("name").asString());
Debug.log("age  = ", v6.get("age").asInt());
```
-/

using Code;
using Code.re;

// ===================== JsonValue 变体类 =====================
/-
A JSON value of any kind: null, bool, int, double, string, array or object.
`kind` says which one it is, and the accessors below stay calm when you ask
for the wrong type.

任意类型的 JSON 值：null、布尔、整数、浮点、字符串、数组或对象。
`kind` 记录当前是哪种，下面这些取值方法在类型不对时也不会炸。
-/
class JsonValue {
    public int kind;                       // 0=null 1=bool 2=int 3=double 4=string 5=array 6=object
    public bool b;
    public int64 i;
    public double d;
    public string s;
    public List<JsonValue> arr;
    public Dict<string, JsonValue> obj;

    /-
    Create an empty null value with every field reset.

    创建一个全空的 null 值，所有字段都复位。
    -/
    public void _init_() {
        self.kind = 0;
        self.b = false;
        self.i = 0;
        self.d = 0.0;
        self.s = "";
        self.arr = {};
        self.obj = {};
    }

    /-
    Let a value be printed directly, as compact JSON.

    让值可以直接被打印，输出紧凑 JSON。
    -/
    public string _string_() {
        return self.stringifyCompact();
    }

    /- 作为 Dict 的 key 时使用：按 JSON 文本比较与哈希 -/
    public bool _eq_(JsonValue o) {
        if (self.kind != o.kind) return false;
        return self.stringifyCompact() == o.stringifyCompact();
    }

    public int64 _hash_() {
        string text = self.stringifyCompact();
        int64 h = 1469598103934665603;
        for (int i = 0; i < text.byteSize(); i++) {
            h = (h ^ (int64)text.byteAt(i)) * 1099511628211;
        }
        return h;
    }

    // ---------- 工厂 ----------
    /-
    Make a null value.
    Returns:
     - JsonValue: the null value

    创建一个 null 值。
    返回：
     - JsonValue：null 值
    -/
    public static JsonValue makeNull() {
        JsonValue v = new JsonValue();
        v.kind = 0;
        return v;
    }
    /-
    Wrap a bool as a JSON value.
    Args:
     - x (bool): the value to wrap
    Returns:
     - JsonValue: a bool value

    把布尔包装成 JSON 值。
    参数：
     - x (bool)：要包装的值
    返回：
     - JsonValue：布尔值
    -/
    public static JsonValue makeBool(bool x) {
        JsonValue v = new JsonValue();
        v.kind = 1; v.b = x;
        return v;
    }
    /-
    Wrap an integer as a JSON value.
    Args:
     - x (int64): the number to wrap
    Returns:
     - JsonValue: an int value

    把整数包装成 JSON 值。
    参数：
     - x (int64)：要包装的数字
    返回：
     - JsonValue：整数值
    -/
    public static JsonValue makeInt(int64 x) {
        JsonValue v = new JsonValue();
        v.kind = 2; v.i = x;
        return v;
    }
    /-
    Wrap a floating-point number as a JSON value.
    Args:
     - x (double): the number to wrap
    Returns:
     - JsonValue: a double value

    把浮点数包装成 JSON 值。
    参数：
     - x (double)：要包装的数字
    返回：
     - JsonValue：浮点值
    -/
    public static JsonValue makeDouble(double x) {
        JsonValue v = new JsonValue();
        v.kind = 3; v.d = x;
        return v;
    }
    /-
    Wrap a string as a JSON value.
    Args:
     - x (string): the text to wrap
    Returns:
     - JsonValue: a string value

    把字符串包装成 JSON 值。
    参数：
     - x (string)：要包装的文本
    返回：
     - JsonValue：字符串值
    -/
    public static JsonValue makeString(string x) {
        JsonValue v = new JsonValue();
        v.kind = 4; v.s = x;
        return v;
    }
    /-
    Wrap a list of values as a JSON array, copying the items.
    Args:
     - a (List<JsonValue>): the items to copy
    Returns:
     - JsonValue: an array value

    把一组值包装成 JSON 数组，元素会被复制一份。
    参数：
     - a (List<JsonValue>)：要复制的元素
    返回：
     - JsonValue：数组值
    -/
    public static JsonValue makeArray(List<JsonValue> a) {
        JsonValue v = new JsonValue();
        v.kind = 5;
        int i = 0;
        while (i < a.size()) {
            v.arr.add(a[i]);
            i = i + 1;
        }
        return v;
    }
    /-
    Wrap a key/value table as a JSON object, copying the members.
    Args:
     - o (Dict<string, JsonValue>): the members to copy
    Returns:
     - JsonValue: an object value

    把键值表包装成 JSON 对象，成员会被复制一份。
    参数：
     - o (Dict<string, JsonValue>)：要复制的成员
    返回：
     - JsonValue：对象值
    -/
    public static JsonValue makeObject(Dict<string, JsonValue> o) {
        JsonValue v = new JsonValue();
        v.kind = 6;
        List<string> ks = o.keys();
        int i = 0;
        while (i < ks.size()) {
            v.obj.add(ks[i], o[ks[i]]);
            i = i + 1;
        }
        return v;
    }

    // ---------- 类型判断 ----------
    /-
    Check whether the value is null.

    判断值是否为 null。
    -/
    public bool isNull()   { return self.kind == 0; }
    /-
    Check whether the value is a bool.

    判断值是否为布尔。
    -/
    public bool isBool()   { return self.kind == 1; }
    /-
    Check whether the value is an integer.

    判断值是否为整数。
    -/
    public bool isInt()    { return self.kind == 2; }
    /-
    Check whether the value is a floating-point number.

    判断值是否为浮点数。
    -/
    public bool isDouble() { return self.kind == 3; }
    /-
    Check whether the value is a string.

    判断值是否为字符串。
    -/
    public bool isString() { return self.kind == 4; }
    /-
    Check whether the value is an array.

    判断值是否为数组。
    -/
    public bool isArray()  { return self.kind == 5; }
    /-
    Check whether the value is an object.

    判断值是否为对象。
    -/
    public bool isObject() { return self.kind == 6; }

    // ---------- 取值（带类型宽容） ----------
    /-
    Read the value as a bool; anything that is not a bool gives false.
    Returns:
     - bool: the stored bool, or false

    把值当作布尔读取；不是布尔时返回 false。
    返回：
     - bool：存下来的布尔值，或者 false
    -/
    public bool   asBool()   { if (self.kind == 1) { return self.b; } return false; }
    /-
    Read the value as an integer, quietly converting doubles and bools.
    Returns:
     - int64: the integer form, or 0 when there is no sensible one

    把值当作整数读取，浮点和布尔会被顺手转换。
    返回：
     - int64：整数形式；无法转换时返回 0
    -/
    public int64  asInt()    {
        if (self.kind == 2) { return self.i; }
        if (self.kind == 3) { return (int64)self.d; }
        if (self.kind == 1) { return self.b ? 1 : 0; }
        return 0;
    }
    /-
    Read the value as a double, accepting ints too.
    Returns:
     - double: the floating-point form, or 0.0

    把值当作浮点数读取，整数也会被接受。
    返回：
     - double：浮点形式；无法转换时返回 0.0
    -/
    public double asDouble() {
        if (self.kind == 3) { return self.d; }
        if (self.kind == 2) { return (double)self.i; }
        return 0.0;
    }
    /-
    Read the value as a string; non-strings give an empty string.
    Returns:
     - string: the stored text, or ""

    把值当作字符串读取；不是字符串时返回空字符串。
    返回：
     - string：存下来的文本，或者 ""
    -/
    public string asString() { if (self.kind == 4) { return self.s; } return ""; }
    /-
    Read the value as an array; a non-array gives an empty list.
    Returns a copy of the items, so changing the returned list does not
    change this JsonValue. Check isArray() first when an empty array and a
    wrong-type value must be distinguished.
    Returns:
     - List<JsonValue>: the array items, or an empty list

    把值当作数组读取；不是数组时返回空列表。
    返回的是元素副本，修改返回的列表不会改变当前 JsonValue。
    需要区分空数组和类型错误时，请先调用 isArray()。
    返回：
     - List<JsonValue>：数组元素，或者空列表
    -/
    public List<JsonValue> asArray() {
        List<JsonValue> out = [];
        if (self.kind != 5) { return out; }
        int i = 0;
        while (i < self.arr.size()) {
            out.add(self.arr[i]);
            i = i + 1;
        }
        return out;
    }
    /-
    Read the value as an object; a non-object gives an empty dictionary.
    Returns a copy of the members, so changing the returned dictionary does
    not change this JsonValue. Check isObject() first when an empty object
    and a wrong-type value must be distinguished.
    Returns:
     - Dict<string, JsonValue>: the object members, or an empty dictionary

    把值当作对象读取；不是对象时返回空字典。
    返回的是成员副本，修改返回的字典不会改变当前 JsonValue。
    需要区分空对象和类型错误时，请先调用 isObject()。
    返回：
     - Dict<string, JsonValue>：对象成员，或者空字典
    -/
    public Dict<string, JsonValue> asObject() {
        Dict<string, JsonValue> out = {};
        if (self.kind != 6) { return out; }
        List<string> keys = self.obj.keys();
        int i = 0;
        while (i < keys.size()) {
            out.add(keys[i], self.obj[keys[i]]);
            i = i + 1;
        }
        return out;
    }

    // ---------- 访问 ----------
    /-
    Look up an object member by key; a missing key gives a null value.
    Args:
     - key (string): the member name
    Returns:
     - JsonValue: the member, or a null value

    按 key 取对象成员；键不存在时返回一个 null 值。
    参数：
     - key (string)：成员名
    返回：
     - JsonValue：成员值，或者一个 null 值
    -/
    public JsonValue get(string key) {
        if (self.kind != 6) { return JsonValue.makeNull(); }
        if (self.obj.contains(key)) { return self.obj[key]; }
        return JsonValue.makeNull();
    }

    /-
    Look up an array item by index; an out-of-range index gives a null value.
    Args:
     - idx (int): the position, starting at 0
    Returns:
     - JsonValue: the item, or a null value

    按下标取数组元素；下标越界时返回一个 null 值。
    参数：
     - idx (int)：位置，从 0 开始
    返回：
     - JsonValue：元素值，或者一个 null 值
    -/
    public JsonValue at(int idx) {
        if (self.kind != 5) { return JsonValue.makeNull(); }
        if (idx < 0 || idx >= self.arr.size()) { return JsonValue.makeNull(); }
        return self.arr[idx];
    }

    /-
    Count the items: array length, object member count, or string length.
    Returns:
     - int: the item count, 0 for the other kinds

    数一数大小：数组长度、对象成员数，或者字符串长度。
    返回：
     - int：数量；其它类型返回 0
    -/
    public int size() {
        if (self.kind == 5) { return self.arr.size(); }
        if (self.kind == 6) { return self.obj.size(); }
        if (self.kind == 4) { return self.s.size(); }
        return 0;
    }

    /-
    Check whether an object has this member.
    Args:
     - key (string): the member name
    Returns:
     - bool: true when the member exists

    判断对象里有没有这个成员。
    参数：
     - key (string)：成员名
    返回：
     - bool：成员存在时返回 true
    -/
    public bool has(string key) {
        if (self.kind != 6) { return false; }
        return self.obj.contains(key);
    }

    // ---------- 序列化 ----------
    /-
    Render the value as pretty JSON with newlines and no indentation
    (the same layout as stringify(0)).
    Returns:
     - string: the JSON text

    把值渲染成带换行的 JSON，不缩进（等价于 stringify(0)）。
    返回：
     - string：JSON 文本
    -/
    public string stringify() {
        return self._serialize(0, true, 0);
    }

    /-
    Render the value as pretty JSON with your own indent width.
    Args:
     - indent (int): spaces per level; 0 means no line breaks
    Returns:
     - string: the JSON text

    用你指定的缩进宽度把值渲染成漂亮的 JSON。
    参数：
     - indent (int)：每层空格数；0 表示不换行
    返回：
     - string：JSON 文本
    -/
    public string stringify(int indent) {
        return self._serialize(indent, true, 0);
    }

    /-
    Render the value as compact JSON on a single line.
    Returns:
     - string: the JSON text

    把值渲染成一行紧凑的 JSON。
    返回：
     - string：JSON 文本
    -/
    public string stringifyCompact() {
        return self._serialize(0, false, 0);
    }

    private string _pad(int depth, int indent) {
        if (indent <= 0) { return ""; }
        string r = "";
        int i = 0;
        while (i < depth) {
            int k = 0;
            while (k < indent) { r = r + " "; k = k + 1; }
            i = i + 1;
        }
        return r;
    }

    private string _escapeString(string x) {
        string r = "\"";
        int n = x.byteSize();
        int i = 0;
        while (i < n) {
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
            else                { r = r + string(c); }
            i = i + 1;
        }
        r = r + "\"";
        return r;
    }

    private string _serialize(int indent, bool pretty, int depth) {
        if (self.kind == 0) { return "null"; }
        if (self.kind == 1) { return self.b ? "true" : "false"; }
        if (self.kind == 2) { return string(self.i); }
        if (self.kind == 3) {
            // 避免出现 "1" 这种整数字面量，强制带小数点
            string r = string(self.d);
            if (r.find(".") == -1 && r.find("e") == -1 && r.find("E") == -1) {
                r = r + ".0";
            }
            return r;
        }
        if (self.kind == 4) { return self._escapeString(self.s); }

        if (self.kind == 5) {
            if (self.arr.size() == 0) { return "[]"; }
            if (!pretty) {
                string r = "[";
                int i = 0;
                while (i < self.arr.size()) {
                    if (i > 0) { r = r + ","; }
                    r = r + self.arr[i]._serialize(indent, false, depth + 1);
                    i = i + 1;
                }
                r = r + "]";
                return r;
            }
            string r = "[\n";
            int i = 0;
            while (i < self.arr.size()) {
                r = r + self._pad(depth + 1, indent)
                      + self.arr[i]._serialize(indent, true, depth + 1);
                if (i + 1 < self.arr.size()) { r = r + ","; }
                r = r + "\n";
                i = i + 1;
            }
            r = r + self._pad(depth, indent) + "]";
            return r;
        }

        if (self.kind == 6) {
            if (self.obj.size() == 0) { return "{}"; }
            List<string> keys = self.obj.keys();
            if (!pretty) {
                string r = "{";
                int i = 0;
                while (i < keys.size()) {
                    if (i > 0) { r = r + ","; }
                    r = r + self._escapeString(keys[i]) + ":" + self.obj[keys[i]]._serialize(indent, false, depth + 1);
                    i = i + 1;
                }
                r = r + "}";
                return r;
            }
            string r = "{\n";
            int i = 0;
            while (i < keys.size()) {
                r = r + self._pad(depth + 1, indent)
                      + self._escapeString(keys[i]) + ": "
                      + self.obj[keys[i]]._serialize(indent, true, depth + 1);
                if (i + 1 < keys.size()) { r = r + ","; }
                r = r + "\n";
                i = i + 1;
            }
            r = r + self._pad(depth, indent) + "}";
            return r;
        }
        return "null";
    }
}

// ===================== 解析器 =====================
/-
A small recursive-descent parser that turns JSON text into a JsonValue tree.

一个小型递归下降解析器，把 JSON 文本变成 JsonValue 树。
-/
class JsonParser {
    private string text;
    private int pos;
    private int len;

    /-
    Prepare a parser for one piece of JSON text.
    Args:
     - t (string): the JSON text

    为一段 JSON 文本准备好解析器。
    参数：
     - t (string)：JSON 文本
    -/
    public void _init_(string t) {
        if (t.byteSize() >= 3 && t.byteAt(0) == 239 && t.byteAt(1) == 187 && t.byteAt(2) == 191) { t = t.byteSubstr(3); }
        self.text = t;
        self.pos  = 0;
        self.len  = t.byteSize();
    }

    // ---------------- 工具 ----------------
    private void skipWs() {
        while (self.pos < self.len) {
            char c = (char)self.text.byteAt(self.pos);
            if (c == ' ' || c == '\t' || c == '\n' || c == '\r') {
                self.pos = self.pos + 1;
            } else {
                break;
            }
        }
    }

    private char peek() {
        if (self.pos >= self.len) { return '\0'; }
        return (char)self.text.byteAt(self.pos);
    }

    private char next() {
        if (self.pos >= self.len) { return '\0'; }
        char c = (char)self.text.byteAt(self.pos);
        self.pos = self.pos + 1;
        return c;
    }

    /- 当前解析位置（行/列从 1 开始） -/
    private string location() {
        int line = 1;
        int col = 1;
        int limit = self.pos < self.len ? self.pos : self.len;
        for (int i = 0; i < limit; i++) {
            char ch = (char)self.text.byteAt(i);
            if (ch == '\n') {
                line = line + 1;
                col = 1;
            } else {
                col = col + 1;
            }
        }
        return "line " + string(line) + ", column " + string(col)
             + " (byte " + string(self.pos) + " of " + string(self.len) + ")";
    }

    private bool match(char c) {
        if (self.pos < self.len && (char)self.text.byteAt(self.pos) == c) {
            self.pos = self.pos + 1;
            return true;
        }
        return false;
    }

    private void expect(char c, string what) {
        if (!self.match(c)) {
            raise ValueException("JSON SyntaxException, " + self.location() + ", expected " + what);
        }
    }

    // ---------------- 入口 ----------------
    /-
    Parse the whole text and return the root value.
    Returns:
     - JsonValue: the root value
    Raises:
     - ValueException: on a syntax error or leftover characters

    解析整段文本并返回根值。
    返回：
     - JsonValue：根值
    异常：
     - ValueException：语法错误或末尾有多余内容时抛出
    -/
    public JsonValue parse() {
        self.skipWs();
        JsonValue v = self.parseValue();
        self.skipWs();
        if (self.pos != self.len) {
            raise ValueException("Extra characters at the end of JSON, " + self.location());
        }
        return v;
    }

    private JsonValue parseValue() {
        self.skipWs();
        char c = self.peek();

        if (c == '\0') {
            raise ValueException("JSON ended unexpectedly, " + self.location() + " (empty or truncated input)");
        }
        if (c == '{') { return self.parseObject(); }
        if (c == '[') { return self.parseArray(); }
        if (c == '"') { return JsonValue.makeString(self.parseString()); }
        if (c == 't' || c == 'f') { return self.parseBool(); }
        if (c == 'n') { return self.parseNull(); }
        if (c == '-' || (c >= '0' && c <= '9')) { return self.parseNumber(); }

        raise ValueException("Illegal character in JSON '" + string(c) + "', " + self.location());
        return JsonValue.makeNull();
    }

    private JsonValue parseObject() {
        self.expect('{', "'{'");
        Dict<string, JsonValue> o = {};
        self.skipWs();

        if (self.match('}')) {
            return JsonValue.makeObject(o);
        }

        while (true) {
            self.skipWs();
            if (self.peek() != '"') {
                raise ValueException("JSON object keys must be strings, position " + string(self.pos));
            }
            string key = self.parseString();
            self.skipWs();
            self.expect(':', "':'");
            JsonValue val = self.parseValue();
            o.add(key, val);
            self.skipWs();
            if (self.match(',')) { continue; }
            if (self.match('}')) { break; }
            raise ValueException("JSON object expects ',' or '}', position " + string(self.pos));
        }
        return JsonValue.makeObject(o);
    }

    private JsonValue parseArray() {
        self.expect('[', "'['");
        List<JsonValue> a = [];
        self.skipWs();

        if (self.match(']')) {
            return JsonValue.makeArray(a);
        }

        while (true) {
            JsonValue v = self.parseValue();
            a.add(v);
            self.skipWs();
            if (self.match(',')) { continue; }
            if (self.match(']')) { break; }
            raise ValueException("JSON array expects ',' or ']', position " + string(self.pos));
        }
        return JsonValue.makeArray(a);
    }

    private string parseString() {
        self.expect('"', "'\"'");
        string r = "";
        while (true) {
            char c = self.next();
            if (c == '\0') {
                raise ValueException("Unterminated JSON string");
            }
            if (c == '"') { break; }
            if ((int)c >= 0 && (int)c < 32) {
                raise ValueException("Unescaped control character in JSON string");
            }
            if (c == '\\') {
                char e = self.next();
                if (e == '"')       { r = r + "\""; }
                else if (e == '\\') { r = r + "\\"; }
                else if (e == '/')  { r = r + "/"; }
                else if (e == 'n')  { r = r + "\n"; }
                else if (e == 't')  { r = r + "\t"; }
                else if (e == 'r')  { r = r + "\r"; }
                else if (e == 'b')  { r = r + "\b"; }
                else if (e == 'f')  { r = r + "\f"; }
                else if (e == 'u')  {
                    // \uXXXX —— 解成 UTF-8 字节序列；UTF-16 代理对合并为一个码点
                    int cp = self._readHex4();
                    if (cp >= 55296 && cp <= 56319) {
                        if (self.peek() != '\\') {
                            raise ValueException("Missing low surrogate in JSON string");
                        }
                        self.next();
                        if (self.next() != 'u') {
                            raise ValueException("Invalid low surrogate escape in JSON string");
                        }
                        int low = self._readHex4();
                        if (low < 56320 || low > 57343) {
                            raise ValueException("Invalid low surrogate in JSON string");
                        }
                        cp = 65536 + (cp - 55296) * 1024 + (low - 56320);
                    } else if (cp >= 56320 && cp <= 57343) {
                        raise ValueException("Unpaired low surrogate in JSON string");
                    }
                    r = r + self._cpToUtf8(cp);
                } else {
                    raise ValueException("Unknown escape in JSON: \\" + string(e));
                }
            } else {
                r = r + string(c);
            }
        }
        return r;
    }

    private int _readHex4() {
        int cp = 0;
        int k = 0;
        while (k < 4) {
            char h = self.next();
            int dv = -1;
            if (h >= '0' && h <= '9')      { dv = int(h) - int('0'); }
            else if (h >= 'a' && h <= 'f') { dv = int(h) - int('a') + 10; }
            else if (h >= 'A' && h <= 'F') { dv = int(h) - int('A') + 10; }
            if (dv < 0) {
                raise ValueException("Invalid \u escape in JSON");
            }
            cp = cp * 16 + dv;
            k = k + 1;
        }
        return cp;
    }

    private string _cpToUtf8(int cp) {
        string r = "";
        if (cp < 0x80) {
            r = r + string(char(cp & 0x7F));
        } else if (cp < 0x800) {
            r = r + string(char(0xC0 | ((cp >> 6) & 0x1F)));
            r = r + string(char(0x80 | (cp & 0x3F)));
        } else if (cp < 0x10000) {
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

    private JsonValue parseBool() {
        if (self.pos + 4 <= self.len && self.text.byteSubstr(self.pos, 4) == "true") {
            self.pos = self.pos + 4;
            return JsonValue.makeBool(true);
        }
        if (self.pos + 5 <= self.len && self.text.byteSubstr(self.pos, 5) == "false") {
            self.pos = self.pos + 5;
            return JsonValue.makeBool(false);
        }
        raise ValueException("Invalid JSON literal, position " + string(self.pos));
        return JsonValue.makeNull();
    }

    private JsonValue parseNull() {
        if (self.pos + 4 <= self.len && self.text.byteSubstr(self.pos, 4) == "null") {
            self.pos = self.pos + 4;
            return JsonValue.makeNull();
        }
        raise ValueException("Invalid JSON literal, position " + string(self.pos));
        return JsonValue.makeNull();
    }

    private JsonValue parseNumber() {
        int start = self.pos;
        if (self.peek() == '-') { self.pos = self.pos + 1; }
        if (self.peek() < '0' || self.peek() > '9') {
            raise ValueException("Invalid JSON number, position " + string(start));
        }
        if (self.peek() == '0') {
            self.pos = self.pos + 1;
            if (self.peek() >= '0' && self.peek() <= '9') {
                raise ValueException("Leading zero in JSON number, position " + string(start));
            }
        } else {
            while (self.peek() >= '0' && self.peek() <= '9') {
                self.pos = self.pos + 1;
            }
        }
        bool isFloat = false;
        if (self.peek() == '.') {
            isFloat = true;
            self.pos = self.pos + 1;
            if (self.peek() < '0' || self.peek() > '9') {
                raise ValueException("Invalid fraction in JSON number, position " + string(start));
            }
            while (self.peek() >= '0' && self.peek() <= '9') {
                self.pos = self.pos + 1;
            }
        }
        if (self.peek() == 'e' || self.peek() == 'E') {
            isFloat = true;
            self.pos = self.pos + 1;
            if (self.peek() == '+' || self.peek() == '-') { self.pos = self.pos + 1; }
            if (self.peek() < '0' || self.peek() > '9') {
                raise ValueException("Invalid exponent in JSON number, position " + string(start));
            }
            while (self.peek() >= '0' && self.peek() <= '9') {
                self.pos = self.pos + 1;
            }
        }
        string tok = self.text.byteSubstr(start, self.pos - start);
        if (isFloat) {
            return JsonValue.makeDouble(tok.toDouble());
        }
        return JsonValue.makeInt(tok.toInt64());
    }
}

// ===================== 顶层 API =====================

/-
Parse JSON text into a JsonValue.
Args:
 - text (string): the JSON text
Returns:
 - JsonValue: the root value
Raises:
 - ValueException: on a syntax error

把 JSON 文本解析成 JsonValue。
参数：
 - text (string)：JSON 文本
返回：
 - JsonValue：根值
异常：
 - ValueException：语法错误时抛出
-/
JsonValue parse(string text) {
    return new JsonParser(text).parse();
}

/-
Read a JSON file and parse it.
Args:
 - file (File): the file to read
Returns:
 - JsonValue: the root value
Raises:
 - FileNotFoundException: when the file does not exist
 - ValueException: when the text is not valid JSON

读取 JSON 文件并解析。
参数：
 - file (File)：要读取的文件
返回：
 - JsonValue：根值
异常：
 - FileNotFoundException：文件不存在时抛出
 - ValueException：文本不是合法 JSON 时抛出
-/
JsonValue parseFile(File file) {
    if (!file.isExists()) {
        raise FileNotFoundException("JSON file does not exist: " + file.path());
    }
    string content = file.readAll();
    return new JsonParser(content).parse();
}

/-
Write a value to a file as pretty JSON.
Args:
 - file (File): the target file
 - v (JsonValue): the value to write

把值以漂亮的 JSON 写入文件。
参数：
 - file (File)：目标文件
 - v (JsonValue)：要写入的值
-/
void writeFile(File file, JsonValue v) {
    file.write(v.stringify(2));
}

/-
Write a value to a file as compact JSON.
Args:
 - file (File): the target file
 - v (JsonValue): the value to write

把值以紧凑 JSON 写入文件。
参数：
 - file (File)：目标文件
 - v (JsonValue)：要写入的值
-/
void writeFileCompact(File file, JsonValue v) {
    file.write(v.stringifyCompact());
}

/-
Render a value as pretty JSON with two-space indentation.
Args:
 - v (JsonValue): the value to render
Returns:
 - string: the JSON text

用两空格缩进把值渲染成漂亮的 JSON。
参数：
 - v (JsonValue)：要渲染的值
返回：
 - string：JSON 文本
-/
string stringify(JsonValue v) {
    return v.stringify(2);
}

/-
Render a value as compact single-line JSON.
Args:
 - v (JsonValue): the value to render
Returns:
 - string: the JSON text

把值渲染成紧凑的单行 JSON。
参数：
 - v (JsonValue)：要渲染的值
返回：
 - string：JSON 文本
-/
string stringifyCompact(JsonValue v) {
    return v.stringifyCompact();
}