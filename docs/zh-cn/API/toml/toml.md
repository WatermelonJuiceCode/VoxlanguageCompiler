# TOML 配置（toml.v）

`Code.toml` 是一个手写的小型 TOML 解析器：支持表、表数组、内联表、点号键、字符串、整数 / 浮点、布尔和日期时间。解析结果是 `TomlValue` 树，用 `get` / `at` / `asInt` 等方法取值，也可以通过 `stringify()` / `writeFile()` 写回 TOML。

```vox
using Code;
using Code.toml;
```

## 1. 最小示例

```vox
using Code;
using Code.toml;

string src = "[server]\nhost = \"localhost\"\nport = 8080\n\n[server.tls]\nenabled = true\n\n[[users]]\nname = \"alice\"\n[[users]]\nname = \"bob\"\n";

toml.TomlValue cfg = toml.parse(src);

Debug.log("host = ", cfg.get("server").get("host").asString());   // localhost
Debug.log("port = ", cfg.get("server").get("port").asInt());      // 8080
Debug.log("tls = ", cfg.get("server").get("tls").get("enabled").asBool()); // true

toml.TomlValue users = cfg.get("users");
int i = 0;
while (i < users.size()) {
    Debug.log("user = ", users.at(i).get("name").asString());
    i = i + 1;
}
```

## 2. `toml.TomlValue`（值节点）

每个值都有一个 `kind` 字段说明类型：

| `kind` | 类型 | 对应字段 |
|---|---|---|
| `0` | null | — |
| `1` | bool | `b` |
| `2` | int | `i`（`int64`） |
| `3` | double | `d` |
| `4` | string | `s` |
| `5` | array | `arr`（`List<TomlValue>`） |
| `6` | table | `tbl`（`Dict<string, TomlValue>`） |
| `7` | datetime | `s`（原始 ISO 文本） |

| 类型判断 | 取值 |
|---|---|
| `isNull()` `isBool()` `isInt()` `isDouble()` | 对应类型返回 `true` |
| `isString()` `isArray()` `isTable()` `isDateTime()` | 对应类型返回 `true` |
| `asBool()` | 非 bool 返回 `false` |
| `asInt()` | int 直接返回；double **截断**；其他返回 `0` |
| `asDouble()` | double 直接返回；int 转 double；其他返回 `0.0` |
| `asString()` | string / datetime 返回文本；其他返回 `""` |
| `_string_()` | 转成可读文本：`null`、`true`、数字、字符串、`[array]`、`{table}` |

取值函数都是“宽松”的：类型不匹配时返回零值，不会抛异常，所以务必先用 `isXxx()` 判断，或确认配置一定存在。

| 访问方法 | 说明 |
|---|---|
| `get(string key)` | 按键取子值；不是表或键不存在时返回 null |
| `has(string key)` | 表里是否有这个键 |
| `at(int idx)` | 按下标取数组元素；越界返回 null |
| `size()` | 数组 / 表 / 字符串的长度，其他类型返回 `0` |

```vox
toml.TomlValue port = cfg.get("server").get("port");
if (port.isInt()) {
    Debug.log("port = ", port.asInt());
}
```

## 3. 构造值（工厂方法）

| 静态方法 | 说明 |
|---|---|
| `TomlValue.makeNull()` | 新建 null |
| `TomlValue.makeBool(bool)` | 包装布尔 |
| `TomlValue.makeInt(int64)` | 包装整数 |
| `TomlValue.makeDouble(double)` | 包装浮点 |
| `TomlValue.makeString(string)` | 包装字符串 |
| `TomlValue.makeArray()` | 新建空数组 |
| `TomlValue.makeTable()` | 新建空表 |
| `TomlValue.makeDateTime(string iso)` | 包装 ISO 日期时间文本 |

```vox
toml.TomlValue root = toml.TomlValue.makeTable();
root.tbl.add("name", toml.TomlValue.makeString("vox"));
toml.TomlValue nums = toml.TomlValue.makeArray();
nums.arr.add(toml.TomlValue.makeInt(1));
nums.arr.add(toml.TomlValue.makeInt(2));
root.tbl.add("nums", nums);
Debug.log(root.get("name")._string_());
```

