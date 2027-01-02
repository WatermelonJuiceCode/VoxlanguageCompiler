# 正则表达式（re.v）

`Code.re` 是一个用纯 Vox 写的小型正则引擎：支持字符类、量词、锚点、捕获组、命名组、反向引用、非捕获组、前瞻、分支，以及带 `$0` / `$1` / `${name}` 模板的替换。它覆盖日常文本处理的大部分需求，但没有后顾、原子组和 Unicode 属性，回溯性能也不能和成熟引擎相比。

```vox
using Code;
using Code.re;
```

## 1. 最小示例

```vox
using Code;
using Code.re;

re.Regex digits = new re.Regex("\\d+");

Debug.log("full = ", digits.fullMatch("12345"));   // true
Debug.log("search = ", digits.search("a1b22"));    // true
Debug.log("find = ", digits.find("a1b22"));        // 1（字符下标，与 string.size() 一致）
Debug.log("count = ", digits.findAll("a1b22c333").size());  // 3
Debug.log("replace = ", digits.replaceAll("a1b22", "#"));   // a#b#

// 命名捕获组
re.Regex date = new re.Regex("(?<y>\\d{4})-(?<m>\\d{2})-(?<d>\\d{2})");
FinalList<re.Match> ms = date.findMatches("2026-11-28");
if (ms.size() > 0) {
    Debug.log("year = ", ms[0].named["y"]);      // 2026
    Debug.log("month = ", ms[0].named["m"]);     // 11
    Debug.log("whole = ", ms[0].groups[0]);      // 2026-11-28
}
```

> 在 Vox 字符串里写正则要注意转义：`\d` 必须写成 `"\\d"`，模式里的 `"` 写成 `\"`。

## 2. `re.Regex`（编译后的正则）

| 成员 | 说明 |
|---|---|
| `new re.Regex(string pattern)` | 构造时立刻编译模式 |
| `pattern` | 原始模式字符串（公开字段） |
| `tokens` | 编译后的 `List<RToken>`（公开字段，一般不用碰） |
| `groupCount` | 捕获组数量（不含第 0 组） |
| `fullMatch(string)` | 整个字符串完全匹配时返回 `true` |
| `search(string)` | 任意位置能匹配就返回 `true` |
| `find(string)` | 第一处匹配的起始**字符**下标（与 `string.size()` 一致），没有则 `-1` |
| `findMatches(string)` | 所有匹配，返回 `FinalList<Match>` |
| `findAll(string)` | 所有匹配到的文本，返回 `FinalList<string>` |
| `replaceAll(string s, string replacement)` | 替换所有匹配 |
| `replaceFirst(string s, string replacement)` | 只替换第一处 |

`Regex` 编译一次可以反复使用，循环里请复用对象，不要每次 `new`。

## 3. `re.Match`（一次匹配）

| 字段 | 类型 | 说明 |
|---|---|---|
| `start` | `int` | 匹配起点（字符下标，与 `string.size()` 一致） |
| `end` | `int` | 匹配终点（字符下标，不含） |
| `groups` | `FinalList<string>` | `groups[0]` 是整体匹配，`groups[1..]` 是各捕获组 |
| `named` | `Dict<string,string>` | 命名组名 → 文本 |

未参与匹配的可选组在 `groups` 里是空串。`new re.Match()` 会得到一个位于 0 的空匹配。

```vox
re.Regex kv = new re.Regex("(\\w+)=(\\w+)");
FinalList<re.Match> all = kv.findMatches("a=1, b=2");
foreach (re.Match m; m in all) {
    Debug.log(m.groups[1], " -> ", m.groups[2]);
}
```

## 4. 一次性快捷函数

| 函数 | 说明 |
|---|---|
| `re.fullMatch(pattern, s)` | 完整匹配 |
| `re.search(pattern, s)` | 是否存在匹配 |
| `re.find(pattern, s)` | 第一处匹配的起始字符下标 |
| `re.findAll(pattern, s)` | 所有匹配文本 |
| `re.findMatches(pattern, s)` | 所有匹配结果 |
| `re.replaceAll(pattern, s, replacement)` | 替换所有 |
| `re.replaceFirst(pattern, s, replacement)` | 只替换第一处 |

这些函数每次调用都会重新编译模式，适合一次性脚本；同一模式反复使用请建 `Regex` 对象。

## 5. `re.RToken`（编译后的 token）

`Regex` 编译后得到一棵由 `RToken` 组成的树。字段全部公开，调试正则或做语法工具时可以用来看“引擎到底把它编译成了什么”，平时不需要手动构造。

| 字段 | 类型 | 说明 |
|---|---|---|
| `type` | `int` | token 类型，取 `RTOK_*` 常量之一 |
| `ch` | `char` | 单字符（`chars` 为空时使用） |
| `chars` | `string` | 字面量字节序列或字符类集合 |
| `negate` | `bool` | 字符类 / `\B` 是否取反 |
| `minRep` / `maxRep` | `int` | 最少 / 最多重复次数，`-1` 表示无上限 |
| `groupIdx` | `int` | 分组编号；反向引用时表示引用的组号 |
| `children` | `List<RToken>` | 子节点（分组、分支、前瞻的内容） |
| `lazy` | `bool` | 是否懒惰量词 |

