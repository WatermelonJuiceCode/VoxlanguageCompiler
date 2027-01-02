# hash — Example Code

`Code.hash` offers three string digest helpers: CRC32, MD5 and SHA-256. Every function is pure — pass a `string` and get a number or text back, with no objects to create. See the [hash API reference](hash.md) for full signatures and semantics.

## Import

```vox
using Code;
using Code.hash;
```

Call through the `hash.` prefix, e.g. `hash.md5("abc")` or `hash.crc32Hex("hello")`. Every snippet below includes its own import and can be copied on its own. The functions work on the UTF-8 byte sequence of the string.

## Minimal Runnable Example

```vox
using Code;
using Code.hash;

string text = "hello";

Debug.log(hash.crc32(text));      // 907060870 (decimal)
Debug.log(hash.crc32Hex(text));   // 3610a686
Debug.log(hash.md5(text));        // 5d41402abc4b2a76b9719d911017c592
```

## 1. CRC32 as a Number: `crc32`

```vox
using Code;
using Code.hash;

uint32 sum = hash.crc32("abc");
Debug.log(sum);                    // 891568578
Debug.log(hash.crc32(""));         // 0
Debug.log(hash.crc32("hello"));    // 907060870
```

`crc32` returns `uint32` and uses the common IEEE CRC32 variant (reflected polynomial `0xEDB88320`, with initial and final XOR). Printing it shows decimal; use `crc32Hex` when comparing against other tools. The 256-entry lookup table is built on first use and reused afterwards.

## 2. CRC32 as Hex: `crc32Hex`

```vox
using Code;
using Code.hash;

Debug.log(hash.crc32Hex(""));         // 00000000
Debug.log(hash.crc32Hex("abc"));      // 352441c2
Debug.log(hash.crc32Hex("hello"));    // 3610a686
```

The output is always 8 lowercase hex digits, zero-padded on the left, ready to drop into filenames, logs or URLs.

## 3. MD5: `md5`

```vox
using Code;
using Code.hash;

Debug.log(hash.md5(""));          // d41d8cd98f00b204e9800998ecf8427e
Debug.log(hash.md5("abc"));       // 900150983cd24fb0d6963f7d28e17f72
Debug.log(hash.md5("hello"));     // 5d41402abc4b2a76b9719d911017c592
```

`md5` returns 32 lowercase hex digits, matching the usual RFC 1321 representation. It processes the input in 64-byte blocks, so arbitrary string lengths work; results match `md5sum` and common MD5 tools.

## 4. Common Test Vectors

Useful when writing tests or debugging:

| Input | `crc32Hex` | `md5` |
|---|---|---|
| `""` | `00000000` | `d41d8cd98f00b204e9800998ecf8427e` |
| `"abc"` | `352441c2` | `900150983cd24fb0d6963f7d28e17f72` |
| `"hello"` | `3610a686` | `5d41402abc4b2a76b9719d911017c592` |

## 5. File Checksum Workflow

`hash` has no streaming API: read the text with `File.readAll()` and compute the digest in one go. This example only reads and writes its own `vox_hash_demo` directory.

```vox
using Code;
using Code.hash;

File dir = new File("vox_hash_demo");
dir.createDirs();
File f = new File("vox_hash_demo/message.txt");
f.write("hello");

string expected = "3610a686";
string actual = hash.crc32Hex(f.readAll());
if (actual != expected) {
    Debug.error("checksum mismatch:", actual);
} else {
    Debug.log("checksum ok:", actual);
}

string expectedMd5 = "5d41402abc4b2a76b9719d911017c592";
if (hash.md5(f.readAll()) != expectedMd5) {
    Debug.error("md5 mismatch");
} else {
    Debug.log("md5 ok");
}

dir.remove();
```

Large files are loaded into memory in one piece; memory use is roughly the file size, so check that you have enough memory for very large files.

## SHA-256 Example

```vox
using Code;
using Code.hash;

Debug.log(hash.sha256("abc")); // ba7816bf8f01cfea414140de5dae2223b00361a396177a9cb410ff61f20015ad
```

## Summary

**Typical workflow**: to check for accidental corruption during transfer or storage, use `crc32Hex` to get a short hex digest and compare it with the expected value; for a modern digest use `sha256`; when you must interoperate with a legacy system that only accepts MD5, use `md5`; to include a file's content, read it with `File.readAll()` and then call a hash function.

**Choosing the right call**:

| Need | Recommendation |
|---|---|
| Detect corruption in downloads or transfers | `crc32Hex`: short, fast, easy to display and put in filenames |
| Interoperate with a legacy MD5-only system | `md5` |
| Cache keys or deduplication fingerprints | Either; use `crc32Hex` when shorter is better |
| Numerical CRC32 | `crc32` (`uint32`) |
| Passwords, signatures, tamper detection | **Neither** — use a dedicated cryptography library |

**Notes and platform limitations**:

1. **Byte-oriented**: strings are hashed as their UTF-8 byte sequence. Non-ASCII text works fine, but the result depends on the actual bytes, not the character count.
2. **CRC32 is not tamper-proof**: it catches accidental corruption, but collisions are trivial to construct. Do not use it for security checks.
3. **MD5 is broken for security**: never use it for password storage, signatures or anything security-related. It is fine only for legacy formats, cache keys and quick fingerprints.
4. **No streaming API**: all digest helpers need the entire string at once. Read large files with `File.readAll()` first, and mind memory use.
5. **No HMAC, salt or key**: use a dedicated cryptography library when you need those; do not build them on top of `hash`.
6. **Fixed lowercase output**: `crc32Hex`, `md5` and `sha256` output lowercase; call `toUpper()` yourself if you need uppercase.
7. **The digest depends only on the bytes**: the same text in different encodings (for example UTF-8 vs UTF-16 bytes) produces different digests.
