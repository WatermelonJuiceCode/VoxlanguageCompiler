# Cryptography (cryptolib/_init_.v)

`Code.cryptolib` is a small XXTEA wrapper for symmetric encryption of byte data: one static method to encrypt, one to decrypt. It is meant for adding a layer of protection to packaged resources such as configs, images and ZIP archives. It is not a general cryptography library — there is no hashing, signing, key derivation or authentication.

```vox
using Code;
using Code.cryptolib;
```

## 1. Minimal Example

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

| Method | Parameters | Returns | Description |
|---|---|---|---|
| `Crypt.encrypt(List<byte> data, string key)` | plaintext, key | `List<byte>` | Encrypts with XXTEA |
| `Crypt.decrypt(List<byte> data, string key)` | ciphertext, key | `List<byte>` | Decrypts with the same key |

Both methods are `static`; call them as `cryptolib.Crypt.xxx(...)` without creating an instance.

```vox
List<byte> c = cryptolib.Crypt.encrypt(bytes, "key");
List<byte> p = cryptolib.Crypt.decrypt(c, "key");
```

### 2.1 `encrypt`

| Parameter | Type | Description |
|---|---|---|
| `data` | `List<byte>` | Plain bytes; an empty list is returned unchanged |
| `key` | `string` | Key text; only the first 16 bytes are used |

The result is longer than the input (see the format below), so do not treat the ciphertext as equal-length data.

### 2.2 `decrypt`

| Parameter | Type | Description |
|---|---|---|
| `data` | `List<byte>` | Ciphertext produced by `encrypt` |
| `key` | `string` | The same key used for encryption |

Returns the plain bytes. If the input is empty, shorter than 4 bytes, not a multiple of 4 bytes, or has an obviously corrupted length field, `decrypt` returns an **empty list** instead of throwing. A wrong key may also produce an empty list or meaningless bytes — do not use "it returned something" as a key check.

## 3. Ciphertext Format

The output of `encrypt` is a binary block with this layout (an implementation detail, useful to know):

| Part | Length | Content |
|---|---|---|
| Original length | 4 bytes | Plaintext size (little-endian) |
| Padded plaintext | `ceil(n / 4) * 4` bytes | Plaintext plus zero padding to a 4-byte boundary |
| Encrypted data | same as above | XXTEA over `1 + ceil(n / 4)` 32-bit blocks |

For non-empty input the ciphertext length is `4 + ceil(n / 4) * 4`:

| Plaintext length n | Ciphertext length |
|---|---|
| 0 | 0 |
| 1 | 8 |
| 4 | 8 |
| 5 | 12 |
| 16 | 20 |

`decrypt` reads the original length back and truncates the result, so a round trip returns exactly the original bytes with no padding left over.

## 4. Typical Flow: Encrypting a Resource Pack

Packaging stage:

```vox
using Code;
using Code.cryptolib;
using Code.ziplib;

// Build the ZIP first; write mode flushes on close
File zipFile = new File("assets.zip");
ziplib.Zip writer = new ziplib.Zip(zipFile, "w");
with (writer) {
    writer.writeText("config.ini", "[main]\nlevel=1");
    writer.addFile(new File("logo.png"), "images/logo.png");
}

// Read the ZIP bytes, encrypt them and store a .pak file
List<byte> pakData = cryptolib.Crypt.encrypt(zipFile.readBytes(), "GameKey-2026");
File pak = new File("Game.pak");
pak.writeBytes(pakData);
```

Runtime stage:

```vox
using Code;
using Code.cryptolib;
using Code.ziplib;

File pak = new File("Game.pak");
List<byte> rawZip = cryptolib.Crypt.decrypt(pak.readBytes(), "GameKey-2026");

// The decrypted ZIP stays in memory; no temporary file is written
ziplib.Zip assets = new ziplib.Zip(rawZip);
with (assets) {
    Debug.log(assets.readText("config.ini"));
}
```

ZIP handles packaging and compression, `cryptolib` handles encryption, and `ziplib` opens the result straight from memory — only the `.pak` file touches the disk.

## 5. Key Handling

- The key is a plain string, and **only its first 16 bytes** take part in the algorithm. Shorter keys are zero-padded; longer keys are ignored.
- Therefore `"key"` and `"key"` followed by 13 NUL bytes are equivalent, and a 20-byte key gets no extra strength from the last 4 bytes.
- The empty string is valid and acts as an all-zero key: it works, but offers almost no protection.
- Non-ASCII characters are allowed, but the limit is measured in bytes — a Chinese character usually takes 3 bytes, so 16 bytes fills up quickly.
- Prefer a random key of about 16 bytes, and avoid hard-coding the same key across multiple shipped products.

## 6. Pitfalls

1. **No integrity check** — XXTEA provides confidentiality, not tamper detection. Modified ciphertext can decrypt to garbage; store a hash separately if you need verification, or use an authenticated encryption scheme.
2. **Ciphertext is binary** — use `File.writeBytes()` / `File.readBytes()`, not `readAll()`, or the bytes may be corrupted.
3. **Deterministic encryption** — there is no IV or nonce, so the same plaintext and key always produce the same ciphertext. Good for resource protection, but it leaks whether two files are identical.
4. **You own key management** — a key compiled into the binary only raises the reverse-engineering bar. Truly sensitive data should use an OS key store or a per-session key from a server.
5. **XXTEA is a lightweight algorithm** — fine for asset protection and casual tampering, not a modern cryptographic standard. Use a mature AEAD library when strong security is required.
6. **Failure is silent** — decryption errors return an empty list or garbage rather than throwing; check the result length yourself.
7. **Split keys by purpose** — use separate keys for assets and save files so one leak does not compromise everything.
