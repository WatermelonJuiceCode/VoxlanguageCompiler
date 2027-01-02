/-
## encoding (module)
Turn bytes into text and back again: Base64, Base32, hexadecimal and URL encoding,
all as plain string in, string out helpers 🧩

在字节和文本之间来回转换：Base64、Base32、十六进制和 URL 编码，
全是传字符串、返回字符串的小工具。
-/
using Code;

// ===================== Base64 =====================

const string BASE64_CHARS     = "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789+/";
const string BASE64_URL_CHARS = "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789-_";

// 取字节的无符号值
private int _byteAt(string s, int i) {
    return s.byteAt(i);
}

private int _base64Index(string chars, char c) {
    int i = 0;
    while (i < chars.size()) {
        if (chars[i] == c) { return i; }
        i = i + 1;
    }
    return -1;
}

private string _base64EncodeWith(string s, string chars, bool padding) {
    string result = "";
    int i = 0;
    int n = s.byteSize();

    while (i + 2 < n) {
        int b0 = _byteAt(s, i);
        int b1 = _byteAt(s, i + 1);
        int b2 = _byteAt(s, i + 2);

        result = result + string(chars[(b0 >> 2) & 0x3F]);
        result = result + string(chars[((b0 & 0x03) << 4) | ((b1 >> 4) & 0x0F)]);
        result = result + string(chars[((b1 & 0x0F) << 2) | ((b2 >> 6) & 0x03)]);
        result = result + string(chars[b2 & 0x3F]);

        i = i + 3;
    }

    int rem = n - i;
    if (rem == 1) {
        int b0 = _byteAt(s, i);
        result = result + string(chars[(b0 >> 2) & 0x3F]);
        result = result + string(chars[(b0 & 0x03) << 4]);
        if (padding) { result = result + "=="; }
    } else if (rem == 2) {
        int b0 = _byteAt(s, i);
        int b1 = _byteAt(s, i + 1);
        result = result + string(chars[(b0 >> 2) & 0x3F]);
        result = result + string(chars[((b0 & 0x03) << 4) | ((b1 >> 4) & 0x0F)]);
        result = result + string(chars[(b1 & 0x0F) << 2]);
        if (padding) { result = result + "="; }
    }

    return result;
}

private string _base64DecodeWith(string s, string chars) {
    // 先收集有效字符的索引
    List<int> vals = {};
    int i = 0;
    while (i < s.size()) {
        char c = s[i];
        if (c == '=' || c == '\n' || c == '\r' || c == ' ' || c == '\t') {
            i = i + 1;
            continue;
        }
        int v = _base64Index(chars, c);
        if (v < 0) {
            raise ValueException("Invalid Base64 character");
        }
        vals.add(v);
        i = i + 1;
    }

    string result = "";
    int j = 0;
    int total = vals.size();

    while (j + 3 < total) {
        int v0 = vals[j];
        int v1 = vals[j + 1];
        int v2 = vals[j + 2];
        int v3 = vals[j + 3];
        result = result + string(char((v0 << 2) | ((v1 >> 4) & 0x03)));
        result = result + string(char(((v1 & 0x0F) << 4) | ((v2 >> 2) & 0x0F)));
        result = result + string(char(((v2 & 0x03) << 6) | v3));
        j = j + 4;
    }

    int rem = total - j;
    if (rem == 2) {
        int v0 = vals[j];
        int v1 = vals[j + 1];
        result = result + string(char((v0 << 2) | ((v1 >> 4) & 0x03)));
    } else if (rem == 3) {
        int v0 = vals[j];
        int v1 = vals[j + 1];
        int v2 = vals[j + 2];
        result = result + string(char((v0 << 2) | ((v1 >> 4) & 0x03)));
        result = result + string(char(((v1 & 0x0F) << 4) | ((v2 >> 2) & 0x0F)));
    } else if (rem == 1) {
        raise ValueException("Invalid Base64 length");
    }

    return result;
}

/-
Encode a string as standard Base64, padding included.
Args:
 - s (string): the bytes to encode
Returns:
 - string: Base64 text ending with `=` or `==` when needed

把字符串编码成标准 Base64，带补位。
参数：
 - s (string)：要编码的字节
返回：
 - string：需要时会以 `=` 或 `==` 结尾的 Base64 文本
-/
string base64Encode(string s) {
    return _base64EncodeWith(s, BASE64_CHARS, true);
}

/-
Decode standard Base64 back into a plain string.
Args:
 - s (string): the Base64 text; spaces and newlines are ignored
Returns:
 - string: the decoded bytes
Raises:
 - ValueException: on an invalid character or a bad length

把标准 Base64 解码回普通字符串。
参数：
 - s (string)：Base64 文本，空格和换行会被忽略
