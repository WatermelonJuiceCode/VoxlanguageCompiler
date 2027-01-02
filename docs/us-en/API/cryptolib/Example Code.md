# cryptolib — Example Code

`Code.cryptolib` is a small XXTEA symmetric-encryption wrapper for byte data: `Crypt.encrypt` encrypts and `Crypt.decrypt` decrypts with the same key. It is meant for adding a layer of protection to packaged resources (configs, images, ZIP archives), and it does not provide hashing, signing, key derivation or authentication. See the [cryptolib API reference](cryptolib.md) for full signatures and semantics.

## Import

```vox
using Code;
using Code.cryptolib;
```

Both methods are `static`; call them directly as `cryptolib.Crypt.encrypt(...)` / `cryptolib.Crypt.decrypt(...)` without creating an instance. Every snippet below includes its own import and can be copied on its own. The keys here are demo text only; in real projects use a random key you manage yourself.

## Minimal Runnable Example

```vox
using Code;
using Code.cryptolib;

string key = "vox-demo-key";                     // only the first 16 bytes take part
List<byte> plain = [104, 101, 108, 108, 111];    // "hello"
List<byte> cipher = cryptolib.Crypt.encrypt(plain, key);
List<byte> back = cryptolib.Crypt.decrypt(cipher, key);

bool same = back.size() == plain.size();
foreach (int i; i in range(plain.size())) {
    if (back[i] != plain[i]) { same = false; }
}

Debug.log("plain bytes:", string(plain.size()));
Debug.log("cipher bytes:", string(cipher.size()));
Debug.log("roundtrip:", string(same));
```

## 1. `Crypt.encrypt` / `Crypt.decrypt`

| Method | Parameters | Returns |
|---|---|---|
| `Crypt.encrypt(List<byte> data, string key)` | plaintext bytes, key text | `List<byte>` of ciphertext |
| `Crypt.decrypt(List<byte> data, string key)` | ciphertext bytes from `encrypt`, the same key | `List<byte>` of plaintext |

```vox
using Code;
using Code.cryptolib;

string key = "vox-demo-key";
List<byte> plain = [86, 111, 120];              // "Vox"

List<byte> cipher = cryptolib.Crypt.encrypt(plain, key);
List<byte> back = cryptolib.Crypt.decrypt(cipher, key);

Debug.log("plain length:", string(plain.size()));
Debug.log("cipher length:", string(cipher.size()));     // 4 + ceil(3 / 4) * 4 = 8
Debug.log("decrypted length:", string(back.size()));
```

The ciphertext returned by `encrypt` is longer than the plaintext, so do not treat it as equal-length data. `decrypt` reads back the original length and truncates the padding, so a round trip returns exactly the original byte count.

### 1.1 Empty Input and Corrupted Ciphertext

```vox
using Code;
using Code.cryptolib;

string key = "vox-demo-key";

// Empty plaintext returns an empty list directly
List<byte> empty = [];
List<byte> emptyCipher = cryptolib.Crypt.encrypt(empty, key);
Debug.log("empty cipher length:", string(emptyCipher.size()));   // 0
List<byte> emptyPlain = cryptolib.Crypt.decrypt(emptyCipher, key);
Debug.log("empty plain length:", string(emptyPlain.size()));     // 0

// Ciphertext shorter than 4 bytes, not a multiple of 4, or with a damaged length field: decrypt returns an empty list, no exception
List<byte> broken = [1, 2, 3];
List<byte> decoded = cryptolib.Crypt.decrypt(broken, key);
Debug.log("broken cipher length:", string(broken.size()));
Debug.log("decoded length:", string(decoded.size()));            // 0
```

A wrong key may also return an empty list or meaningless bytes. Do not treat "it returned something" as a key check; use an integrity check (such as a separately stored hash) to confirm.

## 2. Ciphertext Length

The format is a 4-byte original length (little-endian) followed by the plaintext / padding aligned to 4 bytes, all encrypted with XXTEA over `1 + ceil(n / 4)` 32-bit blocks. For non-empty plaintext the ciphertext length is `4 + ceil(n / 4) * 4`:

```vox
using Code;
using Code.cryptolib;

string key = "vox-demo-key";

List<byte> one = [65];
List<byte> four = [65, 66, 67, 68];
List<byte> five = [65, 66, 67, 68, 69];
List<byte> sixteen = [1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11, 12, 13, 14, 15, 16];

List<byte> c1 = cryptolib.Crypt.encrypt(one, key);
List<byte> c4 = cryptolib.Crypt.encrypt(four, key);
List<byte> c5 = cryptolib.Crypt.encrypt(five, key);
List<byte> c16 = cryptolib.Crypt.encrypt(sixteen, key);

Debug.log("n=1 ->", string(c1.size()));       // 8
Debug.log("n=4 ->", string(c4.size()));       // 8
Debug.log("n=5 ->", string(c5.size()));       // 12
Debug.log("n=16 ->", string(c16.size()));     // 20
```

| Plaintext length n | Ciphertext length |
|---|---|
| 0 | 0 |
| 1 | 8 |
| 4 | 8 |
| 5 | 12 |
| 16 | 20 |

Decryption reads those 4 original-length bytes back and truncates, so a round trip returns byte-for-byte the original data with no padding left over.

## 3. Key Handling

