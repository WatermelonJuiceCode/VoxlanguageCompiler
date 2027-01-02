# JSON 解析与生成（json.v）

`Code.json` 把 JSON 文本解析成一棵 `JsonValue` 树，并提供一套「类型宽容」的取值接口：键不存在或下标越界时返回 null 值而不是直接崩溃，因此可以链式地一路 `.get(...).get(...)`。生成方向支持带缩进的美化输出和单行紧凑输出。

```vox
using Code;
using Code.json;
```

> 调用时使用 `json.` 前缀，例如 `json.parse(text)`、`json.JsonValue`。

---

## 1. 最小示例

```vox
using Code;
using Code.json;

json.JsonValue root = json.parse("{\"name\":\"vox\",\"age\":3,\"tags\":[\"lang\",\"fast\"]}");

Debug.log(root.get("name").asString());         // vox
Debug.log(root.get("age").asInt());             // 3
Debug.log(root.get("tags").at(0).asString());   // lang
Debug.log(root.get("missing").isNull());        // true

Debug.log(root.stringify(2));                   // 美化输出
Debug.log(root.stringifyCompact());             // 单行输出
```

---

## 2. `json.JsonValue`

### 2.1 字段

| 字段 | 类型 | 说明 |
|---|---|---|
| `kind` | `int` | 当前类型：0=null，1=bool，2=int，3=double，4=string，5=array，6=object |
| `b` | `bool` | 布尔值 |
| `i` | `int64` | 整数值 |
| `d` | `double` | 浮点值 |
| `s` | `string` | 字符串值 |
| `arr` | `List<JsonValue>` | 数组元素 |
| `obj` | `Dict<string, JsonValue>` | 对象成员 |

一般不用直接改这些字段；用下面的工厂和取值方法更安全。

### 2.2 工厂方法

| 方法 | 说明 |
|---|---|
| `JsonValue.makeNull()` | 创建 null 值 |
| `JsonValue.makeBool(bool x)` | 包装布尔 |
| `JsonValue.makeInt(int64 x)` | 包装整数 |
| `JsonValue.makeDouble(double x)` | 包装浮点数 |
| `JsonValue.makeString(string x)` | 包装字符串 |
| `JsonValue.makeArray(List<JsonValue> a)` | 包装数组，元素会被复制 |
| `JsonValue.makeObject(Dict<string, JsonValue> o)` | 包装对象，成员会被复制 |

```vox
Dict<string, json.JsonValue> obj = {};
obj.add("name", json.JsonValue.makeString("小明"));
obj.add("age",  json.JsonValue.makeInt(12));
obj.add("tags", json.JsonValue.makeArray([
    json.JsonValue.makeString("vox"),
    json.JsonValue.makeString("json")
]));

json.JsonValue v = json.JsonValue.makeObject(obj);
Debug.log(v.stringifyCompact());
```

### 2.3 类型判断

| 方法 | 说明 |
|---|---|
| `isNull()` | 是否 null |
| `isBool()` | 是否布尔 |
| `isInt()` | 是否整数 |
| `isDouble()` | 是否浮点数 |
| `isString()` | 是否字符串 |
| `isArray()` | 是否数组 |
| `isObject()` | 是否对象 |

### 2.4 类型转换取值

| 方法 | 返回 | 行为 |
|---|---|---|
| `asBool()` | `bool` | 不是 bool 时返回 `false` |
| `asInt()` | `int64` | int 直接返回；double 截断；bool 转 0/1；其它返回 0 |
| `asDouble()` | `double` | double 直接返回；int 转 double；其它返回 0.0 |
| `asString()` | `string` | **只有** string 返回值，其它类型返回 `""` |
| `asArray()` | `List<JsonValue>` | 只有数组返回值；返回元素副本，非数组返回空列表 |
| `asObject()` | `Dict<string, JsonValue>` | 只有对象返回值；返回成员副本，非对象返回空字典 |

```vox
json.JsonValue v = json.parse("{\"n\":1,\"f\":1.9,\"b\":true}");

Debug.log(v.get("n").asInt());      // 1
Debug.log(v.get("f").asDouble());   // 1.9
Debug.log(v.get("f").asInt());      // 1（截断，不是四舍五入）
Debug.log(v.get("b").asInt());      // 1
Debug.log(v.get("n").asString());   // ""（不会自动转成 "1"）

json.JsonValue arr = json.parse("[10, 20, 30]");
List<json.JsonValue> values = arr.asArray(); // 副本；修改 values 不改变 arr
Debug.log(values.size());           // 3
Debug.log(values[1].asInt());       // 20
Debug.log(json.JsonValue.makeNull().asArray().size()); // 0（非数组返回空列表）
```

### 2.5 访问

| 方法 | 返回 | 说明 |
|---|---|---|
| `get(string key)` | `JsonValue` | 取对象成员；不是对象或键不存在时返回 null 值 |
| `at(int idx)` | `JsonValue` | 取数组元素；不是数组或越界时返回 null 值 |
| `size()` | `int` | 数组长度 / 对象成员数 / 字符串长度；其它类型返回 0 |
| `has(string key)` | `bool` | 对象里是否有这个成员 |