## 4. 解析入口

| 函数 | 说明 |
|---|---|
| `toml.parse(string text)` | 解析 TOML 文本，返回根表 |
| `toml.parseFile(File file)` | 读取文件并解析；文件不存在抛 `FileNotFoundException` |
| `new toml.TomlParser(text).parse()` | 手动使用解析器，语法错误抛 `ValueException` |

```vox
toml.TomlValue cfg = toml.parseFile(new File("./config.toml"));
Debug.log("keys = ", cfg.size());
```

语法错误统一抛 `ValueException`，消息里会带 `TOML:` 前缀，例如 `TOML: expected '=' after key`、`TOML: duplicate key 'port'`。

### 4.1 序列化与写文件

| 函数 | 说明 |
|---|---|
| `v.stringify()` | 把 `TomlValue` 根表写成 TOML 文本；顶层每个键一行，嵌套表和数组使用内联写法 |
| `toml.stringify(v)` | 等价于 `v.stringify()` |
| `toml.writeFile(File file, TomlValue v)` | 把 TOML 文本写入文件，覆盖已有文件但不自动创建目录 |

```vox
toml.TomlValue cfg = toml.parse("[server]\nport = 8080\n");
Debug.log(cfg.stringify());
File outFile = new File("./copy.toml");
toml.writeFile(outFile, cfg);
```

`stringify` 输出的顶层键顺序由 `Dict` 决定，不保证和原文件一致。`TomlValue` 的 null（`kind == 0`）在 TOML 中没有对应值，序列化会抛 `ValueException`；根值不是表也会抛异常。复数键名会自动加引号。嵌套表和表数组使用内联 `{ ... }` / `[ ... ]` 写法，合法且能被 `toml.parse` 读回。

## 5. 支持的语法

| 语法 | 示例 |
|---|---|
| 表 | `[server]`、`[server.tls]` |
| 表数组 | `[[users]]` |
| 点号键 | `server.host = "localhost"` |
| 基本字符串 | `"hello\nworld"`，支持 `\n \t \r \" \\ \b \f \uXXXX` |
| 字面字符串 | `'C:\path\no\escape'` |
| 多行字符串 | `"""..."""`、`'''...'''`（会吞掉开头第一个换行） |
| 整数 | `42`、`-7`、`1_000_000` |
| 浮点 | `3.14`、`1e9`、`2.5e-3` |
| 布尔 | `true` / `false` |
| 数组 | `[1, 2, 3]`、可跨行、可嵌套 |
| 内联表 | `{ host = "a", port = 80 }` |
| 日期时间 | `2026-11-28T10:30:00Z`、`2026-11-28`、`10:30:00` |
| 注释 | `# comment` |

## 6. 限制与注意事项

1. **写回格式**：`stringify` / `writeFile` 使用内联表/数组；顶层键顺序由 `Dict` 决定，不保留原文件注释和排版。
2. **日期时间只是字符串**：解析器只做格式识别，把原文存进 `kind == 7` 的 `s` 字段，不校验日期是否合法，也不拆出年月日；要处理时间请再交给 `Code.time`。
3. **特殊浮点与进制整数字面量**：支持 `inf` / `nan`（含符号），以及 `0x1F`、`0o17`、`0b1010` 等进制整数写法。
4. **`get` 不是路径查询**：`cfg.get("server.host")` 找不到嵌套键，必须写 `cfg.get("server").get("host")`。
5. **重复键会抛异常**：同一个表里重复定义键会抛 `ValueException`，这一点比某些宽松实现更严格。
6. **数组可以混类型**：`[1, "two", true]` 能解析，取值时要逐个判断 `kind` / `isXxx()`。
7. **类型不匹配静默返回零值**：`asInt()` 遇到字符串返回 `0`，容易把“配置写错”误当成“值为 0”，建议配合 `isInt()` 使用。
8. **整数溢出**：超大整数由 `toInt64()` 转换，超出 `int64` 范围时结果不可靠。
9. **键名有限制**：裸键只允许 `A-Z a-z 0-9 _ -`，其他字符请用引号包起来。
