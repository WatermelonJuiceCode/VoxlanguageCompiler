# 哈希与校验（hash.v）

`Code.hash` 提供三个常用的字符串摘要工具：CRC32 用于快速检查数据有没有被意外改动，MD5 用于生成经典的 128 位指纹，SHA-256 用于现代摘要场景。所有接口都是纯函数，传入 `string`，直接拿回数字或文本，不需要创建对象，也没有需要维护的内部状态。

```vox
using Code;
using Code.hash;
```

> 调用时使用 `hash.` 前缀，例如 `hash.md5("abc")`、`hash.crc32Hex("hello")`。

---

## 1. 最小示例

```vox
using Code;
using Code.hash;

string text = "hello";

Debug.log(hash.crc32(text));      // 907060870（十进制）
Debug.log(hash.crc32Hex(text));   // 3610a686
Debug.log(hash.md5(text));        // 5d41402abc4b2a76b9719d911017c592
```

同样的内容总是得到同样的结果；内容变一个字节，摘要通常就会完全不同。

---

## 2. 函数一览

| 函数 | 返回类型 | 说明 |
|---|---|---|
| `crc32(string s)` | `uint32` | 计算 CRC32 校验和，返回数值 |
| `crc32Hex(string s)` | `string` | 计算 CRC32，返回 8 位小写十六进制 |
| `md5(string s)` | `string` | 计算 MD5 摘要，返回 32 位小写十六进制 |
| `sha256(string s)` | `string` | 计算 SHA-256 摘要，返回 64 位小写十六进制 |

---

## 3. `hash.crc32`

```vox
uint32 sum = hash.crc32("abc");
Debug.log(sum);   // 891568578
```

- 采用常见的 IEEE CRC32（反射多项式 `0xEDB88320`，初值与结果都做异或）。
- 返回的是 `uint32`。直接打印是十进制，想对照常见工具的输出请用 `crc32Hex`。
- 第一次调用会建立 256 项查找表，之后的调用直接复用，速度很快。

---

## 4. `hash.crc32Hex`

```vox
Debug.log(hash.crc32Hex(""));      // 00000000
Debug.log(hash.crc32Hex("abc"));   // 352441c2
Debug.log(hash.crc32Hex("hello")); // 3610a686
```

- 固定 8 个字符，不足的高位补 `0`。
- 全部是小写字母，方便直接拼进文件名、日志或 URL。

---

## 5. `hash.md5`

```vox
Debug.log(hash.md5(""));
// d41d8cd98f00b204e9800998ecf8427e

Debug.log(hash.md5("abc"));
// 900150983cd24fb0d6963f7d28e17f72
```

- 固定 32 位小写十六进制，符合 RFC 1321 的常见表示。
- 内部按 64 字节分块处理，支持任意长度的字符串。
- 对同一个字符串，结果与 `md5sum`、在线 MD5 工具一致。

### 5.1 `hash.sha256`

```vox
Debug.log(hash.sha256(""));
// e3b0c44298fc1c149afbf4c8996fb92427ae41e4649b934ca495991b7852b855

Debug.log(hash.sha256("abc"));
// ba7816bf8f01cfea414140de5dae2223b00361a396177a9cb410ff61f20015ad
```

- 固定 64 位小写十六进制，标准 SHA-256（FIPS 180-4），大端输出。
- 按 64 字节分块处理，支持任意长度字符串（包括空串和跨块边界）。
- 结果与 `sha256sum` 及常见工具一致。

---

## 6. 常见测试向量

写测试或排查问题时可以直接对照：

| 输入 | `crc32Hex` | `md5` |
|---|---|---|
| `""` | `00000000` | `d41d8cd98f00b204e9800998ecf8427e` |
| `"abc"` | `352441c2` | `900150983cd24fb0d6963f7d28e17f72` |
| `"hello"` | `3610a686` | `5d41402abc4b2a76b9719d911017c592` |

---

## 7. 怎么选

| 需求 | 推荐 |
|---|---|
| 校验下载/传输有没有损坏 | `crc32Hex`，短、快、方便显示 |
| 兼容只接受 MD5 的旧系统 | `md5` |
| 现代完整性指纹、缓存键 | `sha256`（64 位十六进制） |
| 短的缓存键/去重指纹 | `crc32Hex` 或 `md5`；更看重长度就用 `crc32Hex` |
| 密码、签名、带密钥校验 | **都不要用**，请使用专门的密码学库（如 `Code.cryptolib` 或系统密码学接口） |

一个常见的文件校验写法：

```vox
using Code;
using Code.hash;

string expected = "3610a686";
File f = new File("./payload.bin");
string actual = hash.crc32Hex(f.readAll());

if (actual != expected) {
    Debug.error("checksum mismatch: ", actual);
}
```

## 8. 说明与限制

- **按字节计算**：字符串按 UTF-8 字节序列处理。中文、emoji 都可以正常算，但结果取决于实际字节内容，不是「字符数」。
- **CRC32 不是防篡改工具**：它擅长发现传输或存储中的随机错误，但构造碰撞非常容易，不要用来做安全校验。
- **MD5 已经不安全**：已知碰撞攻击成本很低，不要用于密码存储、数字签名或任何安全场景。本模块只适合兼容旧格式、做缓存键或快速指纹。
- **SHA-256 也不是口令哈希/HMAC**：本模块只提供普通摘要，没有加盐、迭代或带密钥计算，不要直接用于密码存储或消息认证。
- **没有流式接口**：所有摘要函数都要求一次性把完整字符串传进来。大文件请先用 `File.readAll()` 读入，内存占用约为文件大小。
- **没有 HMAC / 加盐 / 密钥**：需要这些能力时不要在本模块上拼装，应使用专门的密码学库。
- **大小写固定**：`crc32Hex`、`md5` 和 `sha256` 都输出小写；需要大写时自行 `toUpper()`。
