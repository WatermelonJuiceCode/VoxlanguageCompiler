/-
## CSV (module)
Read and write RFC 4180 style CSV text. Rows and fields go in, rows and fields
come out, and Table adds header-name lookup so you can ask for a column by
name instead of by index 😊

RFC 4180 兼容的 CSV 解析和序列化

### 示例
```vox
using Code;
using Code.csv;

string text = "name,age\nAlice,30\nBob,25";

// 1. 二维列表
FinalList<FinalList<string>> rows = csv.parse(text);
foreach (FinalList<string> row; row in rows) {
    Debug.log(row[0] + " is " + row[1]);
}

// 2. 带 header 的 Table
csv.Table t = csv.parseTable(text);
Debug.log(t.get(0, "name"));   // Alice
Debug.log(t.get(1, "age"));    // 25

// 3. 序列化
string out = csv.stringify(rows);

// 4. 文件
csv.writeFile(new File("out.csv"), rows);
csv.Table t2 = csv.parseTableFile(new File("in.csv"));
-/

using Code;

// ===================== 解析器 =====================

/-
Parse CSV text into a list of rows, where each row is a list of fields.
Args:
 - text (string): the CSV text
Returns:
 - FinalList<FinalList<string>>: all rows, fields kept in order

把 CSV 文本解析成二维列表，每一行是一组字段。
参数：
 - text (string)：CSV 文本
返回：
 - FinalList<FinalList<string>>：所有行，字段按顺序排列
-/
FinalList<FinalList<string>> parse(string text) {
    if (text.byteSize() >= 3 && text.byteAt(0) == 239 && text.byteAt(1) == 187 && text.byteAt(2) == 191) { text = text.byteSubstr(3); }
    FinalList<FinalList<string>> rows = {};
    FinalList<string> currentRow = {};
    string field = "";
    bool inQuotes = false;
    int i = 0;
    int n = text.byteSize();

    const char QUOTE = '"';

    while (i < n) {
        char c = (char)text.byteAt(i);

        if (inQuotes) {
            // 引号内
            if (c == QUOTE) {
                // 检查是不是双引号转义 ""
                if (i + 1 < n && (char)text.byteAt(i + 1) == QUOTE) {
                    field = field + string(QUOTE);
                    i = i + 2;
                } else {
                    // 引号结束：后面只能是分隔符、换行或文件结尾
                    if (i + 1 < n) {
                        char nxt = (char)text.byteAt(i + 1);
                        if (nxt != ',' && nxt != '\n' && nxt != '\r') {
                            raise ValueException("CSV: unexpected character after closing quote");
                        }
                    }
                    inQuotes = false;
                    i = i + 1;
                }
            } else {
                field = field + string(c);
                i = i + 1;
            }
        } else {
            // 引号外
            if (c == QUOTE) {
                if (field.size() != 0) {
                    raise ValueException("CSV: quote in an unquoted field");
                }
                inQuotes = true;
                i = i + 1;
            } else if (c == ',') {
                currentRow.add(field);
                field = "";
                i = i + 1;
            } else if (c == '\n' || c == '\r') {
                // 行结束
                currentRow.add(field);
                rows.add(currentRow);
                currentRow = {};
                field = "";
                // 跳过 \r\n 或 \n 或 \r
                if (c == '\r' && i + 1 < n && (char)text.byteAt(i + 1) == '\n') {
                    i = i + 2;
                } else {
                    i = i + 1;
                }
            } else {
                field = field + string(c);
                i = i + 1;
            }
        }
    }

    if (inQuotes) {
        raise ValueException("CSV: unterminated quoted field");
    }

    // 处理最后一行（文件末尾没有换行）
    if (field.size() > 0 || currentRow.size() > 0) {
        currentRow.add(field);
        rows.add(currentRow);
    }

    return rows;
}

/-
Read a CSV file and parse it into rows.
Args:
 - file (File): the file to read
Returns:
 - FinalList<FinalList<string>>: all rows
Raises:
 - FileNotFoundException: when the file does not exist

读取 CSV 文件并解析成二维列表。
参数：
 - file (File)：要读取的文件
返回：
 - FinalList<FinalList<string>>：所有行
异常：
 - FileNotFoundException：文件不存在时抛出
-/
FinalList<FinalList<string>> parseFile(File file) {
    if (!file.isExists()) {
        raise FileNotFoundException("CSV file does not exist: " + file.path());
    }
    string content = file.readAll();
    return parse(content);
}

// ===================== 序列化 =====================

/-
Escape one field, wrapping it in quotes only when it holds a comma, a quote
or a newline.
Args:
 - s (string): the raw field text
Returns:
 - string: the field as it should appear in CSV

转义单个字段；只有含逗号、引号或换行时才用引号包起来。
参数：
 - s (string)：原始字段文本
返回：
 - string：可以直接写进 CSV 的字段
-/
string escapeField(string s) {
    const char QUOTE = '"';

    bool needQuote = false;
    int i = 0;
    while (i < s.byteSize()) {
        char c = (char)s.byteAt(i);
        if (c == ',' || c == QUOTE || c == '\n' || c == '\r') {
            needQuote = true;
            break;
        }
        i = i + 1;
    }
    if (!needQuote) { return s; }

    string r = string(QUOTE);
    i = 0;
    while (i < s.byteSize()) {
        char c = (char)s.byteAt(i);
        if (c == QUOTE) {
            r = r + string(QUOTE) + string(QUOTE);
        } else {
            r = r + string(c);
        }
        i = i + 1;
    }
    r = r + string(QUOTE);
    return r;
}

/-
Serialize rows back into CSV text, one line per row.
Args:
 - rows (FinalList<FinalList<string>>): the rows to write
Returns:
 - string: CSV text, each row ending with a newline

把二维列表序列化回 CSV 文本，每行一条记录。
参数：
 - rows (FinalList<FinalList<string>>)：要写入的行
返回：
 - string：每行以换行结尾的 CSV 文本
-/
string stringify(FinalList<FinalList<string>> rows) {
    string r = "";
    int i = 0;
    while (i < rows.size()) {
        FinalList<string> row = rows[i];
        int j = 0;
        while (j < row.size()) {
            if (j > 0) { r = r + ","; }
            r = r + escapeField(row[j]);
            j = j + 1;
        }
        r = r + "\n";
        i = i + 1;
    }
    return r;
}

/-
Write rows to a file as CSV.
Args:
 - file (File): the target file
 - rows (FinalList<FinalList<string>>): the rows to write

把二维列表以 CSV 形式写入文件。
参数：
 - file (File)：目标文件
 - rows (FinalList<FinalList<string>>)：要写入的行
-/
void writeFile(File file, FinalList<FinalList<string>> rows) {
    file.write(stringify(rows));
}

// ===================== Table（带 header） =====================

/-
A CSV table with a header row, so you can look columns up by name.

带表头的 CSV 表格，可以按列名取数据。
-/
class Table {
    public FinalList<string> headers;
    public FinalList<FinalList<string>> rows;

    /-
    Build a table from headers and data rows.
    Args:
     - h (FinalList<string>): the header names
     - r (FinalList<FinalList<string>>): the data rows

    用表头和数据行构造一个表格。
    参数：
     - h (FinalList<string>)：表头名称
     - r (FinalList<FinalList<string>>)：数据行
    -/
    public void _init_(FinalList<string> h, FinalList<FinalList<string>> r) {
        self.headers = h;
        self.rows = r;
    }

    /-
    How many data rows the table holds.
    Returns:
     - int: the row count

    表格里有多少数据行。
    返回：
     - int：行数
    -/
    public int size() {
        return self.rows.size();
    }

    /-
    How many columns the header defines.
    Returns:
     - int: the column count

    表头定义了多少列。
    返回：
     - int：列数
    -/
    public int columnCount() {
        return self.headers.size();
    }

    /-
    Get the field in row i under the named column; missing parts give "".
    Args:
     - i (int): the row index, starting at 0
     - column (string): the header name
    Returns:
     - string: the field, or "" when the row or column is missing

    取第 i 行、指定列的字段；找不到就返回空字符串。
    参数：
     - i (int)：行号，从 0 开始
     - column (string)：列名
    返回：
     - string：字段内容；行或列不存在时返回 ""
    -/
    public string get(int i, string column) {
        if (i < 0 || i >= self.rows.size()) { return ""; }
        int col = self.headers.indexOf(column);
        if (col < 0) { return ""; }
        FinalList<string> row = self.rows[i];
        if (col >= row.size()) { return ""; }
        return row[col];
    }

    /-
    Check whether the header has a column with this name.
    Args:
     - column (string): the header name
    Returns:
     - bool: true when the column exists

    判断表头里有没有这一列。
    参数：
     - column (string)：列名
    返回：
     - bool：列存在时返回 true
    -/
    public bool hasColumn(string column) {
        return self.headers.indexOf(column) >= 0;
    }

    /-
    Get one row as a Dict from header name to field value.
    Args:
     - i (int): the row index, starting at 0
    Returns:
     - Dict<string, string>: header names mapped to fields

    把一行取成「列名到字段值」的字典。
    参数：
     - i (int)：行号，从 0 开始
    返回：
     - Dict<string, string>：列名到字段值的映射
    -/
    public Dict<string, string> rowAsDict(int i) {
        Dict<string, string> d = {};
        if (i < 0 || i >= self.rows.size()) { return d; }
        FinalList<string> row = self.rows[i];
        int j = 0;
        while (j < self.headers.size() && j < row.size()) {
            d.add(self.headers[j], row[j]);
            j = j + 1;
        }
        return d;
    }
}

/-
Parse CSV text and treat the first row as the header.
Args:
 - text (string): the CSV text
Returns:
 - Table: a table with headers and data rows

解析 CSV 文本，并把第一行当作表头。
参数：
 - text (string)：CSV 文本
返回：
 - Table：带表头和数据行的表格
-/
Table parseTable(string text) {
    FinalList<FinalList<string>> rows = parse(text);
    if (rows.size() == 0) {
        FinalList<string> emptyH = {};
        FinalList<FinalList<string>> emptyR = {};
        return new Table(emptyH, emptyR);
    }
    FinalList<string> headers = rows[0];
    FinalList<FinalList<string>> data = {};
    int i = 1;
    while (i < rows.size()) {
        data.add(rows[i]);
        i = i + 1;
    }
    return new Table(headers, data);
}

/-
Read a CSV file and treat the first row as the header.
Args:
 - file (File): the file to read
Returns:
 - Table: a table with headers and data rows
Raises:
 - FileNotFoundException: when the file does not exist

读取 CSV 文件，并把第一行当作表头。
参数：
 - file (File)：要读取的文件
返回：
 - Table：带表头和数据行的表格
异常：
 - FileNotFoundException：文件不存在时抛出
-/
Table parseTableFile(File file) {
    FinalList<FinalList<string>> rows = parseFile(file);
    if (rows.size() == 0) {
        FinalList<string> emptyH = {};
        FinalList<FinalList<string>> emptyR = {};
        return new Table(emptyH, emptyR);
    }
    FinalList<string> headers = rows[0];
    FinalList<FinalList<string>> data = {};
    int i = 1;
    while (i < rows.size()) {
        data.add(rows[i]);
        i = i + 1;
    }
    return new Table(headers, data);
}