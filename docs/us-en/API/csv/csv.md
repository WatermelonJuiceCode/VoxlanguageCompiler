# CSV Reading & Writing (csv.v)

`Code.csv` handles RFC 4180-style CSV text. It parses text into a list of rows (each row a list of fields), writes rows back to text or to a file, and provides a header-aware `Table` so you can look up columns by name instead of by index.

```vox
using Code;
using Code.csv;
```

> Call through the `csv.` prefix, e.g. `csv.parse(text)` or `csv.parseTable(text)`.

---

## 1. Minimal Example

```vox
using Code;
using Code.csv;

string text = "name,age\nAlice,30\nBob,25";

// 1. Plain rows
FinalList<FinalList<string>> rows = csv.parse(text);
foreach (FinalList<string> row; row in rows) {
    Debug.log(row[0] + " is " + row[1]);
}

// 2. First row as header
csv.Table t = csv.parseTable(text);
Debug.log(t.get(0, "name"));   // Alice
Debug.log(t.get(1, "age"));    // 25

// 3. Back to text
Debug.log(csv.stringify(rows));
```

---

## 2. Parsing

| Function | Returns | Description |
|---|---|---|
| `parse(string text)` | `FinalList<FinalList<string>>` | Parse CSV text into all rows |
| `parseFile(File file)` | `FinalList<FinalList<string>>` | Read a file and parse it |
| `parseTable(string text)` | `Table` | Parse text, treating the first row as the header |
| `parseTableFile(File file)` | `Table` | Read a file and parse it into a table |

### 2.1 `csv.parse`

```vox
string text = "a,b,c\n1,2,3\n4,5,6";
FinalList<FinalList<string>> rows = csv.parse(text);

Debug.log(rows.size());        // 3
Debug.log(rows[0][0]);         // a
Debug.log(rows[2][2]);         // 6
```

- Supports comma separation, double-quoted fields, `""` for a literal quote, and newlines inside quoted fields.
- Recognizes `\r\n`, `\n`, and `\r` as line endings.
- A blank line parses as a row containing one empty field; a single trailing newline does not add an extra row.
- Every field is a `string`; no numeric conversion happens automatically.

### 2.2 `csv.parseFile`

```vox
csv.Table table = csv.parseTableFile(new File("./data.csv"));
```

- Raises `FileNotFoundException` when the file is missing.
- Reads the entire file into memory; split very large files yourself.
- Automatically strips a UTF-8 BOM, so the first column name will not contain `\uFEFF`.

---

## 3. Writing

| Function | Returns | Description |
|---|---|---|
| `escapeField(string s)` | `string` | Escape one field, quoting it when required |
| `stringify(FinalList<FinalList<string>> rows)` | `string` | Serialize rows to CSV text |
| `writeFile(File file, FinalList<FinalList<string>> rows)` | — | Write rows to a file |

### 3.1 `csv.escapeField`

```vox
Debug.log(csv.escapeField("plain"));          // plain
Debug.log(csv.escapeField("a,b"));            // "a,b"
Debug.log(csv.escapeField("say \"hi\""));     // "say ""hi"""
```

- Quotes the field only when it contains a comma, a double quote, `\n`, or `\r`.
- Double quotes inside the field are doubled.
- Leading and trailing spaces are preserved and do not by themselves trigger quoting.

### 3.2 `csv.stringify`

```vox
FinalList<FinalList<string>> rows = [["name", "age"], ["Alice", "30"]];
Debug.log(csv.stringify(rows));
// name,age
// Alice,30
```

- Every row ends with `\n`, including the last one.
- Output always uses `\n`, not platform-specific `\r\n`.
- Row order and field order follow the input exactly.

### 3.3 `csv.writeFile`

```vox
csv.writeFile(new File("./out.csv"), rows);
```

- Equivalent to `file.write(csv.stringify(rows))`; overwrites the target.
- Missing directories or permission errors surface from `File.write`.

---

## 4. `csv.Table` (Header-aware)

### 4.1 Fields

| Field | Type | Description |
|---|---|---|
| `headers` | `FinalList<string>` | Header names, in column order |
| `rows` | `FinalList<FinalList<string>>` | Data rows, **excluding** the header row |

### 4.2 Constructor

```vox
FinalList<string> headers = ["name", "age"];
FinalList<FinalList<string>> data = [["Alice", "30"], ["Bob", "25"]];
csv.Table t = new csv.Table(headers, data);
```

> Store the header and data in named lists before calling `new csv.Table(...)`. The current compiler handles inline nested-list arguments such as `new csv.Table([...], [[...]])` unreliably, and fields can come back empty.

### 4.3 Methods

| Method | Returns | Description |
|---|---|---|
| `size()` | `int` | Number of data rows (header excluded) |
| `columnCount()` | `int` | Number of columns defined by the header |
| `get(int i, string column)` | `string` | Field at row `i` and the named column; `""` if missing |
| `hasColumn(string column)` | `bool` | Whether the header contains this column |
| `rowAsDict(int i)` | `Dict<string, string>` | One row as a header-name → value map |

```vox
csv.Table t = csv.parseTable("name,age\nAlice,30\nBob,25");

Debug.log(t.size());              // 2
Debug.log(t.columnCount());       // 2
Debug.log(t.get(0, "name"));      // Alice
Debug.log(t.hasColumn("age"));    // true

Dict<string, string> row = t.rowAsDict(1);
Debug.log(row["name"]);           // Bob
```

- `get` returns `""` for an out-of-range row, an unknown column, or a row that is shorter than the header. It never throws.
- With duplicate header names, `get` uses the first occurrence.
- For rows shorter than the header, missing fields read as `""`; extra fields beyond the header are not included in `rowAsDict`.

---

## 5. Complete Text-to-Table Example

```vox
using Code;
using Code.csv;

string text = string("name,score\n")
    + "Alice,90\n"
    + "Bob,85\n"
    + "Carol,95\n";

csv.Table t = csv.parseTable(text);

int i = 0;
while (i < t.size()) {
    Debug.log(t.get(i, "name") + ": " + t.get(i, "score"));
    i = i + 1;
}

csv.writeFile(new File("./scores.csv"), t.rows);
```

---

## 6. Notes & Limitations

- **Malformed quoting raises**: unterminated quotes, a quote inside an unquoted field, and extra characters after a closing quote raise `ValueException` instead of silently producing corrupt fields.
- **No type inference**: every parsed field is a string. Convert to numbers yourself (for example with `toInt()`).
- **No normalization beyond quoting**: the parser does not collapse whitespace. Quotes are syntax, not content.
- **Blank lines are not skipped**: consecutive newlines create rows containing only `""`. Filter them out before relying on row numbers.
- **BOM is stripped automatically**: a leading UTF-8 BOM is removed before parsing.
- **Tables align by position**: `Table` trusts the header order and does not validate the width of each row.
- **Memory use**: `parse` / `parseFile` keep both the source text and the parsed structure. Consider a streaming approach for huge files.
- **Writing overwrites**: `writeFile` does not append and does not create directories.
