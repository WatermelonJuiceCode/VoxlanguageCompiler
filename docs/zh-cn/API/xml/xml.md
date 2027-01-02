# XML（xml.v）

`Code.xml` 提供一个手写的 XML 解析器和序列化器：元素、文本、注释、CDATA、处理指令都能读，也能手工搭节点树再输出成漂亮格式或紧凑格式。它面向普通配置文件和数据交换，支持 `DOCTYPE` 内部通用实体声明，但不实现外部 DTD、命名空间解析和参数实体。

```vox
using Code;
using Code.xml;
```

## 1. 最小示例

```vox
using Code;
using Code.xml;

xml.XmlNode doc  = xml.parse("<root><name>vox</name><item id=\"1\">a</item><item id=\"2\">b</item></root>");
xml.XmlNode root = doc.get("root");     // #document 下的根元素

Debug.log("name = ", root.get("name").content());

List<xml.XmlNode> items = root.getAll("item");
foreach (xml.XmlNode it; it in items) {
    Debug.log("id = ", it.attr("id"), " text = ", it.content());
}

// 手工构造并序列化
xml.XmlNode user = xml.XmlNode.makeElement("user");
user.setAttr("id", "42");
user.add(xml.XmlNode.makeElement("name").addText("alice"));
user.add(xml.XmlNode.makeElement("age").addText("30"));
Debug.log(xml.stringify(user));
```

## 2. `xml.XmlNode`（节点）

| 字段 | 类型 | 说明 |
|---|---|---|
| `kind` | `int` | `1` 元素、`2` 文本、`3` 注释、`4` CDATA、`5` 处理指令 |
| `tagName` | `string` | 标签名；处理指令里是目标名 |
| `attrs` | `Dict<string,string>` | 属性表（仅元素使用） |
| `children` | `List<XmlNode>` | 子节点 |
| `text` | `string` | 文本 / 注释 / CDATA / 处理指令的内容 |

| 类型判断 | 说明 |
|---|---|
| `isElement()` | 元素节点 |
| `isText()` | 文本节点 |
| `isComment()` | 注释节点 |
| `isCDATA()` | CDATA 节点 |
| `isPI()` | 处理指令 |

### 2.1 工厂方法

| 静态方法 | 说明 |
|---|---|
| `XmlNode.makeElement(string name)` | 新建元素 |
| `XmlNode.makeText(string t)` | 新建文本节点 |
| `XmlNode.makeComment(string t)` | 新建注释 |
| `XmlNode.makeCDATA(string t)` | 新建 CDATA |
| `XmlNode.makePI(string target, string data)` | 新建处理指令 |

### 2.2 属性

| 方法 | 说明 |
|---|---|
| `attr(string key)` | 属性值；不存在时返回 `""` |
| `attrOr(string key, string fallback)` | 属性值；不存在时返回 `fallback` |
| `hasAttr(string key)` | 属性是否存在 |
| `setAttr(string key, string value)` | 添加或覆盖属性 |
| `removeAttr(string key)` | 删除属性（不存在时无操作） |
| `attrNames()` | 所有属性名（`FinalList<string>`） |
| `prefix()` | 标签名中 `:` 前的前缀；没有前缀返回 `""` |
| `localName()` | 标签名去掉前缀后的本地名；没有前缀时返回整个标签名 |

### 2.3 子节点与内容

| 方法 | 说明 |
|---|---|
| `size()` | 子节点数量 |
| `at(int i)` | 第 i 个子节点；越界返回空文本节点 |
| `get(string name)` | 第一个同名**直接子元素**；找不到返回空元素 |
| `getAll(string name)` | 所有同名直接子元素（`List<XmlNode>`） |
| `childNames()` | 所有直接子元素的标签名（`FinalList<string>`） |
| `content()` | 直接子节点里的文本 + CDATA 拼接结果 |
| `add(XmlNode child)` | 追加子节点并返回自身（可链式） |
| `addText(string t)` | 追加文本子节点并返回自身 |

```vox
xml.XmlNode p = xml.XmlNode.makeElement("p");
p.addText("hello ");
p.add(xml.XmlNode.makeElement("b").addText("world"));
Debug.log(p.stringifyCompact());     // <p>hello <b>world</b></p>
```

### 2.4 序列化与转义

