# char

单字节字符类型（底层为 C++ `char`；文本中的 Unicode 字符请用 `string`）。

## API / 运算符
- 字面量、比较 `==` / `!=` / `<` / `<=` / `>` / `>=`、赋值。
- 可与 `int` 进行显式转换：`(int)c` 得到字节值；`(char)n` 生成字符；`string(c)` 得到单字符字符串。
- 没有实例方法。

## 使用场景
- 单字节 ASCII 字符处理、需要逐字节序列的底层 API。
- UTF-8 文本请统一用 `string` 和 `string.charAt(i)` / `foreach (string ch; ...)`；`char` 只取一个字节，不能表示中文等完整字符。

## 注意事项
- `char` 是否有符号由平台 C++ 编译器决定；按数值比较时显式转 `(int)` 或改用 `uint8` / `byte`。
- `string[i]` / `charAt(i)` 返回的是单字符 `string`，不是 `char`，以便正确处理 UTF-8。
