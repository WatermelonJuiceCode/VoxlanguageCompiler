#include "vox_runtime.h"
#include <vector>
#include <string>
#include <cstdint>

// =========================================================
// 极简 XXTEA 实现 (公共领域算法)
// 真正的 128-bit 分组加密，拦截一切普通逆向工具
// =========================================================
#define MX (((z>>5^y<<2) + (y>>3^z<<4)) ^ ((sum^y) + (key[(p&3)^e] ^ z)))

static void btea(uint32_t *v, int n, uint32_t const key[4]) {
    uint32_t y, z, sum;
    unsigned p, rounds, e;
    if (n > 1) {          /* Coding Part */
        rounds = 6 + 52/n;
        sum = 0;
        z = v[n-1];
        do {
            sum += 0x9E3779B9;
            e = (sum >> 2) & 3;
            for (p=0; p<n-1; p++) {
                y = v[p+1];
                z = v[p] += MX;
            }
            y = v[0];
            z = v[n-1] += MX;
        } while (--rounds);
    } else if (n < -1) {  /* Decoding Part */
        n = -n;
        rounds = 6 + 52/n;
        sum = rounds*0x9E3779B9;
        y = v[0];
        do {
            e = (sum >> 2) & 3;
            for (p=n-1; p>0; p--) {
                z = v[p-1];
                y = v[p] -= MX;
            }
            z = v[n-1];
            y = v[0] -= MX;
            sum -= 0x9E3779B9;
        } while (--rounds);
    }
}

// 将 String Key 转为 128 位（4个 uint32）
static void make_key(const std::string& keyStr, uint32_t key[4]) {
    key[0] = key[1] = key[2] = key[3] = 0;
    for (size_t i = 0; i < keyStr.size() && i < 16; ++i) {
        key[i / 4] |= (uint32_t)(uint8_t)keyStr[i] << ((i % 4) * 8);
    }
}

// =========================================================
// 暴露给 Vox 的接口
// =========================================================
vox::List<uint8_t> vox_crypt_encrypt(vox::List<uint8_t> data, vox::String keyStr) {
    if (data._data.empty()) return data;
    
    uint32_t key[4];
    make_key(keyStr.raw(), key);

    // 补齐到 4 字节的倍数
    std::vector<uint32_t> v;
    size_t orig_size = data._data.size();
    size_t pad_size = (4 - (orig_size % 4)) % 4;
    
    // 头 4 字节记录原始长度，用于解密时截断
    v.push_back((uint32_t)orig_size);
    
    size_t total = orig_size + pad_size;
    v.resize(1 + total / 4, 0);
    
    uint8_t* p = (uint8_t*)&v[1];
    std::copy(data._data.begin(), data._data.end(), p);

    btea(v.data(), (int)v.size(), key);

    vox::List<uint8_t> out;
    out._data.resize(v.size() * 4);
    std::copy((uint8_t*)v.data(), (uint8_t*)v.data() + v.size() * 4, out._data.begin());
    return out;
}

vox::List<uint8_t> vox_crypt_decrypt(vox::List<uint8_t> data, vox::String keyStr) {
    if (data._data.size() < 4 || data._data.size() % 4 != 0) return vox::List<uint8_t>();

    uint32_t key[4];
    make_key(keyStr.raw(), key);

    std::vector<uint32_t> v(data._data.size() / 4);
    std::copy(data._data.begin(), data._data.end(), (uint8_t*)v.data());

    btea(v.data(), -(int)v.size(), key);

    uint32_t orig_size = v[0];
    if (orig_size > v.size() * 4 - 4) return vox::List<uint8_t>(); // 数据损坏

    vox::List<uint8_t> out;
    out._data.resize(orig_size);
    std::copy((uint8_t*)&v[1], (uint8_t*)&v[1] + orig_size, out._data.begin());
    return out;
}