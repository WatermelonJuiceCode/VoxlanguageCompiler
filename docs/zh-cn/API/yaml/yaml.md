# YAML 配置（yaml.v）

`Code.yaml` 是一个 YAML 子集解析器和序列化器：支持注释、嵌套映射、列表、映射列表、标量、引号字符串以及内联 `[a, b]` / `{a: 1}` 集合。解析结果是 `YamlValue` 树，可以再用 `get` / `at` / `asString` 取值。支持多文档（`parseAll`）、块标量（`|` / `>`）和锚点/别名（`&anchor` / `*alias`）；不支持合并键 `<<`，序列化时会展开别名。

```vox
using Code;
using Code.yaml;
```

## 1. 最小示例

```vox
using Code;
using Code.yaml;

yaml.YamlValue cfg = yaml.parse("name: vox\nage: 3\nserver:\n  host: localhost\n  port: 8080\nusers:\n  - name: alice\n    age: 30\n  - name: bob\n    age: 25");

Debug.log("name = ", cfg.get("name").asString());   // vox
Debug.log("age = ", cfg.get("age").asInt());         // 3
Debug.log("host = ", cfg.get("server").get("host").asString()); // localhost

yaml.YamlValue users = cfg.get("users");
int i = 0;
while (i < users.size()) {
    Debug.log("user = ", users.at(i).get("name").asString());
    i = i + 1;
}

// 构造并序列化
yaml.YamlValue out = yaml.YamlValue.makeMap();
out.set("name", yaml.YamlValue.makeString("vox"));
yaml.YamlValue tags = yaml.YamlValue.makeList();
tags.add(yaml.YamlValue.makeString("lang"));
out.set("tags", tags);
Debug.log(yaml.stringify(out));
```

## 2. `yaml.YamlValue`（值节点）

| `kind` | 类型 | 对应字段 |
|---|---|---|
| `0` | null | — |
| `1` | bool | `b` |
| `2` | int | `i`（`int64`） |
| `3` | double | `d` |
| `4` | string | `s` |
| `5` | list | `lst`（`List<YamlValue>`） |
| `6` | map | `mp`（`Dict<string, YamlValue>`） |

| 类型判断 | 说明 |
|---|---|
| `isNull()` `isBool()` `isInt()` `isDouble()` | 对应类型返回 `true` |
| `isString()` `isList()` `isMap()` | 对应类型返回 `true` |

| 转换 | 规则 |
|---|---|
| `asBool()` | bool 直接返回；**int 非 0 为 true**；其他为 `false` |
| `asInt()` | int 直接返回；double 截断；bool 给 `0` / `1`；其他给 `0` |
| `asDouble()` | double 直接返回；int 转 double；其他给 `0.0` |
| `asString()` | string 返回文本；int / double / bool 转文本；null 返回 `"null"`；**list / map 返回 `""`** |

注意 `asString()` 会把 null 变成字符串 `"null"`，也会把数字转成文本；如果只想接受真正的字符串，先判断 `isString()`。

| 访问 / 修改 | 说明 |
|---|---|
| `get(string key)` | 取映射里的值；不是 map 或键不存在时返回 null |
| `has(string key)` | 映射里是否有该键 |
| `at(int idx)` | 取列表元素；越界或不是 list 时返回 null |
| `size()` | list / map / string 的长度；其他类型返回 `0` |
| `set(string key, YamlValue v)` | 写入 / 覆盖映射键；不是 map 时**静默无操作** |
| `add(YamlValue v)` | 追加到列表；不是 list 时**静默无操作** |
| `keys()` | 映射的所有键（`List<string>`）；不是 map 时返回空列表 |

```vox
yaml.YamlValue port = cfg.get("server").get("port");
if (port.isInt()) {
    Debug.log("port = ", port.asInt());
}
```

## 3. 构造值（工厂方法）

| 静态方法 | 说明 |
|---|---|
| `YamlValue.makeNull()` | 新建 null |
| `YamlValue.makeBool(bool)` | 包装布尔 |
| `YamlValue.makeInt(int64)` | 包装整数 |
| `YamlValue.makeDouble(double)` | 包装浮点 |
| `YamlValue.makeString(string)` | 包装字符串 |
| `YamlValue.makeList()` | 新建空列表 |
| `YamlValue.makeMap()` | 新建空映射 |