| 方法 | 说明 |
|---|---|
| `stringify()` | 2 空格缩进的漂亮输出 |
| `stringify(int indent)` | 自定义缩进宽度 |
| `stringifyCompact()` | 紧凑输出，不加多余空白 |
| `XmlNode.escapeText(string)` | 转义 `&` `<` `>`（用于元素内容） |
| `XmlNode.escapeAttr(string)` | 转义 `&` `<` `>` `"` `'`（用于属性值） |

序列化规则：

- 没有子节点的元素输出成 `<tag/>`；
- 只有一个文本子节点的元素输出成单行 `<tag>text</tag>`；
- 多个子节点按缩进逐行展开；
- 注释、CDATA、处理指令原样保留；
- `#document` 顶层容器会跳过纯空白文本节点，并用换行连接各顶层节点。

## 3. 解析器入口

| 函数 | 说明 |
|---|---|
| `xml.parse(string text)` | 解析 XML 文本，返回 `#document` 节点 |
| `xml.parseFile(File file)` | 读取文件并解析；文件不存在抛 `FileNotFoundException` |
| `new xml.XmlParser(text).parse()` | 手动使用解析器，等价于 `xml.parse` |
| `xml.stringify(XmlNode node)` | 等价于 `node.stringify(2)` |
| `xml.stringifyCompact(XmlNode node)` | 等价于 `node.stringifyCompact()` |
| `xml.writeFile(File file, XmlNode node)` | 以漂亮格式写入文件 |
| `xml.writeFileCompact(File file, XmlNode node)` | 以紧凑格式写入文件 |

```vox
xml.XmlNode doc = xml.parseFile(new File("./config.xml"));
xml.XmlNode root = doc.get("config");
xml.writeFile(new File("./out.xml"), root);
```

结构问题（标签不匹配、未闭合、属性没加引号等）统一抛 `ValueException`，消息带 `XML:` 前缀和字符位置。

## 4. 支持的语法

| 语法 | 说明 |
|---|---|
| `<?xml version="1.0"?>` | XML 声明，解析为处理指令 |
| `<tag attr="v">...</tag>` | 元素与属性（单双引号都行） |
| `<tag/>` | 自闭合元素 |
| `<!-- comment -->` | 注释 |
| `<![CDATA[...]]>` | CDATA 段 |
| `&amp; &lt; &gt; &quot; &apos;` | 五个预定义实体 |
| `&#65;` / `&#x41;` | 十进制 / 十六进制数字实体（非法或越界码点抛 `ValueException`） |
| `<!DOCTYPE root [<!ENTITY name "value">]>` | 内部通用实体声明，文本和属性中可通过 `&name;` 引用；支持嵌套引用并限制递归深度 |

## 5. 注意事项

1. **`parse` 返回的是 `#document`**：真正的根元素要用 `doc.get("root")` 或遍历 `doc.children` 找到，不要直接对 `doc.content()` 取文本。
2. **只查直接子元素**：`get` / `getAll` 不递归；深层节点请逐层 `get`。
3. **`content()` 不递归**：它只拼接直接子节点中的文本和 CDATA；子元素里的文字不会自动汇总。
4. **`attr` 用空串表示“没有”**：无法区分“属性不存在”和“属性值为空”；可用 `hasAttr` 或 `attrOr(key, fallback)`。
5. **`at` 越界返回空文本节点**：不是 null，也不是抛异常；访问前先看 `size()`。
6. **`get` 找不到返回空元素**：`tagName` 为 `""`，继续对它 `get` 会一直得到空元素，容易把“缺失”当成“空值”。
7. **不解析命名空间 URI**：`ns:tag` 会保留完整限定名，可用 `prefix()` / `localName()` 取前后部分，但不会解析 `xmlns` 或校验前缀绑定。
8. **DOCTYPE / 实体**：支持文档内部 `<!ENTITY name "value">` 通用实体（文本和属性值均可展开，支持嵌套引用）；外部 DTD、参数实体、`ELEMENT` / `ATTLIST` 声明不处理。未知实体（如未声明的 `&nbsp;`）仍会原样保留成文本 `&nbsp;`。
9. **属性顺序不保证**：`attrs` 是 `Dict`，序列化后的属性顺序取决于字典遍历顺序，不要依赖它做逐字节比对。
10. **不自动加 XML 声明**：`stringify` 只输出节点本身；`parse` 会把声明保留成处理指令，手工搭树时需要自己添加 `<?xml ...?>`。
11. **编码按 UTF-8 处理**：读取的是原始字节文本，不解析 `encoding` 声明，也不会转码。
