# 编码转换（encoding.v）

`Code.encoding` 负责在字节和文本之间来回转换：Base64（标准与 URL 安全两种字母表）、Base32、十六进制，以及 URL 百分号编码。所有函数都是 `string` 进、`string` 出的小工具，适合处理 token、查询串、文件名、二进制数据的文本化等场景。

```vox
using Code;
using Code.encoding;
```

> 调用时使用 `encoding.` 前缀，例如 `encoding.base64Encode("abc")`。

---

## 1. 最小示例

```vox
using Code;
using Code.encoding;

string original = "Hello, 世界";

string b64 = encoding.base64Encode(original);
Debug.log(b64);                            // SGVsbG8sIOS4lueVjA==
Debug.log(encoding.base64Decode(b64));     // Hello, 世界

string hex = encoding.hexEncode(original);
Debug.log(hex);                            // 48656c6c6f2c20e4b896e7958c
Debug.log(encoding.hexDecode(hex));        // Hello, 世界

string url = encoding.urlEncode("name=张三&city=北京");
Debug.log(url);                            // name%3D%E5%BC%A0%E4%B8%89%26city%3D%E5%8C%97%E4%BA%AC
Debug.log(encoding.urlDecode(url));        // name=张三&city=北京
```

---

## 2. Base64

| 函数 | 返回 | 说明 |
|---|---|---|
| `base64Encode(string s)` | `string` | 标准字母表（`+` `/`），带 `=` / `==` 补位 |
| `base64Decode(string s)` | `string` | 解码标准 Base64，忽略空白和 `=` |
| `base64UrlEncode(string s)` | `string` | URL 安全字母表（`-` `_`），**不带补位** |
| `base64UrlDecode(string s)` | `string` | 解码 URL 安全 Base64 |

### 2.1 标准 Base64

```vox
string b64 = encoding.base64Encode("abc");   // YWJj
string raw = encoding.base64Decode(b64);     // abc
```

- 每 3 个字节编成 4 个字符；不足 3 字节时用 `=` 补齐。
- 解码时忽略 `=`、空格、换行、`\r` 和制表符，方便处理折行的 Base64 文本。
- 出现字母表之外的字符会抛出 `ValueException`。

### 2.2 URL 安全 Base64

```vox
string token = encoding.base64UrlEncode("a+b/c?");
Debug.log(token);                              // YStiL2M_
Debug.log(encoding.base64UrlDecode(token));    // a+b/c?
```

- 用 `-` 代替 `+`、用 `_` 代替 `/`，可以直接放进 URL 或文件名。
- 默认不补位，所以长度不一定是 4 的倍数；解码器能正确处理。
- 标准解码器不接受 `-` / `_`，URL 安全解码器也不接受 `+` / `/`，两边要配对使用。

---

## 3. Base32

| 函数 | 返回 | 说明 |
|---|---|---|
| `base32Encode(string s)` | `string` | RFC 4648 标准 Base32 字母表（`A-Z` + `2-7`），用 `=` 补位到 8 的倍数 |
| `base32Decode(string s)` | `string` | 解码 Base32；忽略空白和 `=`，也接受小写字母和未补位输入 |

```vox
string b32 = encoding.base32Encode("foobar");       // MZXW6YTBOI======
Debug.log(encoding.base32Decode(b32));              // foobar
Debug.log(encoding.base32Encode("f"));              // MY======
```

- 每 5 个字节编成 8 个字符；不足 5 字节时按 RFC 4648 补 `=` 到 8 的倍数。
- 解码会校验字母表、长度（剩余字符模 8 不能是 1、3、6）和未使用的填充位；非法输入抛 `ValueException`。
- 支持 UTF-8 文本和任意二进制字节。

## 4. 十六进制

