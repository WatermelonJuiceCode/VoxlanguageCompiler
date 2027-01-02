# XML (xml.v)

`Code.xml` is a hand-written XML parser and serializer: elements, text, comments, CDATA and processing instructions can be read, and node trees can be built by hand then emitted as pretty or compact XML. It targets configuration files and data exchange, supports internal `DOCTYPE` general entities, and deliberately skips external DTDs, namespace resolution and parameter entities.

```vox
using Code;
using Code.xml;
```

## 1. Minimal Example

```vox
using Code;
using Code.xml;

xml.XmlNode doc  = xml.parse("<root><name>vox</name><item id=\"1\">a</item><item id=\"2\">b</item></root>");
xml.XmlNode root = doc.get("root");     // the root element under #document

Debug.log("name = ", root.get("name").content());

List<xml.XmlNode> items = root.getAll("item");
foreach (xml.XmlNode it; it in items) {
    Debug.log("id = ", it.attr("id"), " text = ", it.content());
}

// Build and serialize
xml.XmlNode user = xml.XmlNode.makeElement("user");
user.setAttr("id", "42");
user.add(xml.XmlNode.makeElement("name").addText("alice"));
user.add(xml.XmlNode.makeElement("age").addText("30"));
Debug.log(xml.stringify(user));
```

## 2. `xml.XmlNode`

| Field | Type | Description |
| --- | --- | --- |
| `kind` | `int` | `1` element, `2` text, `3` comment, `4` CDATA, `5` processing instruction |
| `tagName` | `string` | Tag name, or the target name for a PI |
| `attrs` | `Dict<string,string>` | Attribute map (elements only) |
| `children` | `List<XmlNode>` | Child nodes |
| `text` | `string` | Content of a text / comment / CDATA / PI node |

| Type check | Description |
| --- | --- |
| `isElement()` | Element node |
| `isText()` | Text node |
| `isComment()` | Comment node |
| `isCDATA()` | CDATA node |
| `isPI()` | Processing instruction |

### 2.1 Factories

| Static method | Description |
| --- | --- |
| `XmlNode.makeElement(string name)` | New element |
| `XmlNode.makeText(string t)` | New text node |
| `XmlNode.makeComment(string t)` | New comment |
| `XmlNode.makeCDATA(string t)` | New CDATA node |
| `XmlNode.makePI(string target, string data)` | New processing instruction |

### 2.2 Attributes

| Method | Description |
| --- | --- |
| `attr(string key)` | Attribute value; `""` when missing |
| `attrOr(string key, string fallback)` | Attribute value, or `fallback` when missing |
| `hasAttr(string key)` | Whether the attribute exists |
| `setAttr(string key, string value)` | Add or overwrite an attribute |
| `removeAttr(string key)` | Remove it (no-op when missing) |
| `attrNames()` | All attribute names (`FinalList<string>`) |
| `prefix()` | Prefix before `:` in the tag name (empty when none) |
| `localName()` | Tag name after the prefix (the whole name when there is no prefix) |

### 2.3 Children and Content

| Method | Description |
| --- | --- |
| `size()` | Number of child nodes |
| `at(int i)` | Child by index; out of range returns an empty text node |
| `get(string name)` | First **direct child element** with that tag; empty element when absent |
| `getAll(string name)` | All matching direct child elements (`List<XmlNode>`) |
| `childNames()` | Tag names of all direct child elements (`FinalList<string>`) |
| `content()` | Concatenated text + CDATA of the direct children |
| `add(XmlNode child)` | Append a child and return self (chainable) |
| `addText(string t)` | Append a text child and return self |

```vox
xml.XmlNode p = xml.XmlNode.makeElement("p");
p.addText("hello ");
p.add(xml.XmlNode.makeElement("b").addText("world"));
Debug.log(p.stringifyCompact());     // <p>hello <b>world</b></p>
```

### 2.4 Serialization and Escaping

