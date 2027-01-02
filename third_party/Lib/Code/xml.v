/-
## XML (module)

An XML parser and serializer: elements, text, comments, CDATA and processing
instructions, with attribute helpers and pretty or compact output. 😊

What you get:
- Parse from a string or from a file
- Build nodes by hand, then stringify them
- Attribute get / set / remove, child lookup by tag name
- Entities &amp; &lt; &gt; &quot; &apos; plus numeric entities
- Internal DTD general entities (`<!DOCTYPE ... [<!ENTITY name "value">] >`)
- No external DTD, namespaces or parameter entities

**中文**

XML 解析器 + 序列化器

### 示例
```vox
using Code;
using Code.xml;

// 1. 解析字符串
xml.XmlNode root = xml.parse("<root><name>vox</name><age>3</age></root>");
Debug.log("tag  = ", root.tagName);
Debug.log("name = ", root.get("name").content());
Debug.log("age  = ", root.get("age").content());

// 2. 解析文件
xml.XmlNode doc = xml.parseFile(new File("./config.xml"));

// 3. 构造 + 序列化
xml.XmlNode user = xml.XmlNode.makeElement("user");
user.setAttr("id", "42");
user.add(xml.XmlNode.makeElement("name").addText("alice"));
user.add(xml.XmlNode.makeElement("age").addText("30"));
Debug.log(xml.stringify(user));

// 4. 遍历所有 <item>
xml.XmlNode list = xml.parse("<list><item>a</item><item>b</item></list>");
List<xml.XmlNode> items = list.getAll("item");
foreach (xml.XmlNode it; it in items) {
    Debug.log("item = ", it.content());
}
```

### 特性
- 元素、文本、注释、CDATA、处理指令
- 属性访问 / 修改
- 实体转义 &amp; &lt; &gt; &quot; &apos; 与数字实体
- 支持 XML 声明 <?xml ... ?>
- 支持 DOCTYPE 内部通用实体（<!ENTITY name "value">）
- 不支持外部 DTD / 命名空间 / 参数实体
-/

using Code;

// ===================== XmlNode =====================

/-
One XML node: element, text, comment, CDATA or processing instruction.
一个 XML 节点：元素、文本、注释、CDATA 或处理指令。
-/
class XmlNode {
    public int kind;                      // 1=Element 2=Text 3=Comment 4=CDATA 5=PI
    public string tagName;
    public Dict<string, string> attrs;
    public List<XmlNode> children;
    public string text;

    /-
    Starts as an empty element.
    初始化为一个空元素。
    -/
    public void _init_() {
        self.kind = 1;
        self.tagName = "";
        self.attrs = {};
        self.children = {};
        self.text = "";
    }

    // ---------- 工厂 ----------
    /-
    New element with the given tag name.
    按标签名新建一个元素。
    -/
    public static XmlNode makeElement(string name) {
        XmlNode n = new XmlNode();
        n.kind = 1;
        n.tagName = name;
        return n;
    }
    /-
    New text node holding t.
    新建一个装着 t 的文本节点。
    -/
    public static XmlNode makeText(string t) {
        XmlNode n = new XmlNode();
        n.kind = 2;
        n.text = t;
        return n;
    }
    /-
    New comment node holding t.
    新建一个装着 t 的注释节点。
    -/
    public static XmlNode makeComment(string t) {
        XmlNode n = new XmlNode();
        n.kind = 3;
        n.text = t;
        return n;
    }
    /-
    New CDATA node holding t.
    新建一个装着 t 的 CDATA 节点。
    -/
    public static XmlNode makeCDATA(string t) {
        XmlNode n = new XmlNode();
        n.kind = 4;
        n.text = t;
        return n;
    }
    /-
    New processing instruction with a target and some data.
    按目标和数据新建一条处理指令。
    -/
    public static XmlNode makePI(string target, string data) {
        XmlNode n = new XmlNode();
        n.kind = 5;
        n.tagName = target;
        n.text = data;
        return n;
    }