```vox
yaml.YamlValue root = yaml.YamlValue.makeMap();
root.set("name", yaml.YamlValue.makeString("vox"));
root.set("age", yaml.YamlValue.makeInt(3));
```

## 4. 解析与序列化入口

| 函数 | 说明 |
|---|---|
| `yaml.parse(string text)` | 解析 YAML 文本，返回第一个文档的根值 |
| `yaml.parseAll(string text)` | 解析由独占一行的 `---` / `...` 分隔的全部文档，返回 `FinalList<YamlValue>` |
| `yaml.parseFile(File file)` | 读取文件并解析第一个文档；文件不存在抛 `FileNotFoundException` |
| `yaml.parseAllFile(File file)` | 读取文件并解析全部文档 |
| `new yaml.YamlParser(text).parse()` | 手动使用解析器，等价于 `yaml.parse` |
| `yaml.stringify(YamlValue v)` | 等价于 `v.stringify()`，2 空格缩进 |
| `yaml.stringifyCompact(YamlValue v)` | 等价于 `v.stringifyCompact()`，单行流式 `[...]` / `{...}` |
| `yaml.writeFile(File file, YamlValue v)` | 以 YAML 格式写入文件 |
| `yaml.writeFileCompact(File file, YamlValue v)` | 以紧凑格式写入文件 |

## 5. 支持的语法

| 语法 | 示例 |
|---|---|
| 注释 | `# comment`（字符串里的 `#` 不会被误删） |
| 映射 | `key: value`，可嵌套 |
| 列表 | `- item`，可嵌套 |
| 映射列表 | `- name: alice` + 后续同缩进的 `age: 30` |
| 标量 | `null` / `~`、`true` / `false`、整数、浮点、普通字符串 |
| 双引号字符串 | `"a\nb"`，支持 `\n \t \r \" \\` |
| 单引号字符串 | `'a\nb'`，不处理转义 |
| 内联列表 | `[a, b, c]`，可嵌套 |
| 内联映射 | `{a: 1, b: 2}` |
| 文档分隔 | 独占一行的 `---` / `...`；`parseAll` 返回多个文档 |
| 块标量 | `|` 保留换行，`>` 折叠换行；支持 `|+` / `|-` / `>+` / `>-` 裁剪控制 |
| 锚点 / 别名 | `key: &name value`、`key: *name`、列表/嵌套块上的锚点；别名复用同一个 `YamlValue` 对象 |

## 6. 限制与注意事项

1. **格式错误会抛异常**：映射行缺少 `key: value`、重复键、Tab 缩进、孤立的多行裸标量等都会抛 `ValueException`。
2. **冒号后必须有空格**：`key: value` 才是映射，`key:value` 不是；同理内联映射里的 `a:1` 也无效。
3. **缩进只能用空格**：Tab 不能用于缩进，出现时报 `ValueException`。
4. **紧凑输出使用流式集合**：`stringifyCompact()` 输出单行 `[...]` / `{...}`，嵌套结构仍是合法 YAML，可被 `yaml.parse` 读回。
5. **根节点**：支持流式集合、映射、列表和单个标量（如 `hello` 解析为字符串）。
6. **`get` 不是路径查询**：`cfg.get("server.host")` 取不到嵌套键，要逐层 `get`。
7. **`size()` 支持字符串**：字符串返回字节长度（`size()`），`.s.size()` 同样可用。
8. **重复键报错**：同一映射里重复定义键会抛 `ValueException`；`set` 仍可覆盖已有键。
9. **锚点、别名与合并键**：支持 `&anchor` / `*alias`（标量、映射、列表、流式集合和映射列表），未知别名会抛 `ValueException`；YAML 合并键 `<<` 尚未实现，`stringify` 也不会输出锚点/别名而是展开结果。
10. **数字识别有边界**：`1e9` 能识别为 double，但 `0x10`、`1_000` 会当成字符串。
11. **类型不匹配静默返回零值**：`asInt()` 遇到字符串给 `0`，建议配合 `isInt()` 使用。
