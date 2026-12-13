# UTF-8 字符串

2.3.0 起，`string` 的“长度 / 下标 / 切片”按 UTF-8 的**字**（码点）计算，而不是字节。

```vox
using Code;

Debug.log("你好".size());        // 2
Debug.log("hello".size());       // 5
Debug.log("你好"[0]);            // 你
Debug.log("你好".substr(1));     // 好
Debug.log("你好世界".indexOf("世界"));  // 2
```

---

## 按“字”工作的接口

| 接口 | 说明 |
|------|------|
| `size()` | 字数（码点数） |
| `s[i]` | 第 i 个字，返回单字符的 `string` |
| `substr(start, len)` / `substr(start)` | 按字切片 |
| `indexOf(p)` / `lastIndexOf(p)` / `find(p)` | 返回**字**下标（找不到返回 -1） |
| `insert(pos, s)` / `erase(start, len)` | 按字插入 / 删除 |
| `charAt(i)` | 第 i 个字（等价 `s[i]`） |
| `charCount()` | 同 `size()` |
| `codeAt(i)` | 第 i 个字的 Unicode 码点 |
| `slice(start, end, step)` / `reverse()` | 按字 |
| `foreach (string ch; ch in s)` | 逐字迭代 |

```vox
string s = "你好abc";
foreach (string ch; ch in s) {
    Debug.log(ch);            // 你 / 好 / a / b / c
}
Debug.log(s.slice(1, 3));     // 好a
Debug.log(s.reverse());       // cba好你
```

---

## 按“字节”工作的接口

编码、哈希、压缩、二进制协议这类操作仍然需要原始字节，使用下面三个接口：

| 接口 | 说明 |
|------|------|
| `byteSize()` | 字节数 |
| `byteAt(i)` | 第 i 个字节，返回 `0..255`；越界返回 `-1` |
| `byteSubstr(start, len)` / `byteSubstr(start)` | 按字节切片 |

```vox
Debug.log("你好".byteSize());   // 6
Debug.log("你好".byteAt(0));    // 228（0xE4）
```

---

## 注意事项

- `char` 是单字节类型。`foreach (char c; c in s)` 遇到中文只会拿到每个字的首字节；
  遍历文本请用 `foreach (string ch; ch in s)`。
- `raw()` 以及与 C++ 的互操作仍然按字节；`String` 内部就是 UTF-8 字节序列。
- 非法 UTF-8 字节按 1 个字处理，不会抛异常。
- 标准库（`encoding`、`hash`、`re`、`json`、`toml`、`xml`、`yaml`、`ini`、`csv`、
  `log`、`argparse`、`urllib`）已同步改为按字节处理内部扫描，中文内容不会被破坏。

---

## 兼容性

2.3.0 之前 `"你好".size()` 返回 `6`；升级后返回 `2`。

如果旧代码确实需要字节长度（例如自己实现编码器），把 `.size()` 换成 `.byteSize()`、
`s[i]` 换成 `s.byteAt(i)`、`substr` 换成 `byteSubstr` 即可。