    // ---------- 类型判断 ----------
    /-
    True for an element node.
    元素节点时返回 true。
    -/
    public bool isElement() { return self.kind == 1; }
    /-
    True for a text node.
    文本节点时返回 true。
    -/
    public bool isText()    { return self.kind == 2; }
    /-
    True for a comment node.
    注释节点时返回 true。
    -/
    public bool isComment() { return self.kind == 3; }
    /-
    True for a CDATA node.
    CDATA 节点时返回 true。
    -/
    public bool isCDATA()   { return self.kind == 4; }
    /-
    True for a processing instruction.
    处理指令时返回 true。
    -/
    public bool isPI()      { return self.kind == 5; }

    // ---------- 属性 ----------
    /-
    Attribute value, or an empty string when the attribute is missing.
    取属性值，没有这个属性就返回空串。
    -/
    public string attr(string key) {
        if (self.attrs.contains(key)) { return self.attrs[key]; }
        return "";
    }
    /-
    Attribute value, or a fallback when the attribute is missing.
    取属性值，不存在时返回指定默认值。
    -/
    public string attrOr(string key, string fallback) {
        if (self.attrs.contains(key)) { return self.attrs[key]; }
        return fallback;
    }
    /-
    Qualified-name prefix before ':' (empty when there is no prefix).
    返回限定名前的前缀（没有前缀时为空串）。
    -/
    public string prefix() {
        int i = 0;
        while (i < self.tagName.byteSize()) {
            if ((char)self.tagName.byteAt(i) == ':') { return self.tagName.byteSubstr(0, i); }
            i = i + 1;
        }
        return "";
    }
    /-
    Local part of the qualified name after ':' (the whole name when no prefix).
    返回限定名去掉前缀后的本地名（没有前缀时返回整个名字）。
    -/
    public string localName() {
        int i = 0;
        while (i < self.tagName.byteSize()) {
            if ((char)self.tagName.byteAt(i) == ':') {
                return self.tagName.byteSubstr(i + 1, self.tagName.byteSize() - i - 1);
            }
            i = i + 1;
        }
        return self.tagName;
    }
    /-
    True when the attribute exists.
    属性存在时返回 true。
    -/
    public bool hasAttr(string key) {
        return self.attrs.contains(key);
    }
    /-
    Adds an attribute, or overwrites it when it is already there.
    添加属性，已经存在就覆盖。
    -/
    public void setAttr(string key, string value) {
        self.attrs.add(key, value);
    }
    /-
    Removes the attribute if it is there.
    有这个属性就删掉。
    -/
    public void removeAttr(string key) {
        if (self.attrs.contains(key)) { self.attrs.remove(key); }
    }
    /-
    All attribute names.
    所有属性名。
    -/
    public FinalList<string> attrNames() {
        FinalList<string> r = {};
        foreach (string k; k in self.attrs) { r.add(k); }
        return r;
    }

    // ---------- 子节点 ----------
    /-
    Number of child nodes.
    子节点个数。
    -/
    public int size() { return self.children.size(); }

    /-
    Child node by index; out of range gives an empty text node.
    按下标取子节点，越界返回空文本节点。
    -/
    public XmlNode at(int i) {
        if (i < 0 || i >= self.children.size()) { return XmlNode.makeText(""); }
        return self.children[i];
    }

    // 按名字取第一个子元素（找不到返回空元素）
    /-
    First child element with this tag name, or an empty element when there is none.
    第一个该名字的子元素，找不到就返回空元素。
    -/
    public XmlNode get(string name) {
        int i = 0;
        while (i < self.children.size()) {
            XmlNode c = self.children[i];
            if (c.kind == 1 && c.tagName == name) { return c; }
            i = i + 1;
        }
        return XmlNode.makeElement("");
    }

    // 按名字取所有子元素
    /-
    All child elements with this tag name.
    所有该名字的子元素。
    -/
    public List<XmlNode> getAll(string name) {
        List<XmlNode> r = {};
        int i = 0;
        while (i < self.children.size()) {
            XmlNode c = self.children[i];
            if (c.kind == 1 && c.tagName == name) { r.add(c); }
            i = i + 1;
        }
        return r;
    }

