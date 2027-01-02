# INI 配置读写（ini.v）

`Code.ini` 用来读写经典的 `.ini` 配置文件：`[section]` 分节、`key = value` 键值对，以及 `#` / `;` 注释。解析结果是一个 `IniFile`，可以就地读取、修改、删除，再序列化回文本或文件。取不到的值可以给默认值，查起来很省心。

```vox
using Code;
using Code.ini;
```

> 调用时使用 `ini.` 前缀，例如 `ini.parse(text)`、`ini.IniFile`。

---

## 1. 最小示例

```vox
using Code;
using Code.ini;

string text = "[server]\nhost = localhost\nport = 8080\n\n[db]\nname = myapp";

ini.IniFile f = ini.parse(text);

Debug.log(f.get("server", "host"));          // localhost
Debug.log(f.get("server", "port"));          // 8080
Debug.log(f.getOr("db", "missing", "DEF"));  // DEF

f.set("db", "user", "admin");
f.removeKey("server", "port");

Debug.log(f.stringify());
```

---

## 2. 文件读写

```vox
ini.IniFile cfg = ini.parseFile(new File("./cfg.ini"));
ini.writeFile(new File("./out.ini"), cfg);
```

| 函数 | 返回 | 说明 |
|---|---|---|
| `parse(string text)` | `IniFile` | 解析 INI 文本 |
| `parseFile(File file)` | `IniFile` | 读取并解析文件；文件不存在时抛 `FileNotFoundException` |
| `writeFile(File file, IniFile f)` | — | 把文档写入文件 |
| `stringify(IniFile f)` | `string` | 把文档渲染成文本 |

- `writeFile` 会覆盖整个文件，不保留原文件里的注释和空行。
- 文件按 UTF-8 文本一次性读入。

---

## 3. `ini.IniFile`

### 3.1 字段

| 字段 | 类型 | 说明 |
|---|---|---|
| `sections` | `Dict<string, Dict<string, string>>` | section 名 → （键 → 值） |

全局键（没有写在任何 `[section]` 下面的键）放在名为 `""` 的 section 里。`new IniFile()` 会预先创建这个全局 section。

### 3.2 构造

```vox
ini.IniFile empty = new ini.IniFile();   // 只有一个空的全局 section
```

### 3.3 读取

| 方法 | 返回 | 说明 |
|---|---|---|
| `get(string section, string key)` | `string` | 取值；不存在时返回 `""` |
| `getOr(string section, string key, string dft)` | `string` | 取值；不存在时返回 `dft` |
| `has(string section, string key)` | `bool` | 某个 section 里是否有这个键 |
| `hasSection(string section)` | `bool` | section 是否存在 |
| `sectionNames()` | `FinalList<string>` | 所有 section 名 |
| `keyNames(string section)` | `FinalList<string>` | 某个 section 里的所有键 |
| `sectionDict(string section)` | `Dict<string, string>` | 某个 section 的键值表 |

```vox
Debug.log(f.get("server", "host"));       // localhost
Debug.log(f.get("server", "nope"));       // ""
Debug.log(f.getOr("server", "nope", "?"));// ?
Debug.log(f.hasSection("db"));            // true
Debug.log(f.has("db", "name"));           // true
```

- `get` 和 `getOr` 不会抛异常；section 或键任一不存在都按「缺失」处理。
- `keyNames` 对不存在的 section 返回空列表。
- `sectionDict` 返回的是内部的 `Dict`，修改它会影响文档本身。
- 全局 section 的名字是空字符串 `""`，所以 `sectionNames()` 会把它也算进去；只想要命名 section 时自行过滤空串。

### 3.4 修改

| 方法 | 说明 |
|---|---|
| `set(string section, string key, string value)` | 设置键值；section 不存在时自动创建 |
| `removeKey(string section, string key)` | 删除一个键；不存在时什么也不做 |
| `removeSection(string section)` | 删除整个 section 及其所有键 |

```vox
f.set("db", "user", "admin");
f.set("cache", "ttl", "60");     // 自动创建 [cache]

f.removeKey("server", "port");
f.removeSection("cache");
```

- 重复 `set` 同一个键会覆盖旧值。
- 删除全局 section（`""`）后，全局键会一起消失；之后 `set("", ...)` 会重新创建它。

### 3.5 输出

| 方法 | 返回 | 说明 |
|---|---|---|
| `stringify()` | `string` | 渲染成 INI 文本 |
| `_string_()` | `string` | 直接打印时的形式，等价于 `stringify()` |

```vox
Debug.log(f.stringify());
Debug.log(f);   // 与上一行相同
```

输出规则：

- 先输出全局 section 的键（不带 `[header]`），再输出各个命名 section。
- 每个命名 section 以 `[name]` 开头，键值写成 `key = value`。
- 每个命名 section 后面都会补一个空行（即使它没有任何键）。
- 不输出任何注释。

---

## 4. 支持的语法

```ini
; 分号注释
# 井号注释

appName = Vox          ; 行内注释
quoted = "hello # not a comment"
url = "http://example.com/a:b"
ratio: 0.75            ; 冒号分隔也可以

[server]
host = localhost
port = 8080
```

- section 头：`[name]`，名字两边的空白会被去掉。
- 键值分隔符：`=` 或 `:`，以第一次出现的为准。
- 值两边的空白会被去掉。
- 如果值被成对的单引号或双引号包住，外层引号会被剥掉；双引号内支持 `\n`、`\t`、`\r`、`\"`、`\\` 转义，单引号内保持字面值。
- 行内 `#` / `;` 只有在引号外才会被当作注释。

---

## 5. 说明与限制

- **没有类型**：所有值都是字符串。需要数字或布尔时自己转换。
- **不保留注释和顺序**：`stringify` 只输出当前内存中的键值，注释、空行、原始顺序都不会保留；`Dict` 的遍历顺序也不保证与文件一致。
- **不保留重复键**：同名键后写的覆盖先写的。
- **格式错误会抛异常**：缺少 `]`、某行既没有 `=` 也没有 `:`、或键名为空，都会抛出 `ValueException`。
- **多行与转义**：值可以包含换行（双引号里写 `\n`，`stringify` 会自动转义/加引号）；反斜杠续行和三引号写法仍不支持。
- **没有 include / 环境变量展开**：需要的话在读取后自行处理。
- **BOM 自动处理**：带 UTF-8 BOM 的文件会先去掉开头的 BOM 再解析。
- **大小写敏感**：section 名和键名都区分大小写。