| 函数 | 返回 | 说明 |
|---|---|---|
| `hexEncode(string s)` | `string` | 每个字节两位**小写**十六进制 |
| `hexEncodeUpper(string s)` | `string` | 每个字节两位**大写**十六进制 |
| `hexDecode(string s)` | `string` | 把十六进制文本还原成字节，大小写均可 |

```vox
Debug.log(encoding.hexEncode("Vox"));        // 566f78
Debug.log(encoding.hexEncodeUpper("Vox"));   // 566F78
Debug.log(encoding.hexDecode("48656c6c6f")); // Hello
```

- 输出长度固定是输入字节数的两倍。
- `hexDecode` 对大小写不敏感，但要求位数为偶数；奇数位会抛出 `ValueException`，并提示 `Odd length hex string`。
- 出现 `0-9` / `a-f` / `A-F` 之外的字符同样抛出 `ValueException`。

---

## 5. URL 编码

| 函数 | 返回 | 说明 |
|---|---|---|
| `urlEncode(string s)` | `string` | 表单风格：空格变 `+`，其它保留字符变 `%XX` |
| `urlEncodePath(string s)` | `string` | 路径风格：空格变 `%20`，`/` 原样保留 |
| `urlDecode(string s)` | `string` | 把 `+` 还原成空格，并解码 `%XX` |

### 5.1 查询参数 / 表单值

```vox
string q = encoding.urlEncode("hello world&x=1");
Debug.log(q);   // hello+world%26x%3D1
```

- 只保留非保留字符：`A-Z`、`a-z`、`0-9`、`-`、`_`、`.`、`~`。
- 空格编码为 `+`，其余按 UTF-8 字节写成 `%XX`，十六进制字母大写。

### 5.2 URL 路径

```vox
string p = encoding.urlEncodePath("/files/我的 文档.txt");
Debug.log(p);   // /files/%E6%88%91%E7%9A%84%20%E6%96%87%E6%A1%A3.txt
```

- 与 `urlEncode` 的区别只有两点：空格使用 `%20`，并且 `/` 不编码。
- 适合对已经拼好的路径逐段处理，但不会处理 `..`、`//` 等路径语义。

### 5.3 解码

```vox
Debug.log(encoding.urlDecode("hello+world"));      // hello world
Debug.log(encoding.urlDecode("a%26b%3Dc"));        // a&b=c
```

- 每个 `+` 都会变成空格，所以它适合表单/查询串，**不适合**解码路径中包含字面 `+` 的内容。
- `%XX` 中只要有一个字符不是合法十六进制，就抛出 `ValueException`。

---

## 6. 模块常量

| 常量 | 内容 |
|---|---|
| `BASE64_CHARS` | 标准 Base64 字母表 |
| `BASE64_URL_CHARS` | URL 安全 Base64 字母表 |
| `BASE32_CHARS` | RFC 4648 Base32 字母表 `ABCDEFGHIJKLMNOPQRSTUVWXYZ234567` |
| `HEX_LOWER` | `0123456789abcdef` |
| `HEX_UPPER` | `0123456789ABCDEF` |

一般不需要直接使用；如果要做自定义变体，可以拿它们作为字母表参考。

---

## 7. 说明与限制

- **按字节工作，不按 Unicode 字符**：中文、emoji 都会先按 UTF-8 拆成字节再编码。往返能还原原文，但编码后的长度和「字符数」无关。
- **不是加密**：Base64、十六进制和 URL 编码都只是表示形式转换，没有任何保密性。
- **解码会抛异常**：Base64/Base32 非法字符或长度、Base32 非法填充位、十六进制奇数位或非法字符、URL 的非法或不完整 `%XX`（如 `%4`、`%`），都会抛出 `ValueException`，需要时用 `try` / `catch` 包住。
- **URL 编码区分用途**：拼查询串用 `urlEncode`，拼路径用 `urlEncodePath`；两者生成的空格形式不同，别混用。
- **Base64 补位不统一**：标准编码带补位，URL 安全编码不带；解码器都能接受，但对外传递时要注意对方的要求。