The key is a plain string and **only its first 16 bytes take part in the algorithm**. Shorter keys are zero-padded; longer keys are ignored beyond byte 16. Non-ASCII keys are allowed, but length is measured in bytes.

```vox
using Code;
using Code.cryptolib;

List<byte> plain = [1, 2, 3, 4, 5];
string key16 = "0123456789abcdef";
string longer = "0123456789abcdef-this-part-is-ignored";

List<byte> a = cryptolib.Crypt.encrypt(plain, key16);
List<byte> b = cryptolib.Crypt.encrypt(plain, longer);

bool equal = a.size() == b.size();
foreach (int i; i in range(a.size())) {
    if (a[i] != b[i]) { equal = false; }
}
Debug.log("same ciphertext:", string(equal));     // true: only the first 16 bytes are used

List<byte> back = cryptolib.Crypt.decrypt(b, key16);
Debug.log("decrypted bytes:", string(back.size()));
```

The empty string is a valid key and acts like an all-zero key: it works, but offers almost no protection. Use separate keys per purpose (assets, saves) so one leak does not compromise everything.

## 4. Binary File Storage

Ciphertext is raw binary, so read and write it with `File.writeBytes()` / `File.readBytes()`. Do not pass it through `readAll()` as text, or the bytes may be corrupted.

```vox
using Code;
using Code.cryptolib;

string key = "vox-demo-key";
List<byte> plain = [1, 2, 3, 4, 5];
List<byte> cipher = cryptolib.Crypt.encrypt(plain, key);

File dir = new File("vox_cryptolib_demo");
dir.createDirs();
File pak = new File("vox_cryptolib_demo/data.bin");
pak.writeBytes(cipher);                       // binary write; do not use write()
List<byte> loaded = pak.readBytes();
List<byte> back = cryptolib.Crypt.decrypt(loaded, key);
Debug.log("loaded bytes:", string(loaded.size()));
Debug.log("decrypted bytes:", string(back.size()));

dir.remove();                                 // only remove the directory this example created
```

## 5. Combined Example: Encrypting a ZIP Resource Pack

ZIP handles packaging and compression, `cryptolib` handles encryption, and `ziplib` opens the result straight from memory. This needs `using Code.ziplib;`; the snippet only writes text in memory and depends on no extra image files.

```vox
using Code;
using Code.cryptolib;
using Code.ziplib;

string key = "vox-demo-key";
File dir = new File("vox_cryptolib_zip_demo");
dir.createDirs();

// Build the ZIP first (write mode finishes when the with block ends)
File zipFile = new File("vox_cryptolib_zip_demo/assets.zip");
ziplib.Zip writer = new ziplib.Zip(zipFile, "w");
with (writer) {
    writer.writeText("config.ini", "[main]\nlevel=1");
}

// Read the ZIP bytes, encrypt them and store a .pak
List<byte> pakData = cryptolib.Crypt.encrypt(zipFile.readBytes(), key);
File pak = new File("vox_cryptolib_zip_demo/assets.pak");
pak.writeBytes(pakData);

// Runtime: decrypt and open the ZIP in memory, with no temporary file
List<byte> rawZip = cryptolib.Crypt.decrypt(pak.readBytes(), key);
ziplib.Zip assets = new ziplib.Zip(rawZip);
with (assets) {
    Debug.log(assets.readText("config.ini"));
}

dir.remove();
```

## Summary

**Typical workflow**: turn the data into `List<byte>` → `cryptolib.Crypt.encrypt(plain, key)` → write the ciphertext with `File.writeBytes()` or into a ZIP → at runtime `File.readBytes()` → `cryptolib.Crypt.decrypt(data, key)` → check that the returned byte count and content are what you expect (verify a separately stored hash if you need tamper detection). Supply keys through external config or a server; do not hard-code one key shared across shipped products.

**Choosing the right call**:

- Encrypt with `Crypt.encrypt(List<byte> data, string key)`, decrypt with `Crypt.decrypt(List<byte> data, string key)`. Both are static and must use the same key.
- Empty plaintext makes `encrypt` return an empty list; corrupted or non-4-byte-multiple ciphertext makes `decrypt` return an empty list.
- To compress a resource pack and read it from **memory**, combine with `Code.ziplib` (as in the example above).

**Notes and platform limitations**:

1. **No integrity check / authentication**: XXTEA provides confidentiality, not tamper detection. Store a hash separately (e.g. with `Code.hash`) if you need verification, or use authenticated encryption.
2. **Ciphertext is binary**: use `writeBytes` / `readBytes`; never treat it as text.
3. **Deterministic encryption**: there is no IV or nonce, so the same plaintext with the same key always produces the same ciphertext. That is fine for asset protection but leaks whether two files are identical.
4. **Only the first 16 key bytes matter**: longer parts are ignored; short keys are zero-padded; the empty string is an all-zero key with almost no protection.
5. **You own key management**: a key compiled into the binary only raises the reverse-engineering bar. Truly sensitive data belongs behind an OS key store or a server-issued key.
6. **XXTEA is a lightweight algorithm**: fine for asset protection and raising the bar for casual modification, but it is not a modern cryptographic standard. Use a mature AEAD library when strong security is required.
7. **Decryption failure is silent**: it returns an empty list or garbage without throwing; the caller must check the result length and content.
8. **Non-ASCII keys count in bytes**: a Chinese character usually takes 3 bytes, so 16 bytes fill up quickly.