返回：
 - string：解码出来的字节
异常：
 - ValueException：字符非法或长度不对时抛出
-/
string base64Decode(string s) {
    return _base64DecodeWith(s, BASE64_CHARS);
}

/-
Encode a string as URL-safe Base64, without padding.
Args:
 - s (string): the bytes to encode
Returns:
 - string: Base64 text using `-` and `_` instead of `+` and `/`

把字符串编码成 URL 安全的 Base64，不带补位。
参数：
 - s (string)：要编码的字节
返回：
 - string：用 `-` 和 `_` 代替 `+` 和 `/` 的 Base64 文本
-/
string base64UrlEncode(string s) {
    return _base64EncodeWith(s, BASE64_URL_CHARS, false);
}

/-
Decode URL-safe Base64 back into a plain string.
Args:
 - s (string): the Base64 text; spaces and newlines are ignored
Returns:
 - string: the decoded bytes
Raises:
 - ValueException: on an invalid character or a bad length

把 URL 安全的 Base64 解码回普通字符串。
参数：
 - s (string)：Base64 文本，空格和换行会被忽略
返回：
 - string：解码出来的字节
异常：
 - ValueException：字符非法或长度不对时抛出
-/
string base64UrlDecode(string s) {
    return _base64DecodeWith(s, BASE64_URL_CHARS);
}

// ===================== Base32 =====================

const string BASE32_CHARS = "ABCDEFGHIJKLMNOPQRSTUVWXYZ234567";

private int _base32Index(char c) {
    if (c >= 'a' && c <= 'z') { c = (char)(int(c) - int('a') + int('A')); }
    return _base64Index(BASE32_CHARS, c);
}

/-
Encode a string as RFC 4648 Base32 with `=` padding.
把字符串编码成带 `=` 补位的 RFC 4648 Base32。
-/
string base32Encode(string s) {
    string result = "";
    int buffer = 0;
    int bits = 0;
    int i = 0;
    while (i < s.byteSize()) {
        buffer = ((buffer << 8) | _byteAt(s, i)) & 0xFFFF;
        bits = bits + 8;
        while (bits >= 5) {
            bits = bits - 5;
            result = result + string(BASE32_CHARS[(buffer >> bits) & 31]);
        }
        i = i + 1;
    }
    if (bits > 0) {
        result = result + string(BASE32_CHARS[(buffer << (5 - bits)) & 31]);
    }
    while (result.size() % 8 != 0) { result = result + "="; }
    return result;
}

/-
Decode RFC 4648 Base32 text; whitespace and `=` padding are ignored.
解码 RFC 4648 Base32；忽略空白和 `=` 补位。
-/
string base32Decode(string s) {
    string result = "";
    int buffer = 0;
    int bits = 0;
    int count = 0;
    int i = 0;
    while (i < s.byteSize()) {
        char c = (char)s.byteAt(i);
        if (c == '=' || c == '\n' || c == '\r' || c == ' ' || c == '\t') {
            i = i + 1;
            continue;
        }
        int v = _base32Index(c);
        if (v < 0) { raise ValueException("Invalid Base32 character"); }
        buffer = (buffer << 5) | v;
        bits = bits + 5;
        count = count + 1;
        if (bits >= 8) {
            bits = bits - 8;
            result = result + string(char((buffer >> bits) & 0xFF));
            if (bits > 0) { buffer = buffer & ((1 << bits) - 1); }
            else { buffer = 0; }
        }
        i = i + 1;
    }
    if (count % 8 == 1 || count % 8 == 3 || count % 8 == 6) {
        raise ValueException("Invalid Base32 length");
    }
    if (bits > 0 && buffer != 0) {
        raise ValueException("Invalid Base32 padding bits");
    }
    return result;
}

// ===================== Hex =====================

string HEX_LOWER = "0123456789abcdef";
string HEX_UPPER = "0123456789ABCDEF";

private string _hexEncodeWith(string s, string chars) {
    string result = "";
    int i = 0;
    while (i < s.byteSize()) {
        int b = _byteAt(s, i);
        result = result + string(chars[(b >> 4) & 0x0F]);
        result = result + string(chars[b & 0x0F]);
        i = i + 1;
    }
    return result;
}

private int _hexDigit(char c) {
    if (c >= '0' && c <= '9') { return int(c) - int('0'); }
    if (c >= 'a' && c <= 'f') { return int(c) - int('a') + 10; }
    if (c >= 'A' && c <= 'F') { return int(c) - int('A') + 10; }
    return -1;
}

/-
Turn a string into lowercase hexadecimal.
Args:
 - s (string): the bytes to encode
Returns:
 - string: two lowercase hex digits per byte

把字符串变成小写十六进制。
参数：
 - s (string)：要编码的字节