    // 所有直接子元素的 tagName
    /-
    Tag names of all direct child elements.
    所有直接子元素的标签名。
    -/
    public FinalList<string> childNames() {
        FinalList<string> r = {};
        int i = 0;
        while (i < self.children.size()) {
            XmlNode c = self.children[i];
            if (c.kind == 1) { r.add(c.tagName); }
            i = i + 1;
        }
        return r;
    }

    // 所有文本 / CDATA 子节点拼起来的内容
    /-
    Text and CDATA of the direct children, joined together.
    直接子节点里的文本和 CDATA 拼起来。
    -/
    public string content() {
        string r = "";
        int i = 0;
        while (i < self.children.size()) {
            XmlNode c = self.children[i];
            if (c.kind == 2 || c.kind == 4) { r = r + c.text; }
            i = i + 1;
        }
        return r;
    }

    // 追加子节点
    /-
    Appends a child and returns self, so calls can chain.
    追加子节点并返回自身，方便链式调用。
    -/
    public XmlNode add(XmlNode child) {
        self.children.add(child);
        return self;
    }
    /-
    Appends a text child and returns self.
    追加一个文本子节点并返回自身。
    -/
    public XmlNode addText(string t) {
        self.children.add(XmlNode.makeText(t));
        return self;
    }

    // ---------- 序列化 ----------
    /-
    Pretty output with a 2-space indent.
    带 2 空格缩进的漂亮输出。
    -/
    public string stringify()                  { return self._serialize(0, 2); }
    /-
    Pretty output with the indent width you pass.
    用你指定的缩进宽度输出。
    -/
    public string stringify(int indent)        { return self._serialize(0, indent); }
    /-
    Compact output without extra whitespace.
    紧凑输出，不加多余空白。
    -/
    public string stringifyCompact()           { return self._serialize(0, 0); }

    private string _serialize(int depth, int indent) {
        if (self.kind == 2) { return XmlNode.escapeText(self.text); }
        if (self.kind == 3) { return "<!--" + self.text + "-->"; }
        if (self.kind == 4) { return "<![CDATA[" + self.text + "]]>"; }
        if (self.kind == 5) {
            if (self.text == "") { return "<?" + self.tagName + "?>"; }
            return "<?" + self.tagName + " " + self.text + "?>";
        }

        // kind == 1：element
        if (self.tagName == "") {
            // #document 顶层容器：跳过纯空白文本
            string r = "";
            int i = 0;
            while (i < self.children.size()) {
                XmlNode c = self.children[i];
                if (c.kind == 2 && XmlNode._isAllWhitespace(c.text)) {
                    i = i + 1;
                    continue;
                }
                if (r != "") { r = r + "\n"; }
                r = r + c._serialize(depth, indent);
                i = i + 1;
            }
            return r;
        }

        string r = "<" + self.tagName;
        FinalList<string> keys = self.attrNames();
        int i = 0;
        while (i < keys.size()) {
            r = r + " " + keys[i] + "=\"" 
                + XmlNode.escapeAttr(self.attrs[keys[i]]) + "\"";
            i = i + 1;
        }

        if (self.children.size() == 0) {
            return r + "/>";
        }

        r = r + ">";

        // 单文本子节点 —— 单行输出
        if (self.children.size() == 1 && self.children[0].kind == 2) {
            r = r + XmlNode.escapeText(self.children[0].text);
            r = r + "</" + self.tagName + ">";
            return r;
        }

        // 多子节点 / 含子元素
        if (indent > 0) {
            r = r + "\n";
            int j = 0;
            while (j < self.children.size()) {
                XmlNode c = self.children[j];
                if (c.kind == 2 && XmlNode._isAllWhitespace(c.text)) {
                    j = j + 1;
                    continue;
                }
                r = r + XmlNode._pad(depth + 1, indent)
                    + c._serialize(depth + 1, indent) + "\n";
                j = j + 1;
            }
            r = r + XmlNode._pad(depth, indent) + "</" + self.tagName + ">";
        } else {
            int j = 0;
            while (j < self.children.size()) {
                r = r + self.children[j]._serialize(depth + 1, indent);
                j = j + 1;
            }
            r = r + "</" + self.tagName + ">";
        }
        return r;
    }

