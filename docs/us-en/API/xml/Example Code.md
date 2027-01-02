# XML Example Code

This page demonstrates `Code.xml` with runnable Vox examples: parsing XML, traversing nodes, reading and writing attributes, building a node tree by hand, and serializing. See [xml.md](./xml.md) for detailed rules.

## Imports

```vox
using Code;
using Code.xml;
```

Call through the `xml.` prefix, for example `xml.parse(...)`, `xml.XmlNode`, or `xml.stringify(...)`. Every code block below includes both imports and can be copied and run on its own.

## 1. Minimal Runnable Example

```vox
using Code;
using Code.xml;

xml.XmlNode doc = xml.parse("<root><name>vox</name><item id=\"1\">a</item><item id=\"2\">b</item></root>");
xml.XmlNode root = doc.get("root");     // the root element under #document

Debug.log("name = ", root.get("name").content());  // name = vox

List<xml.XmlNode> items = root.getAll("item");
foreach (xml.XmlNode it; it in items) {
    Debug.log("id = ", it.attr("id"), " text = ", it.content());
}

// Build and serialize by hand
xml.XmlNode user = xml.XmlNode.makeElement("user");
user.setAttr("id", "42");
user.add(xml.XmlNode.makeElement("name").addText("alice"));
user.add(xml.XmlNode.makeElement("age").addText("30"));
Debug.log(xml.stringify(user));
```

## 2. Factories and Node Type Checks

`XmlNode` has five kinds of nodes: element, text, comment, CDATA, and processing instruction. Create them directly with the factory methods, then check their kind with `isXxx()`.

```vox
using Code;
using Code.xml;

xml.XmlNode element = xml.XmlNode.makeElement("item");
xml.XmlNode text = xml.XmlNode.makeText("hello");
xml.XmlNode comment = xml.XmlNode.makeComment("note");
xml.XmlNode cdata = xml.XmlNode.makeCDATA("a < b & c");
xml.XmlNode pi = xml.XmlNode.makePI("xml-stylesheet", "href=\"style.css\"");

if (element.isElement())  { Debug.log("element: ", element.tagName); }
if (text.isText())        { Debug.log("text: ", text.text); }
if (comment.isComment())  { Debug.log("comment: ", comment.text); }
if (cdata.isCDATA())      { Debug.log("cdata: ", cdata.text); }
if (pi.isPI())            { Debug.log("pi: ", pi.tagName, " ", pi.text); }

// Text and CDATA nodes are what an element's content() collects
xml.XmlNode note = xml.XmlNode.makeElement("note");
note.add(xml.XmlNode.makeText("a & "));
note.add(xml.XmlNode.makeCDATA("b < c"));
Debug.log(note.content());  // a & b < c
```

`kind` values: 1=element, 2=text, 3=comment, 4=CDATA, 5=processing instruction. `tagName`, `attrs`, `children`, and `text` are public fields; the methods below are usually safer.

## 3. Reading and Writing Attributes

```vox
using Code;
using Code.xml;

xml.XmlNode node = xml.XmlNode.makeElement("item");
node.setAttr("id", "42");
node.setAttr("lang", "zh");

Debug.log(node.hasAttr("id"));       // true
Debug.log(node.hasAttr("missing"));  // false
Debug.log(node.attr("id"));          // 42
Debug.log(node.attr("missing"));     // "": both a missing attribute and an empty one yield ""

FinalList<string> names = node.attrNames();
foreach (string name; name in names) {
    Debug.log("attr = ", name);
}

node.removeAttr("lang");
Debug.log(node.hasAttr("lang"));     // false: removing a missing attribute does not throw
Debug.log(node.hasAttr("id"));       // true
```

## 4. Children, Traversal, and Content

```vox
using Code;
using Code.xml;

xml.XmlNode doc = xml.parse("<root><name>vox</name><item id=\"1\">a</item><item id=\"2\">b</item><!--note--></root>");
xml.XmlNode root = doc.get("root");

Debug.log(root.size());                        // 4: name, item, item, comment
Debug.log(root.at(0).tagName);                 // name
Debug.log(root.get("name").content());         // vox
Debug.log(root.get("missing").tagName == "");  // true: a missing lookup yields an empty element
Debug.log(root.at(99).isText());               // true: out of range yields an empty text node

List<xml.XmlNode> items = root.getAll("item");
Debug.log(items.size());                       // 2
foreach (xml.XmlNode it; it in items) {
    Debug.log(it.attr("id"), " -> ", it.content());
}

FinalList<string> childNames = root.childNames();
foreach (string n; n in childNames) {
    Debug.log("child = ", n);
}

Debug.log(root.get("name").get("nested").isElement()); // true: still an empty element when no child exists
Debug.log(root.content());                     // "": content() only looks at direct text children
```

`get` / `getAll` search **direct child elements only** and do not recurse. Text inside a child element is not automatically rolled up into the parent's `content()`.

## 5. Appending Children: `add` and `addText`

```vox
using Code;
using Code.xml;

xml.XmlNode p = xml.XmlNode.makeElement("p");
p.addText("hello ");
p.add(xml.XmlNode.makeElement("b").addText("world"));

Debug.log(p.size());                   // 2
Debug.log(p.stringifyCompact());       // <p>hello <b>world</b></p>
Debug.log(p.at(0).isText());           // true
Debug.log(p.at(1).isElement());        // true
```

