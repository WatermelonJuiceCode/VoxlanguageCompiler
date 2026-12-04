/-
## hash (module)
Checksums and digests for strings: CRC32 for a quick integrity check and MD5
for a classic 128-bit fingerprint. Pass text in, get the digest back as text 😊

字符串校验和与摘要：CRC32 用于快速完整性检查，MD5 用于经典的 128 位指纹。
传入文本，拿回文本形式的摘要。
-/
using Code;

// ===================== 工具 =====================

private int _hashByteAt(string s, int i) {
    int b = int(s[i]);
    if (b < 0) { b = b + 256; }
    return b;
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
    int n = s.size();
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
    int n = s.size();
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
