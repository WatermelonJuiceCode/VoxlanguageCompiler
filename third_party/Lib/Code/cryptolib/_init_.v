/-
`cryptolib` – a tiny XXTEA helper for encrypting and decrypting byte data, handy
for protecting packaged commercial resources.

`cryptolib`——基于 XXTEA 的加密/解密小工具，适合保护打包的商业资源。
-/

using cryptolibFor;

extern {
    List<byte> vox_crypt_encrypt(List<byte> data, string key);
    List<byte> vox_crypt_decrypt(List<byte> data, string key);
}

/-
XXTEA encryption helpers, all static so you can call them straight from the module.

XXTEA 加解密工具，全部是静态方法，直接用就行。
-/
class Crypt {
    /-
    Encrypts `data` with `key` using XXTEA.

    Args:
     - data (List<byte>): the plain bytes to encrypt
     - key (string): the secret key text

    Returns:
     - List<byte>: the encrypted bytes

    用 `key` 对 `data` 做 XXTEA 加密。

    参数：
     - data (List<byte>)：要加密的明文字节
     - key (string)：密钥文本

    返回：
     - List<byte>：加密后的字节
    -/
    public static List<byte> encrypt(List<byte> data, string key) {
        return vox_crypt_encrypt(data, key);
    }
    /-
    Decrypts `data` with `key` using XXTEA.

    Args:
     - data (List<byte>): the encrypted bytes
     - key (string): the secret key text

    Returns:
     - List<byte>: the plain bytes

    用 `key` 对 `data` 做 XXTEA 解密。

    参数：
     - data (List<byte>)：要解密的字节
     - key (string)：密钥文本

    返回：
     - List<byte>：解密后的明文字节
    -/
    public static List<byte> decrypt(List<byte> data, string key) {
        return vox_crypt_decrypt(data, key);
    }
}