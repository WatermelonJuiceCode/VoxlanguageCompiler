# CSV Example Code

This page demonstrates `Code.csv` with runnable Vox examples: parsing CSV text into a 2D list or a headed `Table`, reading by column name, and writing data back as text or a file. See [csv.md](./csv.md) for detailed rules.

## Imports

```vox
using Code;
using Code.csv;
```

Call through the `csv.` prefix, for example `csv.parse(...)`, `csv.parseTable(...)`, or `csv.Table`. Every code block below includes both imports and can be copied and run on its own.

## 1. Minimal Runnable Example

```vox
using Code;
using Code.csv;

string text = "name,age\nAlice,30\nBob,25";

// 1. A plain 2D list
FinalList<FinalList<string>> rows = csv.parse(text);
foreach (FinalList<string> row; row in rows) {
    Debug.log(row[0] + " is " + row[1]);
}

// 2. Treat the first row as headers
csv.Table t = csv.parseTable(text);
Debug.log(t.get(0, "name"));   // Alice
Debug.log(t.get(1, "age"));    // 25

// 3. Write back to text
Debug.log(csv.stringify(rows));
```

## 2. Parsing: `parse`, `parseFile`, `parseTable`, `parseTableFile`

```vox
using Code;
using Code.csv;

// Quoted fields may contain commas and newlines
string text = "id,note\n1,\"hello, world\"\n2,\"line1\nline2\"\n";
FinalList<FinalList<string>> rows = csv.parse(text);

Debug.log(rows.size());        // 3: header row + two data rows
Debug.log(rows[0].size());     // 2
Debug.log(rows[1][1]);         // hello, world
Debug.log(rows[2][1]);         // contains a real newline

// csv.parseTable treats the first row as headers
csv.Table t = csv.parseTable(text);
Debug.log(t.get(0, "note"));   // hello, world
Debug.log(t.size());           // 2: data rows only, excluding headers

// The example input file must already exist; a missing file raises FileNotFoundException
File dataFile = new File("./demo/data.csv");
FinalList<FinalList<string>> fromFile = csv.parseFile(dataFile);
Debug.log(fromFile.size());

csv.Table table = csv.parseTableFile(dataFile);
Debug.log(table.size());
Debug.log(table.get(0, "id"));
```

- Every field is a `string`; no numeric conversion is done.
- Empty lines parse as records with a single empty field; a single trailing newline does not add an extra row.
- The whole file is read into memory; a leading UTF-8 BOM is removed automatically.

## 3. `csv.Table`: Constructors, Fields, and Methods

```vox
using Code;
using Code.csv;

FinalList<string> headers = ["name", "age"];
FinalList<FinalList<string>> data = [["Alice", "30"], ["Bob", "25"]];
csv.Table t = new csv.Table(headers, data);

Debug.log(t.size());            // 2: data rows (not including headers)
Debug.log(t.columnCount());     // 2: columns defined by the headers
Debug.log(t.get(0, "name"));    // Alice
Debug.log(t.get(0, "age"));     // 30
Debug.log(t.get(9, "name"));    // "": out-of-range row returns an empty string
Debug.log(t.get(0, "missing")); // "": unknown column returns an empty string
Debug.log(t.hasColumn("age"));      // true
Debug.log(t.hasColumn("missing"));  // false

Dict<string, string> row = t.rowAsDict(1);
Debug.log(row["name"]);         // Bob
Debug.log(row["age"]);          // 25

// headers and rows are public fields, kept in column / data order
Debug.log(t.headers.size());    // 2
Debug.log(t.rows.size());       // 2
Debug.log(t.rows[0][1]);        // 30
```

- With duplicate header names, `get` uses the first occurrence.
- If a row is shorter than the headers, missing fields read as `""`; if it is longer, the extra fields do not appear in `rowAsDict`.
- When constructing a `Table`, prefer storing headers and data in named lists first and passing them to `new csv.Table(headers, data)`. The current compiler handles inline nested list arguments such as `new csv.Table([...], [[...]])` unreliably.

## 4. Serialization: `escapeField`, `stringify`, `writeFile`

```vox
using Code;
using Code.csv;

Debug.log(csv.escapeField("plain"));          // plain
Debug.log(csv.escapeField("a,b"));            // "a,b"
Debug.log(csv.escapeField("say \"hi\""));     // "say ""hi"""
Debug.log(csv.escapeField("line1\nline2"));   // contains a newline, so it is wrapped in double quotes
Debug.log(csv.escapeField(" padded "));       // " padded ": leading/trailing spaces do not trigger quoting

FinalList<string> headers = ["name", "note"];
FinalList<FinalList<string>> rows = [
    headers,
    ["Alice", "hello, world"],
    ["Bob", "line1\nline2"]
];
string text = csv.stringify(rows);
Debug.log(text);
// Every row ends in \n, including the last; field and row order follow the input lists exactly

// Example output: overwrites the target, so make sure its directory exists
File outFile = new File("./demo/out.csv");
csv.writeFile(outFile, rows);
```

`escapeField` quotes a field only when it contains a comma, double quote, `\n`, or `\r`, doubling embedded quotes. `stringify` always uses `\n` as the line terminator.

## Summary

### Typical Workflow

1. **Parse**: use `csv.parse(text)` / `csv.parseFile(file)` for a plain 2D list, or `csv.parseTable(text)` / `csv.parseTableFile(file)` when you want named columns.
2. **Traverse**: for a 2D list use `rows.size()` + `rows[i][j]` or `foreach`; for a `Table` use `size()` + `get(i, "column")`, and `rowAsDict(i)` for a whole row.
3. **Inspect structure**: `columnCount()` for the column count, `hasColumn(name)` for existence, and the `headers` / `rows` fields for raw data.
4. **Write back**: `csv.stringify(rows)` produces text and `csv.writeFile(file, rows)` saves it; use `csv.escapeField(s)` when building a field by hand.

### Choosing an API

- **Text → 2D list**: `csv.parse`; **file → 2D list**: `csv.parseFile`.
- **Text → headed table**: `csv.parseTable`; **file → headed table**: `csv.parseTableFile`.
- **Table access**: `size`, `columnCount`, `get`, `hasColumn`, `rowAsDict`; **construct**: `new csv.Table(headers, data)`.
- **Escape one field**: `csv.escapeField`; **whole table to text**: `csv.stringify`; **save**: `csv.writeFile`.

### Notes and Format Limits

- **No type inference**: parsed fields are all strings; convert integers and floats yourself (for example `toInt()`).
- **Empty lines are not skipped**: consecutive newlines produce rows containing only `""`; filter them if row numbers matter.
- **BOM handling**: a leading UTF-8 BOM is removed before parsing.
- **Tables are positional**: `Table` relies entirely on header order and does not validate each row's column count.
- **Missing fields return `""`**: `get` returns `""` for an out-of-range row, an unknown column, or a column absent from that row; it does not throw.
- **Duplicate headers**: `get` uses the first occurrence.
- **Memory use**: `parse` / `parseFile` keep the whole text and the parsed structure; use your own streaming approach for huge files.
- **Writing overwrites**: `writeFile` does not append and does not create directories.
