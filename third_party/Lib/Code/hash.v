/-
## hash (module)
Checksums and digests for strings: CRC32 for a quick integrity check, MD5
for a classic 128-bit fingerprint, and SHA-256 for modern digest use cases.
Pass text in, get the digest back as text 😊

字符串校验和与摘要：CRC32 用于快速完整性检查，MD5 用于经典的 128 位指纹，
SHA-256 用于现代摘要场景。传入文本，拿回文本形式的摘要。
-/
using Code;

// ===================== 工具 =====================

private int _hashByteAt(string s, int i) {
    return s.byteAt(i);
}

private uint32 _rotl32(uint32 x, int n) {
    return (x << n) | (x >> (32 - n));
}

private string _u32HexLE(uint32 v) {
    string hex = "0123456789abcdef";
    string r = "";
    int i = 0;
    while (i < 4) {
        int b = (int)((v >> (i * 8)) & 0xFF);
        r = r + string(hex[(b >> 4) & 0x0F]);
        r = r + string(hex[b & 0x0F]);
        i = i + 1;
    }
    return r;
}

// ===================== CRC32 =====================

private FinalList<uint32> _crc32Table = {};

private void _ensureCrc32Table() {
    if (_crc32Table.size() > 0) { return; }
    int n = 0;
    while (n < 256) {
        uint32 c = (uint32)n;
        int k = 0;
        while (k < 8) {
            if ((c & 1) != 0) {
                c = 0xEDB88320 ^ (c >> 1);
            } else {
                c = c >> 1;
            }
            k = k + 1;
        }
        _crc32Table.add(c);
        n = n + 1;
    }
}

/-
Compute the CRC32 checksum of a string.
Args:
 - s (string): the text to checksum
Returns:
 - uint32: the checksum value

计算字符串的 CRC32 校验和。
参数：
 - s (string)：要计算的文本
返回：
 - uint32：校验和数值
-/
uint32 crc32(string s) {
    _ensureCrc32Table();
    uint32 c = 0xFFFFFFFF;
    int i = 0;
    int n = s.byteSize();
    while (i < n) {
        int b = _hashByteAt(s, i);
        c = _crc32Table[(c ^ (uint32)b) & 0xFF] ^ (c >> 8);
        i = i + 1;
    }
    return c ^ 0xFFFFFFFF;
}

/-
Compute the CRC32 checksum and show it as 8 lowercase hex digits.
Args:
 - s (string): the text to checksum
Returns:
 - string: 8 characters of lowercase hex

计算 CRC32 校验和，并以 8 位小写十六进制展示。
参数：
 - s (string)：要计算的文本
返回：
 - string：8 位小写十六进制字符
-/
string crc32Hex(string s) {
    uint32 v = crc32(s);
    string hex = "0123456789abcdef";
    string r = "";
    int shift = 28;
    while (shift >= 0) {
        r = r + string(hex[(int)((v >> shift) & 0x0F)]);
        shift = shift - 4;
    }
    return r;
}

// ===================== SHA-256 =====================

private uint32 _rotr32(uint32 x, int n) {
    return (x >> n) | (x << (32 - n));
}

private string _u32HexBE(uint32 v) {
    string hex = "0123456789abcdef";
    string r = "";
    int shift = 28;
    while (shift >= 0) {
        r = r + string(hex[(int)((v >> shift) & 0x0F)]);
        shift = shift - 4;
    }
    return r;
}

/-
Compute the SHA-256 digest of a string.
Args:
  - s (string): the bytes to hash
Returns:
  - string: 64 lowercase hex characters

计算字符串的 SHA-256 摘要。
参数：
  - s (string)：要计算的字节
返回：
  - string：64 位小写十六进制字符