| 常量 | 值 | 对应语法 |
|---|---|---|
| `re.RTOK_CHAR` | 1 | 字面字符 |
| `re.RTOK_ANY` | 2 | `.` |
| `re.RTOK_CLASS` | 3 | `[...]`、`\d`、`\w`、`\s` |
| `re.RTOK_ANCHOR_S` | 4 | `^` |
| `re.RTOK_ANCHOR_E` | 5 | `$` |
| `re.RTOK_GROUP` | 6 | `(...)` |
| `re.RTOK_WORDB` | 7 | `\b` / `\B` |
| `re.RTOK_ALT` | 8 | `a\|b` |
| `re.RTOK_SEQ` | 9 | 分支里的一个序列 |
| `re.RTOK_LOOKAHEAD_POS` | 10 | `(?=...)` |
| `re.RTOK_LOOKAHEAD_NEG` | 11 | `(?!...)` |
| `re.RTOK_BACKREF` | 12 | `\1` … `\9` / `\k<name>` |
| `re.RTOK_NONCAP` | 13 | `(?:...)` 非捕获分组 |

```vox
re.Regex r = new re.Regex("a+b");
Debug.log("tokens = ", r.tokens.size());       // 2：'a+' 和 'b'
Debug.log("first type = ", r.tokens[0].type);  // 1（RTOK_CHAR）
```

## 6. 支持的语法

### 6.1 字符与字符类

| 语法 | 说明 |
|---|---|
| `abc` | 字面量 |
| `.` | 任意字符（UTF-8 感知，默认不匹配换行） |
| `[abc]` / `[^abc]` | 字符集 / 否定字符集 |
| `[a-z]` | ASCII 范围 |
| `[中-龥]` / `[\u4e00-\u9fa5]` | 按码点展开的 Unicode 范围 |
| `\d` `\D` `\w` `\W` `\s` `\S` | 数字 / 单词字符 / 空白及其否定 |
| `\n` `\t` `\r` `\0` | 控制字符 |
| `\uXXXX` | 4 位十六进制 Unicode 码点 |
| `\xHH` / `\u{1F600}` | 两位十六进制字节码点 / 任意长度花括号 Unicode 码点（字符类内也支持） |

### 6.2 量词

| 语法 | 说明 |
|---|---|
| `*` `+` `?` | 0+、1+、0 或 1 次 |
| `{n}` `{n,}` `{n,m}` | 恰好 n、至少 n、n 到 m 次 |
| `*?` `+?` `??` `{n,m}?` | 懒惰（最小匹配）版本 |

### 6.3 锚点、分组与分支

| 语法 | 说明 |
|---|---|
| `^` / `$` | 字符串开头 / 结尾 |
| `\b` / `\B` | 单词边界 / 非单词边界 |
| `(...)` | 捕获组 |
| `(?<name>...)` | 命名捕获组 |
| `(?:...)` | 非捕获分组（不占用组号） |
| `\1` … `\9` | 数字反向引用 |
| `\k<name>` | 命名反向引用（引用的命名组必须已定义） |
| `(?=...)` / `(?!...)` | 正 / 负前瞻（零宽） |
| `a\|b` | 分支，可嵌套 |

### 6.4 替换模板

| 语法 | 说明 |
|---|---|
| `$0` | 整体匹配 |
| `$1` … `$9` | 第 n 个捕获组 |
| `${name}` | 命名捕获组 |

```vox
re.Regex pair = new re.Regex("(\\w+)=(\\w+)");
Debug.log(pair.replaceAll("a=1, b=2", "$2:$1"));   // 1:a, 2:b
```

## 7. 不支持与已知限制

| 项 | 说明 |
|---|---|
| 后顾 `(?<=...)` `(?<!...)` | 不支持；构造时会明确抛 `ValueException` |
| 原子组 `(?>...)` | 不支持；构造时抛 `ValueException` |
| 条件分支 `(?(...)...)` | 不支持；构造时抛 `ValueException` |
| `\p{L}`、POSIX 字符类 | 不支持 |
| `\w` `\d` `\s` | **只认 ASCII**，中文不算单词字符 |
| `\b` | 中文与 ASCII 之间会算作边界 |
| 回溯 | `(a+)+b` 这类模式可能指数级变慢 |

## 8. 注意事项

1. **下标是字符下标**：`find` / `Match.start` / `Match.end` 与 `string.size()` 一样按 UTF-8 字符计数，不是字节位置。例如 `"你好"` 中匹配 `"好"` 的 `find` 结果是 `1`，而 `byteSize()` 是 `6`。
2. **`search` 只返回是否有匹配**：它不返回下标；需要下标请用 `find` / `findMatches`。匹配本身是 UTF-8 感知的。
3. **空匹配会前进一个字节**：`findMatches` / `replaceAll` 遇到零宽匹配时会复制一个字节再继续，避免死循环。
4. **大范围字符类很慢**：`[\u4e00-\u9fa5]` 会展开成两万多个码点，构造和匹配都明显变慢，能写成 `[中-龥]` 也一样慢；需要大量 CJK 匹配时建议缩小范围。
5. **模式要双重转义**：Vox 字符串里 `\\d` 才是正则的 `\d`，`\\u4e00` 才是 `\u4e00`。
6. **不匹配换行**：`.` 默认不匹配 `\n`，需要跨行时用 `[\s\S]` 之类的写法。
7. **正则不是解析器**：处理 XML / HTML / 配置语法时请用对应的 `Code.xml` / `Code.toml` 等模块。