| Method | Description |
| --- | --- |
| `stringify()` | Pretty output with a 2-space indent |
| `stringify(int indent)` | Pretty output with a custom indent |
| `stringifyCompact()` | Compact output with no extra whitespace |
| `XmlNode.escapeText(string)` | Escape `&` `<` `>` for element content |
| `XmlNode.escapeAttr(string)` | Escape `&` `<` `>` `"` `'` for attribute values |

Serialization rules:

- an element without children becomes `<tag/>`;
- an element with exactly one text child is printed on one line as `<tag>text</tag>`;
- multiple children are expanded line by line with indentation;
- comments, CDATA and processing instructions are preserved verbatim;
- the `#document` container skips whitespace-only text nodes and joins top-level nodes with newlines.

## 3. Parser Entry Points

| Function | Description |
| --- | --- |
| `xml.parse(string text)` | Parse XML text and return a `#document` node |
| `xml.parseFile(File file)` | Read and parse a file; raises `FileNotFoundException` when missing |
| `new xml.XmlParser(text).parse()` | Use the parser object directly; equivalent to `xml.parse` |
| `xml.stringify(XmlNode node)` | Same as `node.stringify(2)` |
| `xml.stringifyCompact(XmlNode node)` | Same as `node.stringifyCompact()` |
| `xml.writeFile(File file, XmlNode node)` | Write pretty XML to a file |
| `xml.writeFileCompact(File file, XmlNode node)` | Write compact XML to a file |

```vox
xml.XmlNode doc = xml.parseFile(new File("./config.xml"));
xml.XmlNode root = doc.get("config");
xml.writeFile(new File("./out.xml"), root);
```

Structural problems — mismatched or unclosed tags, unquoted attribute values, and so on — raise `ValueException` with an `XML:` prefix and a character position.

## 4. Supported Syntax

| Syntax | Description |
| --- | --- |
| `<?xml version="1.0"?>` | XML declaration, parsed as a processing instruction |
| `<tag attr="v">...</tag>` | Elements and attributes (single or double quotes) |
| `<tag/>` | Self-closing element |
| `<!-- comment -->` | Comment |
| `<![CDATA[...]]>` | CDATA section |
| `&amp; &lt; &gt; &quot; &apos;` | The five predefined entities |
| `&#65;` / `&#x41;` | Decimal / hexadecimal numeric entities (invalid or out-of-range code points raise `ValueException`) |
| `<!DOCTYPE root [<!ENTITY name "value">]>` | Internal general entities; reference with `&name;` in text/attributes, nested references supported with a recursion limit |

## 5. Pitfalls

1. **`parse` returns `#document`** — fetch the real root with `doc.get("root")` or scan `doc.children`; `doc.content()` will not give you the document text.
2. **Only direct children are searched** — `get` / `getAll` do not recurse; walk down level by level.
3. **`content()` is not recursive** — it concatenates text and CDATA among the direct children only, so nested element text is not included.
4. **`attr` uses `""` for “missing”** — you cannot tell a missing attribute from an empty one; use `hasAttr` or `attrOr(key, fallback)`.
5. **`at` out of range returns an empty text node** — not null and not an exception; check `size()` first.
6. **`get` returns an empty element when absent** — its `tagName` is `""`, and further `get` calls on it keep returning empty elements, which can mask missing data.
7. **No namespace URI resolution** — `ns:tag` keeps its full qualified name; use `prefix()` / `localName()` to split it, but `xmlns` bindings are not resolved or validated.
8. **DOCTYPE / entities** — internal `<!ENTITY name "value">` declarations are supported in text and attributes, including nested references. External DTDs, parameter entities and `ELEMENT` / `ATTLIST` declarations are not processed. Unknown entities such as undeclared `&nbsp;` remain literal text.
9. **Attribute order is not guaranteed** — `attrs` is a `Dict`, so serialized attribute order follows dictionary iteration; do not rely on it for byte-exact comparisons.
10. **No automatic XML declaration** — `stringify` emits only the node itself. `parse` keeps a declaration as a PI; hand-built trees must add `<?xml ...?>` yourself.
11. **UTF-8 assumed** — the parser works on raw bytes and ignores any `encoding` declaration; it does not transcode.
