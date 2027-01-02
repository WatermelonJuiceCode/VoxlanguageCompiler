# string

UTF-8 文本类型。**所有字符下标/长度默认按 Unicode 码点（字）计算**，字节操作单独用 `byte*` API。

## 属性和索引
- `s[i]`：第 i 个字符，返回单字符 `string`；负索引从末尾算；越界行为按索引实现（优先使用 `charAt()`）。
- `s.length` 不是 API，长度用 `size()`。
- `foreach (string ch; ch in s)`：按 UTF-8 字符遍历。

## 查询 / 长度
| API | 返回值与行为 |
|---|---|
| `size()` / `charCount()` | 字数（码点数），两者等价 |
| `byteSize()` | UTF-8 字节数；`"你好".byteSize() == 6` |
| `empty()` | 是否空字符串 |
| `byteAt(i)` | 第 i 个原始字节，`0..255`；越界返回 `-1` |
| `codeAt(i)` | 第 i 个字符的 Unicode 码点；负数或越界返回 `-1` |

## 查找与判断
| API | 说明 |
|---|---|
| `find(needle)` / `indexOf(needle)` | 第一次出现的**字符下标**；找不到 `-1` |
| `lastIndexOf(needle)` | 最后一次出现的字符下标；找不到 `-1` |
| `contains(needle)` | 是否包含子串 |
| `startsWith(prefix)` / `endsWith(suffix)` | 是否以指定文本开头/结尾 |

## 截取 / 变换（返回新 string）
| API | 说明 |
|---|---|
| `substr(start[, len])` | 按字符截取；start<0 当 0；len 省略取到末尾；len<=0 空串 |
| `slice(start?, end?, step?)` | Python 风格切片，按字符；step 不能为 0（否则 `ValueException`） |
| `charAt(i)` | 第 i 个字符，返回单字符 string；负索引支持；越界返回空串 |
| `toUpper()` / `toLower()` | 只转换 ASCII 字母 a-z/A-Z；不会转换中文或其他 Unicode 大小写 |
| `trim()` / `trimStart()` / `trimEnd()` | 去掉两端/开头/末尾的空白（C++ 空白字符） |
| `reverse()` | 按 UTF-8 字符反转 |
| `repeat(n)` | 重复 n 次；n<=0 返回空串 |
| `replace(old, new)` | 替换所有非重叠出现；old 为空时返回原串 |
| `padLeft(totalChars[, fill])` / `padRight(totalChars[, fill])` | 按字符数补齐到 totalChars，fill 默认空格 |
| `insert(pos, s)` | 在字符位置 pos 插入，返回新串；pos 限制在 0..字数 |
| `erase(start, len)` | 按字符删除；len<0 删到末尾；start>=字数返回原串 |

## 字节 API（仅在处理编码/二进制时需要）
- `byteSize()`、`byteAt(i)`、`byteSubstr(start[, len])` 使用原始字节下标。
- 编码、哈希、压缩、协议等底层操作才用字节 API；普通中文文本处理请用 `size()` / `substr()` / `charAt()`，避免把 UTF-8 字节当一个字符。

## 格式化 / 拼接
- `format(args...)`：把字符串中的 `{}` 依次替换为参数（用 `vox_str` 转换）；`{{` / `}}` 表示字面 `{` / `}`；参数不足时保留 `{}`。
- `+` 拼接字符串（可与 string/char 等右侧值配合），`+=` 追加；`==` / `!=` 比较内容。
- `join(sep)` 是 List 的方法，不是 string 方法；字符串转列表用 `split(sep)`，返回 `List<string>`。

## 转换
- `s.toInt()` / `s.toInt64()` / `s.toDouble()`：解析失败或溢出抛 `TypeException`。
- `s.hash()`：返回 `int64` 哈希值（用于哈希容器/业务键；不保证跨进程稳定）。
- `(string)x` / `string(x)`：从数值、bool、字符等得到文本。
- `(char)s` / `char` 转换：取首字节；需要 Unicode 字符时用 `charAt(0)` 返回的 string。

## 场景与注意事项
- 文本统一用 `string`；UTF-8 字符数用 `size()`，不要用 `byteSize()` 判断显示长度。
- 需要按 UTF-8 字符遍历用 `foreach (string ch; ch in s)`；用 `foreach (char c; ...)` 每字只拿到首字节。
- 非法 UTF-8 字节按 1 个字计数，不抛异常。
- `toUpper`/`toLower` 只处理 ASCII；非 ASCII 大小写需要自己映射或库函数。
- 字符串方法不会修改原字符串（值语义），应把返回值重新赋给变量。