-/
string sha256(string s) {
    FinalList<uint32> K = [
        0x428a2f98, 0x71374491, 0xb5c0fbcf, 0xe9b5dba5,
        0x3956c25b, 0x59f111f1, 0x923f82a4, 0xab1c5ed5,
        0xd807aa98, 0x12835b01, 0x243185be, 0x550c7dc3,
        0x72be5d74, 0x80deb1fe, 0x9bdc06a7, 0xc19bf174,
        0xe49b69c1, 0xefbe4786, 0x0fc19dc6, 0x240ca1cc,
        0x2de92c6f, 0x4a7484aa, 0x5cb0a9dc, 0x76f988da,
        0x983e5152, 0xa831c66d, 0xb00327c8, 0xbf597fc7,
        0xc6e00bf3, 0xd5a79147, 0x06ca6351, 0x14292967,
        0x27b70a85, 0x2e1b2138, 0x4d2c6dfc, 0x53380d13,
        0x650a7354, 0x766a0abb, 0x81c2c92e, 0x92722c85,
        0xa2bfe8a1, 0xa81a664b, 0xc24b8b70, 0xc76c51a3,
        0xd192e819, 0xd6990624, 0xf40e3585, 0x106aa070,
        0x19a4c116, 0x1e376c08, 0x2748774c, 0x34b0bcb5,
        0x391c0cb3, 0x4ed8aa4a, 0x5b9cca4f, 0x682e6ff3,
        0x748f82ee, 0x78a5636f, 0x84c87814, 0x8cc70208,
        0x90befffa, 0xa4506ceb, 0xbef9a3f7, 0xc67178f2
    ];

    int n = s.byteSize();
    List<uint8> msg = {};
    int i = 0;
    while (i < n) {
        msg.add((uint8)_hashByteAt(s, i));
        i = i + 1;
    }
    uint64 lenBits = (uint64)n * 8;
    msg.add((uint8)0x80);
    while ((msg.size() % 64) != 56) {
        msg.add((uint8)0);
    }
    int j = 0;
    while (j < 8) {
        msg.add((uint8)((lenBits >> ((7 - j) * 8)) & 0xFF));
        j = j + 1;
    }

    List<uint32> H = [
        0x6a09e667, 0xbb67ae85, 0x3c6ef372, 0xa54ff53a,
        0x510e527f, 0x9b05688c, 0x1f83d9ab, 0x5be0cd19
    ];

    int chunkStart = 0;
    while (chunkStart < msg.size()) {
        FinalList<uint32> W = {};
        int m = 0;
        while (m < 16) {
            uint32 w = ((uint32)msg[chunkStart + m * 4] << 24)
                     | ((uint32)msg[chunkStart + m * 4 + 1] << 16)
                     | ((uint32)msg[chunkStart + m * 4 + 2] << 8)
                     | (uint32)msg[chunkStart + m * 4 + 3];
            W.add(w);
            m = m + 1;
        }
        while (m < 64) {
            uint32 x = W[m - 15];
            uint32 xx = W[m - 2];
            uint32 s0 = _rotr32(x, 7) ^ _rotr32(x, 18) ^ (x >> 3);
            uint32 s1 = _rotr32(xx, 17) ^ _rotr32(xx, 19) ^ (xx >> 10);
            W.add(W[m - 16] + s0 + W[m - 7] + s1);
            m = m + 1;
        }

        uint32 a = H[0];
        uint32 b = H[1];
        uint32 c = H[2];
        uint32 d = H[3];
        uint32 e = H[4];
        uint32 f = H[5];
        uint32 g = H[6];
        uint32 h = H[7];

        int t = 0;
        while (t < 64) {
            uint32 S1 = _rotr32(e, 6) ^ _rotr32(e, 11) ^ _rotr32(e, 25);
            uint32 ch = (e & f) ^ ((~e) & g);
            uint32 temp1 = h + S1 + ch + K[t] + W[t];
            uint32 S0 = _rotr32(a, 2) ^ _rotr32(a, 13) ^ _rotr32(a, 22);
            uint32 maj = (a & b) ^ (a & c) ^ (b & c);
            uint32 temp2 = S0 + maj;
            h = g;
            g = f;
            f = e;
            e = d + temp1;
            d = c;
            c = b;
            b = a;
            a = temp1 + temp2;
            t = t + 1;
        }

        H[0] = H[0] + a;
        H[1] = H[1] + b;
        H[2] = H[2] + c;
        H[3] = H[3] + d;
        H[4] = H[4] + e;
        H[5] = H[5] + f;
        H[6] = H[6] + g;
        H[7] = H[7] + h;
        chunkStart = chunkStart + 64;
    }

    string r = "";
    int k = 0;
    while (k < 8) {
        r = r + _u32HexBE(H[k]);
        k = k + 1;
    }
    return r;
}

// ===================== MD5 =====================

/-
Compute the MD5 digest of a string, the classic 128-bit fingerprint.
Args:
 - s (string): the text to hash
Returns:
 - string: 32 lowercase hex characters

计算字符串的 MD5 摘要，也就是经典的 128 位指纹。
参数：
 - s (string)：要计算的文本
返回：
 - string：32 位小写十六进制字符