    // ---------- 转义 ----------
    /-
    Escapes &, < and > so the text can sit inside element content.
    转义 &、<、>，让文本能安全放进元素内容里。
    -/
    public static string escapeText(string s) {
        string r = "";
        int i = 0;
        while (i < s.byteSize()) {
            char c = (char)s.byteAt(i);
            if (c == '&')      { r = r + "&amp;"; }
            else if (c == '<') { r = r + "&lt;"; }
            else if (c == '>') { r = r + "&gt;"; }
            else               { r = r + string(c); }
            i = i + 1;
        }
        return r;
    }
    /-
    Escapes the five XML entities so the text can sit inside an attribute value.
    转义五个 XML 实体，让文本能安全放进属性值里。
    -/
    public static string escapeAttr(string s) {
        string r = "";
        int i = 0;
        while (i < s.byteSize()) {
            char c = (char)s.byteAt(i);
            if (c == '&')       { r = r + "&amp;"; }
            else if (c == '<')  { r = r + "&lt;"; }
            else if (c == '>')  { r = r + "&gt;"; }
            else if (c == '"')  { r = r + "&quot;"; }
            else if (c == '\'') { r = r + "&apos;"; }
            else                { r = r + string(c); }
            i = i + 1;
        }
        return r;
    }

    private static bool _isAllWhitespace(string s) {
        int i = 0;
        while (i < s.byteSize()) {
            char c = (char)s.byteAt(i);
            if (c != ' ' && c != '\t' && c != '\n' && c != '\r') { return false; }
            i = i + 1;
        }
        return true;
    }

    public static string _pad(int depth, int indent) {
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
}

// ===================== 解析器 =====================

/-
A hand-written XML parser; usually you just call parse() or parseFile().
手写的 XML 解析器，一般直接用 parse() 或 parseFile()。
-/
class XmlParser {
    private string text;
    private int pos;
    private int len;
    private Dict<string, string> entities;

    /-
    Prepares a parser for the given text.
    为这段文本准备一个解析器。
    参数：
     - t (string)：XML 文本
    -/
    public void _init_(string t) {
        if (t.byteSize() >= 3 && t.byteAt(0) == 239 && t.byteAt(1) == 187 && t.byteAt(2) == 191) { t = t.byteSubstr(3); }
        self.text = t;
        self.pos = 0;
        self.len = t.byteSize();
        self.entities = {};
    }

    private bool eof() { return self.pos >= self.len; }
    private char peek() { if (self.eof()) { return '\0'; } return (char)self.text.byteAt(self.pos); }
    private char next() {
        if (self.eof()) { return '\0'; }
        char c = (char)self.text.byteAt(self.pos);
        self.pos = self.pos + 1;
        return c;
    }
    private bool startsWith(string s) {
        if (self.pos + s.byteSize() > self.len) { return false; }
        return self.text.byteSubstr(self.pos, s.byteSize()) == s;
    }
    private void skip(int n) {
        self.pos = self.pos + n;
        if (self.pos > self.len) { self.pos = self.len; }
    }
    private void skipWs() {
        while (!self.eof()) {
            char c = self.peek();
            if (c == ' ' || c == '\t' || c == '\n' || c == '\r') {
                self.pos = self.pos + 1;
            } else {
                break;
            }
        }
    }
    private void expect(string s) {
        if (!self.startsWith(s)) {
            raise ValueException("XML: expected '" + s + "' at position " + string(self.pos));
        }
        self.skip(s.byteSize());
    }

    /-
    Parses the whole document into a #document node.
    把整篇文档解析成一个 #document 节点。
    返回：
     - XmlNode：文档节点
    异常：
     - ValueException：XML 结构有问题时抛出
    -/
    public XmlNode parse() {
        XmlNode doc = XmlNode.makeElement("#document");

        while (true) {
            self.skipWs();
            if (self.eof()) { break; }

            if (self.startsWith("<!DOCTYPE")) {
                self.parseDoctype();
            } else if (self.startsWith("<?")) {
                doc.children.add(self.parsePI());
            } else if (self.startsWith("<!--")) {
                doc.children.add(self.parseComment());
            } else if (self.startsWith("<![CDATA[")) {
                doc.children.add(self.parseCDATA());
            } else if (self.startsWith("</")) {
                raise ValueException("XML: unexpected closing tag at position " + string(self.pos));
            } else if (self.startsWith("<")) {
                doc.children.add(self.parseElement());
            } else {
                doc.children.add(self.parseText());
            }
        }
        return doc;
    }