```vox
json.JsonValue root = json.parse("{\"a\":{\"b\":[10, 20]}}");

Debug.log(root.get("a").get("b").at(1).asInt()); // 20
Debug.log(root.get("a").has("b"));               // true
Debug.log(root.get("a").get("b").size());        // 2
```

- 链式访问是安全的：`get` / `at` 在类型不对时返回 null 值，不会访问空指针。
- 但 `asInt()` 等对 null 会返回 0，所以**取不到值和值本来就是 0 无法区分**。重要数据请先 `isNull()` 或 `has()` 判断。

### 2.6 序列化

| 方法 | 说明 |
|---|---|
| `stringify()` | 输出带换行、但不缩进（等价于 `stringify(0)`） |
| `stringify(int indent)` | 按嵌套深度每层缩进 `indent` 个空格，闭合括号对齐 |
| `stringifyCompact()` | 单行紧凑输出 |
| `_string_()` | 直接打印时的形式，等价于 `stringifyCompact()` |

```vox
Debug.log(v.stringify(4));       // 四空格缩进
Debug.log(v.stringify(0));       // 有换行但不缩进
Debug.log(v.stringifyCompact()); // 一行
```

- 浮点值如果是整数（如 `3.0`），输出时会补上 `.0`，避免被误读成整数。
- 空数组输出 `[]`，空对象输出 `{}`。
- 无参 `stringify()` **不会缩进**，只加换行；想要两空格请用 `stringify(2)` 或顶层 `json.stringify(v)`。
- 缩进按嵌套深度递归增加，闭合方括号/花括号会回到对应层级并与开头对齐。
- 字符串会转义 `\`、`"`、`\n`、`\r`、`\t`、`\b`、`\f`。

---

## 3. 顶层函数

| 函数 | 返回 | 说明 |
|---|---|---|
| `parse(string text)` | `JsonValue` | 解析 JSON 文本；语法错误抛 `ValueException` |
| `parseFile(File file)` | `JsonValue` | 读取并解析文件；文件不存在抛 `FileNotFoundException` |
| `writeFile(File file, JsonValue v)` | — | 以两空格美化格式写入文件 |
| `writeFileCompact(File file, JsonValue v)` | — | 以紧凑格式写入文件 |
| `stringify(JsonValue v)` | `string` | 两空格美化输出（等价于 `v.stringify(2)`） |
| `stringifyCompact(JsonValue v)` | `string` | 单行紧凑输出 |

### 3.1 从文件读取

```vox
json.JsonValue cfg = json.parseFile(new File("./config.json"));
string host = cfg.get("server").get("host").asString();
int port = cfg.get("server").get("port").asInt();
```

### 3.2 写入文件

```vox
json.writeFile(new File("./out.json"), cfg);
json.writeFileCompact(new File("./out.min.json"), cfg);
```

- `writeFile` 会覆盖目标文件。
- `parse` 会把整段文本保存在解析器里；解析完成后 `JsonParser` 的位置停在末尾，不适合直接复用，重新解析请新建实例。

---

## 4. `json.JsonParser`（底层）

```vox
json.JsonParser parser = new json.JsonParser("{\"ok\":true}");
json.JsonValue v = parser.parse();
```

| 方法 | 说明 |
|---|---|
| `new JsonParser(string text)` | 为一段文本创建解析器 |
| `parse()` | 解析整段文本并返回根值；有多余字符或语法错误时抛 `ValueException` |

一般直接用 `json.parse(...)` 就够了；需要复用解析逻辑或分步处理时才会碰这个类。

---

## 5. 说明与限制

- **不支持注释和尾逗号**：这是标准 JSON 解析器，`//`、`/* */`、`{"a":1,}` 都会报错。
- **对象顺序不保证**：成员保存在 `Dict` 里，序列化顺序不保证与原文一致，不要依赖键的顺序。
- **重复键后者覆盖前者**：解析和 `makeObject` 都使用 `Dict.add`，同名键只保留最后一个。
- **整数是 `int64`**：超出 `int64` 范围会抛 `TypeException`；超长小数会丢精度（转成 `double`）。
- **Unicode 转义**：支持 `\uXXXX` 和 UTF-16 代理对（`\uD83D\uDE00` 会生成 emoji）；孤立代理项、非法十六进制转义和字符串中未转义的控制字符会抛 `ValueException`。
- **数字语法按标准 JSON 校验**：`01`、`1.`、`1e`、`-` 等非法写法会抛 `ValueException`。
- **`asString()` 不做隐式转换**：数字、布尔、null 都返回 `""`，需要字符串请先判断类型再自行转换。
- **`asArray()` / `asObject()` 返回副本**：非对应类型返回空容器；需要区分空容器和类型错误时先用 `isArray()` / `isObject()`。
- **`stringify(0)` 不是紧凑输出**：它仍然有换行，只是没有缩进；要单行请用 `stringifyCompact()`。
- **文件整体读入内存**：大文件请自行分片或使用流式方案。
