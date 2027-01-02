# CSV 读写（csv.v）

`Code.csv` 用来处理 RFC 4180 风格的 CSV 文本：既可以把文本解析成「行 → 字段」的二维列表，也可以把二维列表写回文本或文件。它还提供一个带表头的 `Table` 类，让你按列名取数据，而不必数下标。

```vox
using Code;
using Code.csv;
```

> 调用时使用 `csv.` 前缀，例如 `csv.parse(text)`、`csv.parseTable(text)`。

---

## 1. 最小示例

```vox
using Code;
using Code.csv;

string text = "name,age\nAlice,30\nBob,25";

// 1. 纯二维列表
FinalList<FinalList<string>> rows = csv.parse(text);
foreach (FinalList<string> row; row in rows) {
    Debug.log(row[0] + " is " + row[1]);
}

// 2. 第一行当表头
csv.Table t = csv.parseTable(text);
Debug.log(t.get(0, "name"));   // Alice
Debug.log(t.get(1, "age"));    // 25

// 3. 写回文本
Debug.log(csv.stringify(rows));
```

---

## 2. 解析

| 函数 | 返回 | 说明 |
|---|---|---|
| `parse(string text)` | `FinalList<FinalList<string>>` | 把 CSV 文本解析成所有行 |
| `parseFile(File file)` | `FinalList<FinalList<string>>` | 读取文件后解析 |
| `parseTable(string text)` | `Table` | 解析文本，并把第一行当表头 |
| `parseTableFile(File file)` | `Table` | 读取文件并解析成带表头的表格 |

### 2.1 `csv.parse`

```vox
string text = "a,b,c\n1,2,3\n4,5,6";
FinalList<FinalList<string>> rows = csv.parse(text);

Debug.log(rows.size());        // 3
Debug.log(rows[0][0]);         // a
Debug.log(rows[2][2]);         // 6
```

- 支持逗号分隔、双引号包裹、`""` 表示引号本身，以及字段内的换行。
- `\r\n`、`\n`、`\r` 都能识别为行结束。
- 空行会解析成「只含一个空字段」的记录；文件末尾的单个换行不会额外增加一行。
- 所有字段都是 `string`，不会自动转成数字。

### 2.2 `csv.parseFile`

```vox
csv.Table table = csv.parseTableFile(new File("./data.csv"));
```

- 文件不存在时抛出 `FileNotFoundException`。
- 一次性把整个文件读进内存；超大文件请自行分块处理。
- 会自动去掉 UTF-8 BOM，因此第一列名字不会带有 `\uFEFF`。

---

## 3. 序列化

| 函数 | 返回 | 说明 |
|---|---|---|
| `escapeField(string s)` | `string` | 转义单个字段（需要时加引号） |
| `stringify(FinalList<FinalList<string>> rows)` | `string` | 把二维列表写成 CSV 文本 |
| `writeFile(File file, FinalList<FinalList<string>> rows)` | — | 把二维列表写入文件 |

### 3.1 `csv.escapeField`

```vox
Debug.log(csv.escapeField("plain"));          // plain
Debug.log(csv.escapeField("a,b"));            // "a,b"
Debug.log(csv.escapeField("say \"hi\""));     // "say ""hi"""
```

- 只有当字段包含逗号、双引号、`\n` 或 `\r` 时才加双引号。
- 字段内部的双引号会写成两个双引号。
- 前后空格不会被去掉，也不会因此触发引号。

### 3.2 `csv.stringify`

```vox
FinalList<FinalList<string>> rows = [["name", "age"], ["Alice", "30"]];
Debug.log(csv.stringify(rows));
// name,age
// Alice,30
```

- 每一行都以 `\n` 结尾，包括最后一行。
- 输出固定使用 `\n`，不会根据平台改成 `\r\n`。
- 字段顺序和行顺序完全按传入的列表来。

### 3.3 `csv.writeFile`

```vox
csv.writeFile(new File("./out.csv"), rows);
```

- 内部就是 `file.write(csv.stringify(rows))`，会覆盖目标文件。
- 目录不存在或没有写权限时会由 `File.write` 报错。

---

## 4. `csv.Table`（带表头）

### 4.1 字段

| 字段 | 类型 | 说明 |
|---|---|---|
| `headers` | `FinalList<string>` | 表头名称，按列顺序 |
| `rows` | `FinalList<FinalList<string>>` | 数据行，**不含**表头 |

### 4.2 构造

```vox
FinalList<string> headers = ["name", "age"];
FinalList<FinalList<string>> data = [["Alice", "30"], ["Bob", "25"]];
csv.Table t = new csv.Table(headers, data);
```

> 建议先把表头和数据存到具名列表，再传给 `new csv.Table(...)`。当前编译器对 `new csv.Table([...], [[...]])` 这种内联嵌套列表实参的处理不稳定，可能出现字段读不到的情况。

### 4.3 方法

| 方法 | 返回 | 说明 |
|---|---|---|
| `size()` | `int` | 数据行数（不含表头） |
| `columnCount()` | `int` | 表头定义的列数 |
| `get(int i, string column)` | `string` | 第 `i` 行、指定列的字段；找不到时返回 `""` |
| `hasColumn(string column)` | `bool` | 表头里是否存在该列 |
| `rowAsDict(int i)` | `Dict<string, string>` | 把一行取成「列名 → 值」的字典 |

```vox
csv.Table t = csv.parseTable("name,age\nAlice,30\nBob,25");

Debug.log(t.size());              // 2
Debug.log(t.columnCount());       // 2
Debug.log(t.get(0, "name"));      // Alice
Debug.log(t.hasColumn("age"));    // true

Dict<string, string> row = t.rowAsDict(1);
Debug.log(row["name"]);           // Bob
```

- `get` 对越界的行号、不存在的列名、以及该行缺少这一列的情况，统一返回 `""`，不会抛异常。
- 表头有重复列名时，`get` 使用第一次出现的位置。
- 行比表头短时，缺失的字段按 `""` 处理；行比表头长时，多出来的字段不会出现在 `rowAsDict` 里。

---

## 5. 从文本到表格的完整例子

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

## 6. 说明与限制

- **非法引号会报错**：未闭合引号、未加引号字段中的引号、闭合引号后的多余字符都会抛 `ValueException`，不会静默生成损坏字段。
- **不推断类型**：解析结果全是字符串，需要整数/浮点请自己转换（例如 `toInt()`）。
- **不做转义以外的规范化**：解析器不会合并多余空白，也不会把 `"a"` 和 `a` 视为不同以外的特殊情况；引号只是语法。
- **空行不是被跳过**：连续换行会产生只含 `""` 的行；依赖行号时请先过滤。
- **BOM 自动处理**：带 BOM 的 UTF-8 输入会先去掉开头的 BOM，再解析。
- **表格按位置对齐**：`Table` 完全依赖表头顺序，不检查每一行的列数。
- **内存占用**：`parse` / `parseFile` 会同时保留整份文本和解析后的二维结构；大文件请考虑流式方案。
- **写文件会覆盖**：`writeFile` 不做追加，也不自动创建目录。