    private void parseDoctype() {
        self.expect("<!DOCTYPE");
        bool inSubset = false;
        string subset = "";
        while (!self.eof()) {
            char c = self.peek();
            if (!inSubset) {
                if (c == '[') {
                    inSubset = true;
                    self.skip(1);
                    continue;
                }
                if (c == '>') {
                    self.skip(1);
                    self._parseInternalEntities(subset);
                    return;
                }
                if (c == '"' || c == '\'') {
                    char q = c;
                    self.skip(1);
                    while (!self.eof() && self.next() != q) { }
                    continue;
                }
                self.skip(1);
                continue;
            }
            if (c == ']') {
                self.skip(1);
                inSubset = false;
                continue;
            }
            if (c == '"' || c == '\'') {
                char q = c;
                subset = subset + string(c);
                self.skip(1);
                while (!self.eof()) {
                    char d = self.next();
                    subset = subset + string(d);
                    if (d == q) { break; }
                }
                continue;
            }
            subset = subset + string(c);
            self.skip(1);
        }
        if (inSubset) {
            raise ValueException("XML: unterminated DOCTYPE internal subset");
        }
        self._parseInternalEntities(subset);
    }

    private void _parseInternalEntities(string subset) {
        int i = 0;
        while (i + 8 <= subset.byteSize()) {
            if (subset.byteSubstr(i, 8) != "<!ENTITY") { i = i + 1; continue; }
            i = i + 8;
            while (i < subset.byteSize() && (char)subset.byteAt(i) != '%' &&
                   (char)subset.byteAt(i) != '"' && (char)subset.byteAt(i) != '\'') {
                i = i + 1;
            }
            if (i >= subset.byteSize()) { break; }
            if ((char)subset.byteAt(i) == '%') {
                // Parameter entities are outside this small subset parser.
                while (i < subset.byteSize() && (char)subset.byteAt(i) != '>') { i = i + 1; }
                i = i + 1;
                continue;
            }
            char q = (char)subset.byteAt(i);
            i = i + 1;
            int vstart = i;
            while (i < subset.byteSize() && (char)subset.byteAt(i) != q) { i = i + 1; }
            if (i >= subset.byteSize()) { break; }
            string value = subset.byteSubstr(vstart, i - vstart);
            i = i + 1;
            // The name is the last token before the opening quote, possibly
            // separated by whitespace.
            int nameEnd = vstart - 1;
            while (nameEnd > 0 && ((char)subset.byteAt(nameEnd - 1) == ' ' ||
                                   (char)subset.byteAt(nameEnd - 1) == '\t' ||
                                   (char)subset.byteAt(nameEnd - 1) == '\n' ||
                                   (char)subset.byteAt(nameEnd - 1) == '\r')) {
                nameEnd = nameEnd - 1;
            }
            int nameStart = nameEnd;
            while (nameStart > 0) {
                char c = (char)subset.byteAt(nameStart - 1);
                if ((c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') ||
                    (c >= '0' && c <= '9') || c == '_' || c == '-' || c == ':' || c == '.') {
                    nameStart = nameStart - 1;
                } else {
                    break;
                }
            }
            string name = subset.byteSubstr(nameStart, nameEnd - nameStart);
            if (name.size() > 0) { self.entities.add(name, value); }
            while (i < subset.byteSize() && (char)subset.byteAt(i) != '>') { i = i + 1; }
            i = i + 1;
        }
    }

    private string _entityByName(string name, int depth) {
        if (depth > 16) {
            raise ValueException("XML: recursive entity reference '" + name + "'");
        }
        if (name == "amp")  { return "&"; }
        if (name == "lt")   { return "<"; }
        if (name == "gt")   { return ">"; }
        if (name == "quot") { return "\""; }
        if (name == "apos") { return "'"; }
        if (name.byteSize() > 1 && (char)name.byteAt(0) == '#') {
            int cp = 0;
            int base = 10;
            int k = 1;
            if (name.byteSize() > 2 && ((char)name.byteAt(1) == 'x' || (char)name.byteAt(1) == 'X')) {
                base = 16;
                k = 2;
            }
            int digits = 0;
            while (k < name.byteSize()) {
                char h = (char)name.byteAt(k);
                int dv = -1;
                if (h >= '0' && h <= '9')      { dv = int(h) - int('0'); }
                else if (h >= 'a' && h <= 'f') { dv = int(h) - int('a') + 10; }
                else if (h >= 'A' && h <= 'F') { dv = int(h) - int('A') + 10; }
                if (dv < 0 || dv >= base) {
                    raise ValueException("XML: invalid character reference '&" + name + ";'");
                }
                cp = cp * base + dv;
                digits = digits + 1;
                k = k + 1;
            }
            if (digits == 0 || cp <= 0 || cp > 1114111) {
                raise ValueException("XML: invalid character reference '&" + name + ";'");
            }
            return self._cpToUtf8(cp);
        }
        if (self.entities.contains(name)) {
            return self._expandEntityText(self.entities[name], depth + 1);
        }
        return "&" + name + ";";
    }

    private string _expandEntityText(string value, int depth) {
        string r = "";
        int i = 0;
        while (i < value.byteSize()) {
            char c = (char)value.byteAt(i);
            if (c != '&') { r = r + string(c); i = i + 1; continue; }
            int start = i + 1;
            int j = start;
            while (j < value.byteSize() && (char)value.byteAt(j) != ';') { j = j + 1; }
            if (j >= value.byteSize()) { r = r + string(c); i = i + 1; continue; }
            string name = value.byteSubstr(start, j - start);
            r = r + self._entityByName(name, depth);
            i = j + 1;
        }
        return r;
    }

    private XmlNode parseElement() {
        self.expect("<");
        string name = self.parseName();
        if (name == "") {
            raise ValueException("XML: expected tag name at position " + string(self.pos));
        }

        XmlNode el = XmlNode.makeElement(name);

        // 属性
        while (true) {
            self.skipWs();
            char c = self.peek();
            if (c == '>' || c == '/' || c == '\0') { break; }
            string aname = self.parseName();
            if (aname == "") {
                raise ValueException("XML: invalid attribute name at position " + string(self.pos));
            }
            self.skipWs();
            if (self.peek() != '=') {
                raise ValueException("XML: expected '=' after attribute '" + aname + "'");
            }
            self.skip(1);
            self.skipWs();
            char q = self.peek();
            if (q != '"' && q != '\'') {
                raise ValueException("XML: attribute value must be quoted");
            }
            self.skip(1);
            string aval = self.parseAttrValue(q);
            el.attrs.add(aname, aval);
        }

        // 自闭合
        if (self.startsWith("/>")) {
            self.skip(2);
            return el;
        }

        self.expect(">");

        // 子节点
        while (true) {
            if (self.eof()) {
                raise ValueException("XML: unclosed tag <" + name + ">");
            }
            if (self.startsWith("</")) {
                self.skip(2);
                string closeName = self.parseName();
                if (closeName != name) {
                    raise ValueException(
                        "XML: mismatched tags <" + name + "> and </" + closeName + ">");
                }
                self.skipWs();
                self.expect(">");
                break;
            }
            if (self.startsWith("<!--")) {
                el.children.add(self.parseComment());
            } else if (self.startsWith("<![CDATA[")) {
                el.children.add(self.parseCDATA());
            } else if (self.startsWith("<?")) {
                el.children.add(self.parsePI());
            } else if (self.startsWith("<")) {
                el.children.add(self.parseElement());
            } else {
                el.children.add(self.parseText());
            }
        }
        return el;
    }

    private XmlNode parseComment() {
        self.expect("<!--");
        int start = self.pos;
        while (!self.eof()) {
            if (self.startsWith("-->")) {
                string body = self.text.byteSubstr(start, self.pos - start);
                self.skip(3);
                return XmlNode.makeComment(body);
            }
            self.pos = self.pos + 1;
        }
        raise ValueException("XML: unclosed comment");
        return XmlNode.makeComment("");
    }

    private XmlNode parseCDATA() {
        self.expect("<![CDATA[");
        int start = self.pos;
        while (!self.eof()) {
            if (self.startsWith("]]>")) {
                string body = self.text.byteSubstr(start, self.pos - start);
                self.skip(3);
                return XmlNode.makeCDATA(body);
            }
            self.pos = self.pos + 1;
        }
        raise ValueException("XML: unclosed CDATA");
        return XmlNode.makeCDATA("");
    }

    private XmlNode parsePI() {
        self.expect("<?");
        string target = self.parseName();
        string data = "";
        if (!self.startsWith("?>")) {
            self.skipWs();
            int start = self.pos;
            while (!self.eof()) {
                if (self.startsWith("?>")) {
                    data = self.text.byteSubstr(start, self.pos - start);
                    break;
                }
                self.pos = self.pos + 1;
            }
        }
        self.expect("?>");
        return XmlNode.makePI(target, data);
    }

    private string parseName() {
        string r = "";
        while (!self.eof()) {
            char c = self.peek();
            if ((c >= 'a' && c <= 'z') ||
                (c >= 'A' && c <= 'Z') ||
                (c >= '0' && c <= '9') ||
                c == '_' || c == '-' || c == ':' || c == '.') {
                r = r + string(c);
                self.pos = self.pos + 1;
            } else {
                break;
            }
        }
        return r;
    }

    private string parseAttrValue(char quote) {
        string r = "";
        while (!self.eof()) {
            char c = self.next();
            if (c == quote) { return r; }
            if (c == '&') { r = r + self.parseEntity(); }
            else          { r = r + string(c); }
        }
        raise ValueException("XML: unterminated attribute value");
        return r;
    }

    private XmlNode parseText() {
        string r = "";
        while (!self.eof()) {
            char c = self.peek();
            if (c == '<') { break; }
            if (c == '&') {
                self.pos = self.pos + 1;
                r = r + self.parseEntity();
            } else {
                r = r + string(c);
                self.pos = self.pos + 1;
            }
        }
        return XmlNode.makeText(r);
    }

    private string parseEntity() {
        // '&' 已吃掉
        int start = self.pos;
        while (!self.eof()) {
            char c = self.peek();
            if (c == ';') {
                string name = self.text.byteSubstr(start, self.pos - start);
                self.pos = self.pos + 1;
                return self._entityByName(name, 0);
            }
            self.pos = self.pos + 1;
        }
        raise ValueException("XML: unterminated entity");
        return "";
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
}

// ===================== 顶层 API =====================

/-
Parses an XML string into a #document node.
把一段 XML 字符串解析成 #document 节点。
参数：
 - text (string)：XML 文本
返回：
 - XmlNode：文档节点
异常：
 - ValueException：XML 结构有问题时抛出
-/
XmlNode parse(string text) {
    return new XmlParser(text).parse();
}

/-
Reads an XML file and parses it.
读取 XML 文件并解析。
参数：
 - file (File)：要读的文件
返回：
 - XmlNode：文档节点
异常：
 - FileNotFoundException：文件不存在时抛出
-/
XmlNode parseFile(File file) {
    if (!file.isExists()) {
        raise FileNotFoundException("XML file does not exist: " + file.path());
    }
    string content = file.readAll();
    return new XmlParser(content).parse();
}

/-
Writes a node to a file as pretty XML.
把节点以漂亮的缩进格式写进文件。
参数：
 - file (File)：目标文件
 - node (XmlNode)：要写的节点
-/
void writeFile(File file, XmlNode node) {
    file.write(node.stringify(2));
}

/-
Writes a node to a file as compact XML.
把节点以紧凑格式写进文件。
参数：
 - file (File)：目标文件
 - node (XmlNode)：要写的节点
-/
void writeFileCompact(File file, XmlNode node) {
    file.write(node.stringifyCompact());
}

/-
Pretty XML text for a node.
返回节点的漂亮 XML 文本。
-/
string stringify(XmlNode node) {
    return node.stringify(2);
}

/-
Compact XML text for a node.
返回节点的紧凑 XML 文本。
-/
string stringifyCompact(XmlNode node) {
    return node.stringifyCompact();
}