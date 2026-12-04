# Hashing & Checksums (hash.v)

`Code.hash` offers two string digest helpers: CRC32 for quick integrity checks and MD5 for the classic 128-bit fingerprint. Everything is a pure function — pass a `string`, get a number or some text back. There are no objects to create and no state to maintain.

```vox
using Code;
using Code.hash;
```

> Call through the `hash.` prefix, e.g. `hash.md5("abc")` or `hash.crc32Hex("hello")`.

---

## 1. Minimal Example

```vox
using Code;
using Code.hash;

string text = "hello";

Debug.log(hash.crc32(text));      // 907060870 (decimal)
Debug.log(hash.crc32Hex(text));   // 3610a686
Debug.log(hash.md5(text));        // 5d41402abc4b2a76b9719d911017c592
```

The same input always produces the same digest; change one byte and the result normally changes completely.

---

## 2. API Overview

| Function | Returns | Description |
|---|---|---|
| `crc32(string s)` | `uint32` | Compute the CRC32 checksum as a number |
| `crc32Hex(string s)` | `string` | Compute CRC32 as 8 lowercase hex digits |
| `md5(string s)` | `string` | Compute the MD5 digest as 32 lowercase hex digits |

---

## 3. `hash.crc32`

```vox
uint32 sum = hash.crc32("abc");
Debug.log(sum);   // 891568578
```

- Uses the common IEEE CRC32 variant (reflected polynomial `0xEDB88320`, with initial and final XOR).
- The return value is `uint32`. Printing it shows decimal; use `crc32Hex` when comparing against other tools.
- The 256-entry lookup table is built on first use and reused afterwards, so repeated calls are cheap.

---

## 4. `hash.crc32Hex`

```vox
Debug.log(hash.crc32Hex(""));      // 00000000
Debug.log(hash.crc32Hex("abc"));   // 352441c2
Debug.log(hash.crc32Hex("hello")); // 3610a686
```

- Always 8 characters, zero-padded on the left.
- Always lowercase, ready to drop into filenames, logs or URLs.

---

## 5. `hash.md5`

```vox
Debug.log(hash.md5(""));
// d41d8cd98f00b204e9800998ecf8427e

Debug.log(hash.md5("abc"));
// 900150983cd24fb0d6963f7d28e17f72
```

- Always 32 lowercase hex digits, matching the usual RFC 1321 representation.
- Processes the input in 64-byte blocks, so arbitrary string lengths work.
- Results match `md5sum` and common online MD5 tools.

---

## 6. Test Vectors

Useful when writing tests or debugging:

| Input | `crc32Hex` | `md5` |
|---|---|---|
| `""` | `00000000` | `d41d8cd98f00b204e9800998ecf8427e` |
| `"abc"` | `352441c2` | `900150983cd24fb0d6963f7d28e17f72` |
| `"hello"` | `3610a686` | `5d41402abc4b2a76b9719d911017c592` |

---

## 7. Choosing a Digest

| Need | Recommendation |
|---|---|
| Detect corruption during transfer or storage | `crc32Hex`: short, fast, easy to display |
| Interoperate with a legacy system that expects MD5 | `md5` |
| Cache key or deduplication fingerprint | Either; use `crc32Hex` when a shorter value helps |
| Passwords, signatures, tamper detection | **Neither** — use a dedicated cryptography library |

A typical file check:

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

## 8. Notes & Limitations

- **Byte-oriented**: input is hashed as its UTF-8 byte sequence. Non-ASCII text works fine, but the result depends on bytes, not character count.
- **CRC32 is not tamper-proof**: it catches accidental corruption well, but collisions are trivial to construct. Do not use it for security checks.
- **MD5 is broken for security**: practical collision attacks exist. Never use it for password storage, signatures or anything security-related. It is fine for legacy formats, cache keys and quick fingerprints.
- **No streaming API**: both functions need the whole string at once. Read large files with `File.readAll()` first; memory use is roughly the file size.
- **No HMAC, salt or key**: use a dedicated cryptography library when you need those.
- **Fixed casing**: `crc32Hex` and `md5` output lowercase. Call `toUpper()` yourself if needed.