返回：
 - string：每个字节两位小写十六进制
-/
string hexEncode(string s) {
    return _hexEncodeWith(s, HEX_LOWER);
}

/-
Turn a string into uppercase hexadecimal.
Args:
 - s (string): the bytes to encode
Returns:
 - string: two uppercase hex digits per byte

把字符串变成大写十六进制。
参数：
 - s (string)：要编码的字节
返回：
 - string：每个字节两位大写十六进制
-/
string hexEncodeUpper(string s) {
    return _hexEncodeWith(s, HEX_UPPER);
}

/-
Turn hexadecimal text back into the bytes it stands for.
Args:
 - s (string): hex text, case does not matter
Returns:
 - string: the decoded bytes
Raises:
 - ValueException: on a non-hex character or an odd number of digits

把十六进制文本还原成它表示的字节。
参数：
 - s (string)：十六进制文本，大小写都可以
返回：
 - string：解码出来的字节
异常：
 - ValueException：出现非十六进制字符或位数为奇数时抛出
-/
string hexDecode(string s) {
    string result = "";
    int i = 0;
    while (i + 1 < s.size()) {
        int hi = _hexDigit(s[i]);
        int lo = _hexDigit(s[i + 1]);
        if (hi < 0 || lo < 0) {
            raise ValueException("Invalid hex character");
        }
        result = result + string(char((hi << 4) | lo));
        i = i + 2;
    }
    if (i < s.size()) {
        raise ValueException("Odd length hex string");
    }
    return result;
}

// ===================== URL Encoding =====================

private bool _isUrlSafe(char c) {
    if (c >= 'A' && c <= 'Z') { return true; }
    if (c >= 'a' && c <= 'z') { return true; }
    if (c >= '0' && c <= '9') { return true; }
    if (c == '-' || c == '_' || c == '.' || c == '~') { return true; }
    return false;
}

/-
Percent-encode a query-string style value; spaces become `+`.
Args:
 - s (string): the text to encode
Returns:
 - string: the encoded text

按表单风格做百分号编码，空格会变成 `+`。
参数：
 - s (string)：要编码的文本
返回：
 - string：编码后的文本
-/
string urlEncode(string s) {
    string result = "";
    string hex = HEX_UPPER;
    int i = 0;
    while (i < s.byteSize()) {
        int b = s.byteAt(i);
        char c = char(b);
        if (b < 0x80 && _isUrlSafe(c)) {
            result = result + string(c);
        } else if (b == ' ') {
            result = result + "+";
        } else {
            result = result + "%";
            result = result + string(hex[(b >> 4) & 0x0F]);
            result = result + string(hex[b & 0x0F]);
        }
        i = i + 1;
    }
    return result;
}

/-
Percent-encode a URL path; spaces become `%20` and `/` is left alone.
Args:
 - s (string): the path to encode
Returns:
 - string: the encoded path

给 URL 路径做百分号编码，空格变成 `%20`，斜杠保持原样。
参数：
 - s (string)：要编码的路径
返回：
 - string：编码后的路径
-/
string urlEncodePath(string s) {
    string result = "";
    string hex = HEX_UPPER;
    int i = 0;
    while (i < s.byteSize()) {
        int b = s.byteAt(i);
        char c = char(b);
        if (b < 0x80 && (_isUrlSafe(c) || c == '/')) {
            result = result + string(c);
        } else {
            result = result + "%";
            result = result + string(hex[(b >> 4) & 0x0F]);
            result = result + string(hex[b & 0x0F]);
        }
        i = i + 1;
    }
    return result;
}

/-
Decode percent-encoded text and turn `+` back into a space.
Args:
 - s (string): the encoded text
Returns:
 - string: the decoded text
Raises:
 - ValueException: on a broken `%` escape

解码百分号编码的文本，并把 `+` 还原成空格。
参数：
 - s (string)：编码后的文本
返回：
 - string：解码后的文本
异常：
 - ValueException：`%` 转义不完整或非法时抛出
-/
string urlDecode(string s) {
    string result = "";
    int i = 0;
    while (i < s.byteSize()) {
        int b = s.byteAt(i);
        if (b == '+') {
            result = result + " ";
            i = i + 1;
        } else if (b == '%') {
            if (i + 2 >= s.byteSize()) {
                raise ValueException("Invalid URL encoding");
            }
            int hi = _hexDigit(char(s.byteAt(i + 1)));
            int lo = _hexDigit(char(s.byteAt(i + 2)));
            if (hi < 0 || lo < 0) {
                raise ValueException("Invalid URL encoding");
            }
            result = result + string(char((hi << 4) | lo));
            i = i + 3;
        } else {
            result = result + string(char(b));
            i = i + 1;
        }
    }
    return result;
}