`add` and `addText` return the node itself, so chaining works (for example `.addText("world")`). `at(i)` returns the i-th child node.

## 6. Serialization and Escaping

```vox
using Code;
using Code.xml;

xml.XmlNode user = xml.XmlNode.makeElement("user");
user.setAttr("id", "42");
user.add(xml.XmlNode.makeElement("name").addText("alice"));
user.add(xml.XmlNode.makeElement("age").addText("30"));

Debug.log(user.stringify());          // 2-space indent
Debug.log(user.stringify(4));         // 4-space indent
Debug.log(user.stringifyCompact());   // compact output
Debug.log(xml.stringify(user));       // same as user.stringify(2)
Debug.log(xml.stringifyCompact(user));

Debug.log(xml.XmlNode.escapeText("a < b & c > d"));       // element content escaping
Debug.log(xml.XmlNode.escapeAttr("say \"hi\" & <go>"));   // attribute value escaping, also quotes
```

Serialization rules: an element without children is written as `<tag/>`; an element whose only child is text is written on one line; multiple children are expanded line by line with indentation; comments, CDATA, and processing instructions are preserved as-is. Inspect the output if you need specific hand-written whitespace.

## 7. Parse Entry Points and File I/O

```vox
using Code;
using Code.xml;

// Example input: the file must already exist; parseFile raises FileNotFoundException otherwise.
File inputFile = new File("./demo/config.xml");
xml.XmlNode document = xml.parseFile(inputFile);
xml.XmlNode root = document.get("config");
Debug.log(root.get("name").content());

// Manual parser, equivalent to xml.parse(text); structural errors raise ValueException with an XML: prefix.
xml.XmlParser parser = new xml.XmlParser("<root><ok/></root>");
xml.XmlNode parsed = parser.parse();
Debug.log(parsed.get("root").get("ok").isElement()); // true

// Example output: writeFile / writeFileCompact overwrite the target; make sure its directory exists.
File outFile = new File("./demo/out.xml");
File outCompact = new File("./demo/out.min.xml");
xml.writeFile(outFile, root);          // pretty format
xml.writeFileCompact(outCompact, root); // compact format
```

## Summary

### Typical Workflow

1. **Parse**: `xml.parse(text)` returns a `#document`; for a file use `xml.parseFile(file)`; to own the parser use `new xml.XmlParser(text).parse()`.
2. **Find the root**: `doc.get("root")`, or walk `doc.children` for the first element node.
3. **Traverse**: `get(name)` / `getAll(name)` search direct child elements, `childNames()` lists tag names, `size()` + `at(i)` visit all children, and `content()` collects direct text and CDATA.
4. **Edit/build**: create nodes with `makeElement`, `makeText`, `makeComment`, `makeCDATA`, `makePI`; change attributes with `setAttr` / `removeAttr`; append children with `add` / `addText`.
5. **Emit**: `stringify()` / `stringify(n)` / `xml.stringify(v)` or `writeFile`; for compact output use `stringifyCompact()` / `xml.stringifyCompact(v)` / `writeFileCompact`.

### Choosing an API

- **Parse text** with `xml.parse`, **parse a file** with `xml.parseFile`, **own the parser** with `XmlParser.parse`.
- **Attributes**: read `attr`, check `hasAttr`, write `setAttr`, remove `removeAttr`, enumerate `attrNames`.
- **Children**: `size`, `at`, `get`, `getAll`, `childNames`, `content`, `add`, `addText`.
- **Type checks**: `isElement`, `isText`, `isComment`, `isCDATA`, `isPI`.
- **Create by hand**: `XmlNode.makeElement`, `makeText`, `makeComment`, `makeCDATA`, `makePI`.
- **Serialize**: `XmlNode.stringify()`, `stringify(n)`, `stringifyCompact()`, `XmlNode.escapeText`, `XmlNode.escapeAttr`; top-level `xml.stringify`, `xml.stringifyCompact`, `xml.writeFile`, `xml.writeFileCompact`.

### Notes and Format Limits

- **`parse` returns `#document`**: find the real root with `doc.get("root")`; do not call `doc.content()` expecting the document text.
- **Direct children only**: `get` / `getAll` do not recurse; descend with `get` step by step.
- **`content()` does not recurse**: it concatenates only direct text and CDATA children.
- **`attr` uses the empty string for "missing"**: it cannot distinguish missing from empty; use `hasAttr` or `attrOr(key, fallback)` when it matters.
- **`at` out of range returns an empty text node**: not null, and no exception; check `size()` first.
- **`get` on a missing name returns an empty element**: its `tagName` is `""`, and further `get` calls keep returning empty elements.
- **No namespace URI resolution**: `ns:tag` keeps its full name; use `prefix()` / `localName()` to split it, but `xmlns` bindings are not processed.
- **DOCTYPE / entities**: internal `<!ENTITY name "value">` declarations are expanded in text and attributes; external DTDs, parameter entities and undeclared `&nbsp;` remain unsupported.
- **Attribute order is not guaranteed**: `attrs` is a `Dict`; do not compare serialized bytes.
- **No automatic XML declaration**: `stringify` emits only the node; parsing keeps a declaration as a processing instruction.
- **UTF-8 only**: the `encoding` declaration is not interpreted and no transcoding happens.
