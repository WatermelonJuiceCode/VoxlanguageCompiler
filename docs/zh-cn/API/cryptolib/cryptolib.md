# 加密工具（cryptolib/_init_.v）

`Code.cryptolib` 提供一个很小的 XXTEA 对称加密封装，专门处理字节数据：加密、解密各一个静态方法，适合给打包后的资源（配置、图片、ZIP 包）再加一层保护。它是 native 实现，速度不慢，但只做“保密”这一件事——没有哈希、签名、密钥派生或认证功能。

```vox
using Code;
using Code.cryptolib;
```

## 1. 最小示例

```vox
using Code;
using Code.cryptolib;

string key = "my-secret-key";
List<byte> plain = [104, 101, 108, 108, 111];   // "hello"

List<byte> cipher = cryptolib.Crypt.encrypt(plain, key);
Debug.log("cipher size:", string(cipher.size()));

File pak = new File("data.bin");
pak.writeBytes(cipher);

List<byte> loaded = pak.readBytes();
List<byte> back = cryptolib.Crypt.decrypt(loaded, key);
Debug.log("roundtrip ok:", string(back.size() == plain.size()));
```

## 2. `cryptolib.Crypt`

| 方法 | 参数 | 返回 | 说明 |
|---|---|---|---|
| `Crypt.encrypt(List<byte> data, string key)` | 明文字节、密钥 | `List<byte>` | 用 XXTEA 加密 |
| `Crypt.decrypt(List<byte> data, string key)` | 密文字节、密钥 | `List<byte>` | 用同一密钥解密 |

两个方法都是 `static`，直接用 `cryptolib.Crypt.xxx(...)` 调用，不需要创建实例。

```vox
List<byte> c = cryptolib.Crypt.encrypt(bytes, "key");
List<byte> p = cryptolib.Crypt.decrypt(c, "key");
```

### 2.1 `encrypt`

| 参数 | 类型 | 说明 |
|---|---|---|
| `data` | `List<byte>` | 要加密的明文；空列表直接返回空列表 |
| `key` | `string` | 密钥文本，最多使用前 16 字节 |

返回加密后的字节列表。长度会比明文长（见下一节的密文结构），所以不要把返回值当成和原文等长的数据。

### 2.2 `decrypt`

| 参数 | 类型 | 说明 |
|---|---|---|
| `data` | `List<byte>` | 由 `encrypt` 产生的密文 |
| `key` | `string` | 加密时使用的同一密钥 |

返回明文字节。密文为空、不足 4 字节、长度不是 4 的倍数，或长度字段明显损坏时，返回**空列表**，不会抛异常。密钥错误时也可能返回空列表，或解出一段无意义的字节——不能靠“是否返回空”判断密钥对不对。

## 3. 密文结构

`encrypt` 的输出是一个二进制块，结构如下（实现细节，了解即可）：

| 部分 | 长度 | 内容 |
|---|---|---|
| 原始长度 | 4 字节 | 明文字节数（小端） |
| 填充后的明文 | `ceil(n / 4) * 4` 字节 | 明文 + 0 填充到 4 字节对齐 |
| 加密数据 | 与上一行相同 | 对 `1 + ceil(n / 4)` 个 32 位块做 XXTEA |

因此非空明文的密文长度为 `4 + ceil(n / 4) * 4`：

| 明文长度 n | 密文长度 |
|---|---|
| 0 | 0 |
| 1 | 8 |
| 4 | 8 |
| 5 | 12 |
| 16 | 20 |

解密时会读回这 4 字节原始长度并截断，所以往返后能得到与原文完全一致的字节，不会残留填充。

## 4. 典型流程：加密资源包

打包阶段：

```vox
using Code;
using Code.cryptolib;
using Code.ziplib;

// 先把资源压成 ZIP（写入模式关闭时才落盘）
File zipFile = new File("assets.zip");
ziplib.Zip writer = new ziplib.Zip(zipFile, "w");
with (writer) {
    writer.writeText("config.ini", "[main]\nlevel=1");
    writer.addFile(new File("logo.png"), "images/logo.png");
}

// 读取 ZIP 字节，加密后写成 .pak
List<byte> pakData = cryptolib.Crypt.encrypt(zipFile.readBytes(), "GameKey-2026");
File pak = new File("Game.pak");
pak.writeBytes(pakData);
```

运行阶段：

```vox
using Code;
using Code.cryptolib;
using Code.ziplib;

File pak = new File("Game.pak");
List<byte> rawZip = cryptolib.Crypt.decrypt(pak.readBytes(), "GameKey-2026");

// 解密后的 ZIP 留在内存里，不产生临时文件
ziplib.Zip assets = new ziplib.Zip(rawZip);
with (assets) {
    Debug.log(assets.readText("config.ini"));
}
```

这条链路很实用：ZIP 负责打包和压缩，`cryptolib` 负责加密，`ziplib` 再从内存直接打开，磁盘上只有 `.pak` 一个文件。

## 5. 密钥处理

- 密钥是普通字符串，**只有前 16 个字节参与运算**；不足 16 字节的部分按 0 补齐，超出的部分完全忽略。
- 因此 `"key"` 与 `"key" + 13 个 \0` 等价；把密钥写成 `"0123456789abcdef-extra"` 时，`-extra` 不会增加任何强度。
- 空字符串是合法的，等价于全零密钥；能跑，但几乎没有保护作用。
- 密钥里可以放非 ASCII 字符，但长度按字节算，一个中文字符通常占 3 字节，容易提前占满 16 字节。
- 建议固定使用 16 字节左右的随机密钥，并避免把同一密钥硬编码在多个发布产品里。

## 6. 注意事项

1. **没有完整性校验**：XXTEA 只负责保密，不负责防篡改。密文被改动后可能解出乱码；需要校验时请另存哈希值，或改用带认证的加密方案。
2. **密文是二进制**：用 `File.writeBytes()` / `File.readBytes()` 读写，不要用 `readAll()` 当文本处理，否则可能破坏字节。
3. **确定性加密**：没有 IV 或随机数，相同明文配相同密钥总是得到相同密文。这适合资源保护，但不适合隐藏“两个文件内容相同”这类信息。
4. **密钥管理靠你自己**：密钥写死在程序里只能提高逆向门槛，无法阻止有决心的攻击者；真正敏感的数据应使用系统密钥库或服务端下发的一次性密钥。
5. **XXTEA 是轻量算法**：适合资源保护、防小白修改，不适合当作现代密码学方案。需要强安全保证时请使用成熟的 AEAD 库。
6. **解密失败不报错**：返回空列表或乱码，不会抛异常；调用方应自己检查结果长度是否符合预期。
7. **建议按用途拆分密钥**：资源密钥、存档密钥分开，避免一处泄露影响全部数据。