-/
string md5(string s) {
    // MD5 常量表
    FinalList<uint32> K = [
        0xd76aa478, 0xe8c7b756, 0x242070db, 0xc1bdceee,
        0xf57c0faf, 0x4787c62a, 0xa8304613, 0xfd469501,
        0x698098d8, 0x8b44f7af, 0xffff5bb1, 0x895cd7be,
        0x6b901122, 0xfd987193, 0xa679438e, 0x49b40821,
        0xf61e2562, 0xc040b340, 0x265e5a51, 0xe9b6c7aa,
        0xd62f105d, 0x02441453, 0xd8a1e681, 0xe7d3fbc8,
        0x21e1cde6, 0xc33707d6, 0xf4d50d87, 0x455a14ed,
        0xa9e3e905, 0xfcefa3f8, 0x676f02d9, 0x8d2a4c8a,
        0xfffa3942, 0x8771f681, 0x6d9d6122, 0xfde5380c,
        0xa4beea44, 0x4bdecfa9, 0xf6bb4b60, 0xbebfbc70,
        0x289b7ec6, 0xeaa127fa, 0xd4ef3085, 0x04881d05,
        0xd9d4d039, 0xe6db99e5, 0x1fa27cf8, 0xc4ac5665,
        0xf4292244, 0x432aff97, 0xab9423a7, 0xfc93a039,
        0x655b59c3, 0x8f0ccc92, 0xffeff47d, 0x85845dd1,
        0x6fa87e4f, 0xfe2ce6e0, 0xa3014314, 0x4e0811a1,
        0xf7537e82, 0xbd3af235, 0x2ad7d2bb, 0xeb86d391
    ];

    // 位移表
    FinalList<int> S = [
        7, 12, 17, 22, 7, 12, 17, 22, 7, 12, 17, 22, 7, 12, 17, 22,
        5,  9, 14, 20, 5,  9, 14, 20, 5,  9, 14, 20, 5,  9, 14, 20,
        4, 11, 16, 23, 4, 11, 16, 23, 4, 11, 16, 23, 4, 11, 16, 23,
        6, 10, 15, 21, 6, 10, 15, 21, 6, 10, 15, 21, 6, 10, 15, 21
    ];

    // 1) 填充消息（小端编码）
    List<uint8> msg = {};
    int i = 0;
    int n = s.byteSize();
    while (i < n) {
        msg.add((uint8)_hashByteAt(s, i));
        i = i + 1;
    }
    uint64 origLenBits = (uint64)n * 8;
    msg.add(0x80);
    while ((msg.size() % 64) != 56) {
        msg.add(0);
    }
    int j = 0;
    while (j < 8) {
        msg.add((uint8)((origLenBits >> (j * 8)) & 0xFF));
        j = j + 1;
    }

    // 2) 初始化状态
    uint32 a0 = 0x67452301;
    uint32 b0 = 0xefcdab89;
    uint32 c0 = 0x98badcfe;
    uint32 d0 = 0x10325476;

    // 3) 处理每个 64 字节块
    int chunkStart = 0;
    while (chunkStart < msg.size()) {
        FinalList<uint32> M = {};
        int m = 0;
        while (m < 16) {
            uint32 w = (uint32)msg[chunkStart + m * 4]
                     | ((uint32)msg[chunkStart + m * 4 + 1] << 8)
                     | ((uint32)msg[chunkStart + m * 4 + 2] << 16)
                     | ((uint32)msg[chunkStart + m * 4 + 3] << 24);
            M.add(w);
            m = m + 1;
        }

        uint32 A = a0;
        uint32 B = b0;
        uint32 C = c0;
        uint32 D = d0;

        int i2 = 0;
        while (i2 < 64) {
            uint32 F = 0;
            int g = 0;

            if (i2 < 16) {
                F = (B & C) | ((~B) & D);
                g = i2;
            } else if (i2 < 32) {
                F = (D & B) | ((~D) & C);
                g = (5 * i2 + 1) % 16;
            } else if (i2 < 48) {
                F = B ^ C ^ D;
                g = (3 * i2 + 5) % 16;
            } else {
                F = C ^ (B | (~D));
                g = (7 * i2) % 16;
            }

            F = F + A + K[i2] + M[g];
            A = D;
            D = C;
            C = B;
            B = B + _rotl32(F, S[i2]);
            i2 = i2 + 1;
        }

        a0 = a0 + A;
        b0 = b0 + B;
        c0 = c0 + C;
        d0 = d0 + D;
        chunkStart = chunkStart + 64;
    }

    // 4) 输出小端十六进制
    string r = "";
    r = r + _u32HexLE(a0);
    r = r + _u32HexLE(b0);
    r = r + _u32HexLE(c0);
    r = r + _u32HexLE(d0);
    return r;
}
