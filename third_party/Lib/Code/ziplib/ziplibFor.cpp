// Code/ziplib.cpp
#include <cstdint>
#include <string>
#include <map>
#include <mutex>
#include <memory>
#include <filesystem>
#include <iostream>
#include <fstream>
#include <vector>

#include "vox_runtime.h"

// ★ 把 miniz 实现直接包含进来
//    miniz.c 有 include guard，多次 include 不会重复
#include "vendor/miniz/miniz.h"
#include "vendor/miniz/miniz.c"

// miniz pulls in the C assert macro. Vox modules may declare a public
// `log.assert(...)` function in the generated translation unit; leaving the
// macro active breaks that declaration for any program importing both
// Code.log and Code.ziplib (not only on Windows).
#ifdef assert
#undef assert
#endif

namespace vox {
    struct ZipHandle {
        mz_zip_archive archive{};
        bool isReader = false;
        bool isWriter = false;
        int compressionLevel = MZ_DEFAULT_COMPRESSION;
        std::string filePath;
        std::vector<uint8_t> mem_data;
    };

    inline std::map<int64_t, std::shared_ptr<ZipHandle>>& zip_table() {
        static std::map<int64_t, std::shared_ptr<ZipHandle>> t;
        return t;
    }
    inline std::mutex& zip_mtx() {
        static std::mutex m;
        return m;
    }
    inline int64_t zip_next_handle() {
        static std::int64_t id = 1;
        return ++id;
    }
}

// ---- 以下都是 bridge ----

int64_t vox_zip_open(vox::String path, vox::String mode) {
    auto h = std::make_shared<vox::ZipHandle>();
    h->filePath = path.raw();

    if (mode.raw() == "r" || mode.raw().empty()) {
        std::vector<char> memData;
        // ★ 优先检查资源是否被打包进了 exe
        if (vox_get_bundled_resource(path.raw(), memData)) {
            h->mem_data.assign(memData.begin(), memData.end());
            if (!mz_zip_reader_init_mem(&h->archive, h->mem_data.data(), h->mem_data.size(), 0)) {
                throw vox::IOException("IOException", "cannot open zip from bundled memory: " + path.raw());
            }
        } else {
            // 如果不在 exe 里，走原本的硬盘读取
            if (!mz_zip_reader_init_file(&h->archive, path.raw().c_str(), 0)) {
                throw vox::IOException("IOException", "cannot open zip for reading: " + path.raw());
            }
        }
        h->isReader = true;
    } else if (mode.raw() == "w") {
        // ★ 核心：改用堆内存打包，完全避开文件占用问题
        if (!mz_zip_writer_init_heap(&h->archive, 0, 0)) {
            throw vox::IOException("IOException", "cannot create zip in memory: " + path.raw());
        }
        h->isWriter = true;
    } else {
        throw vox::ArgumentException("ArgumentException", "invalid zip mode '" + mode.raw() + "'");
    }

    std::lock_guard<std::mutex> lk(vox::zip_mtx());
    int64_t id = vox::zip_next_handle();
    vox::zip_table()[id] = h;
    return id;
}

void vox_zip_close(int64_t id) {
    std::lock_guard<std::mutex> lk(vox::zip_mtx());
    auto it = vox::zip_table().find(id);
    if (it == vox::zip_table().end()) return;
    auto h = it->second;
    
    if (h->isReader) {
        mz_zip_reader_end(&h->archive);
    }
    
    if (h->isWriter) {
        void* pBuf = nullptr;
        size_t size = 0;
        // 1. 在内存中完成打包
        if (!mz_zip_writer_finalize_heap_archive(&h->archive, &pBuf, &size)) {
            throw vox::IOException("IOException", "zip finalize failed in memory");
        }
        
        // 2. 把内存数据一次性写入磁盘
        std::ofstream out(h->filePath, std::ios::binary);
        if (!out) {
            mz_free(pBuf);
            throw vox::IOException("IOException", "cannot open file for writing: " + h->filePath);
        }
        out.write(static_cast<const char*>(pBuf), size);
        out.close();
        
        // 3. 释放内存
        mz_free(pBuf);
    }
    vox::zip_table().erase(it);
}

vox::FinalList<vox::String> vox_zip_list(int64_t id) {
    std::shared_ptr<vox::ZipHandle> h;
    {
        std::lock_guard<std::mutex> lk(vox::zip_mtx());
        auto it = vox::zip_table().find(id);
        if (it == vox::zip_table().end() || !it->second->isReader) {
            throw vox::IOException("IOException", "zip not open for reading");
        }
        h = it->second;
    }

    vox::FinalList<vox::String> result;
    mz_uint n = mz_zip_reader_get_num_files(&h->archive);
    for (mz_uint i = 0; i < n; ++i) {
        mz_zip_archive_file_stat st;
        if (!mz_zip_reader_file_stat(&h->archive, i, &st)) continue;
        std::string name = st.m_filename ? st.m_filename : "";
        bool isDir = mz_zip_reader_is_file_a_directory(&h->archive, i) != 0;
        std::string line = name + "\t"
                         + std::to_string(st.m_uncomp_size) + "\t"
                         + std::to_string(st.m_comp_size) + "\t"
                         + (isDir ? "1" : "0") + "\t"
                         + std::to_string((int64_t)st.m_time);
        result.add(vox::String(line));
    }
    return result;
}

vox::String vox_zip_get_info(int64_t id, vox::String entry) {
    std::shared_ptr<vox::ZipHandle> h;
    {
        std::lock_guard<std::mutex> lk(vox::zip_mtx());
        auto it = vox::zip_table().find(id);
        if (it == vox::zip_table().end() || !it->second->isReader) return "";
        h = it->second;
    }
    int idx = mz_zip_reader_locate_file(&h->archive, entry.raw().c_str(), nullptr, 0);
    if (idx < 0) return "";

    mz_zip_archive_file_stat st;
    if (!mz_zip_reader_file_stat(&h->archive, idx, &st)) return "";
    bool isDir = mz_zip_reader_is_file_a_directory(&h->archive, idx) != 0;
    std::string line = std::string(st.m_filename ? st.m_filename : "") + "\t"
                     + std::to_string(st.m_uncomp_size) + "\t"
                     + std::to_string(st.m_comp_size) + "\t"
                     + (isDir ? "1" : "0") + "\t"
                     + std::to_string((int64_t)st.m_time);
    return vox::String(line);
}

bool vox_zip_contains(int64_t id, vox::String entry) {
    std::shared_ptr<vox::ZipHandle> h;
    {
        std::lock_guard<std::mutex> lk(vox::zip_mtx());
        auto it = vox::zip_table().find(id);
        if (it == vox::zip_table().end() || !it->second->isReader) return false;
        h = it->second;
    }
    return mz_zip_reader_locate_file(&h->archive, entry.raw().c_str(), nullptr, 0) >= 0;
}

vox::String vox_zip_read_text(int64_t id, vox::String entry) {
    std::shared_ptr<vox::ZipHandle> h;
    {
        std::lock_guard<std::mutex> lk(vox::zip_mtx());
        auto it = vox::zip_table().find(id);
        if (it == vox::zip_table().end() || !it->second->isReader) {
            throw vox::IOException("IOException", "zip not open for reading");
        }
        h = it->second;
    }
    int idx = mz_zip_reader_locate_file(&h->archive, entry.raw().c_str(), nullptr, 0);
    if (idx < 0) {
        throw vox::FileNotFoundException(
            "FileNotFoundException", "zip entry not found: " + entry.raw());
    }
    size_t sz = 0;
    void* data = mz_zip_reader_extract_to_heap(&h->archive, idx, &sz, 0);
    if (!data) {
        throw vox::IOException("IOException", "extract failed: " + entry.raw());
    }
    std::string s((char*)data, sz);
    mz_free(data);
    return vox::String(s);
}

vox::List<uint8_t> vox_zip_read_bytes(int64_t id, vox::String entry) {
    std::shared_ptr<vox::ZipHandle> h;
    {
        std::lock_guard<std::mutex> lk(vox::zip_mtx());
        auto it = vox::zip_table().find(id);
        if (it == vox::zip_table().end() || !it->second->isReader) {
            throw vox::IOException("IOException", "zip not open for reading");
        }
        h = it->second;
    }
    int idx = mz_zip_reader_locate_file(&h->archive, entry.raw().c_str(), nullptr, 0);
    if (idx < 0) {
        throw vox::FileNotFoundException(
            "FileNotFoundException", "zip entry not found: " + entry.raw());
    }
    size_t sz = 0;
    void* data = mz_zip_reader_extract_to_heap(&h->archive, idx, &sz, 0);
    if (!data) {
        throw vox::IOException("IOException", "extract failed: " + entry.raw());
    }
    vox::List<uint8_t> out;
    out._data.assign((uint8_t*)data, (uint8_t*)data + sz);
    mz_free(data);
    return out;
}

void vox_zip_write_text(int64_t id, vox::String entry, vox::String content) {
    std::shared_ptr<vox::ZipHandle> h;
    {
        std::lock_guard<std::mutex> lk(vox::zip_mtx());
        auto it = vox::zip_table().find(id);
        if (it == vox::zip_table().end() || !it->second->isWriter) {
            throw vox::IOException("IOException", "zip not open for writing");
        }
        h = it->second;
    }
    if (!mz_zip_writer_add_mem(&h->archive, entry.raw().c_str(),
                               content.raw().data(), content.raw().size(),
                               h->compressionLevel)) {
        throw vox::IOException("IOException", "zip write failed: " + entry.raw());
    }
}

void vox_zip_write_bytes(int64_t id, vox::String entry, vox::List<uint8_t> data) {
    std::shared_ptr<vox::ZipHandle> h;
    {
        std::lock_guard<std::mutex> lk(vox::zip_mtx());
        auto it = vox::zip_table().find(id);
        if (it == vox::zip_table().end() || !it->second->isWriter) {
            throw vox::IOException("IOException", "zip not open for writing");
        }
        h = it->second;
    }
    if (!mz_zip_writer_add_mem(&h->archive, entry.raw().c_str(),
                               data._data.data(), data._data.size(),
                               h->compressionLevel)) {
        throw vox::IOException("IOException", "zip write failed: " + entry.raw());
    }
}

void vox_zip_set_compression_level(int64_t id, int level) {
    std::lock_guard<std::mutex> lk(vox::zip_mtx());
    auto it = vox::zip_table().find(id);
    if (it == vox::zip_table().end() || !it->second || !it->second->isWriter) {
        throw vox::IOException("IOException", "zip not open for writing");
    }
    if (level < -1 || level > 9) {
        throw vox::ArgumentException("ArgumentException", "zip compression level must be -1 (default) or 0..9");
    }
    it->second->compressionLevel = level;
}

void vox_zip_add_file(int64_t id, vox::String srcPath, vox::String archivePath) {
    std::shared_ptr<vox::ZipHandle> h;
    {
        std::lock_guard<std::mutex> lk(vox::zip_mtx());
        auto it = vox::zip_table().find(id);
        if (it == vox::zip_table().end() || !it->second->isWriter) {
            throw vox::IOException("IOException", "zip not open for writing");
        }
        h = it->second;
    }
    std::vector<char> memData;
    // ★ 如果源文件被打包进了 exe，从内存加入压缩包
    if (vox_get_bundled_resource(srcPath.raw(), memData)) {
        if (!mz_zip_writer_add_mem(&h->archive, archivePath.raw().c_str(),
                                   memData.data(), memData.size(),
                                   h->compressionLevel)) {
            throw vox::IOException("IOException", "zip write from memory failed: " + srcPath.raw());
        }
    } else {
        // 如果源文件在硬盘上，走原本逻辑
        if (!mz_zip_writer_add_file(&h->archive, archivePath.raw().c_str(),
                                    srcPath.raw().c_str(), nullptr, 0,
                                    h->compressionLevel)) {
            throw vox::FileNotFoundException(
                "FileNotFoundException", "cannot add file to zip: " + srcPath.raw());
        }
    }
}

void vox_zip_remove(int64_t id, vox::String entry) {
    // miniz 不支持运行时删除条目；用 writer 重建整档
    throw vox::IOException("IOException",
        "'remove' not supported by miniz; rebuild the archive");
}

// ★ zip slip 检查
static bool vox_path_is_within(const std::string& target, const std::string& rootDir) {
    namespace fs = std::filesystem;
    std::error_code ec;
    // ★ 兼容 C++20：去掉已废弃的 u8path，改用 fs::path
    auto t = fs::weakly_canonical(fs::path(target), ec);
    if (ec) return false;
    auto r = fs::weakly_canonical(fs::path(rootDir), ec);
    if (ec) return false;
    // ★ 兼容 C++20：使用 string() 而不是 u8string()
    auto ts = t.string();
    auto rs = r.string();
    if (ts == rs) return true;
    if (ts.size() <= rs.size()) return false;
    if (ts.compare(0, rs.size(), rs) != 0) return false;
    char c = ts[rs.size()];
    return c == '/' || c == '\\';
}

void vox_zip_extract(int64_t id, vox::String entry, vox::String destPath) {
    namespace fs = std::filesystem;
    std::shared_ptr<vox::ZipHandle> h;
    {
        std::lock_guard<std::mutex> lk(vox::zip_mtx());
        auto it = vox::zip_table().find(id);
        if (it == vox::zip_table().end() || !it->second->isReader) {
            throw vox::IOException("IOException", "zip not open for reading");
        }
        h = it->second;
    }
    fs::path dest = fs::path(destPath.raw());
    fs::path parent = dest.parent_path();
    if (parent.empty()) { parent = fs::path("."); }
    std::error_code pathEc;
    fs::path destAbs = fs::weakly_canonical(fs::absolute(dest), pathEc);
    if (pathEc) {
        throw vox::IOException("IOException", "invalid extract destination: " + destPath.raw());
    }
    fs::path parentAbs = fs::weakly_canonical(fs::absolute(parent), pathEc);
    if (pathEc) {
        throw vox::IOException("IOException", "invalid extract destination directory: " + parent.string());
    }
    if (!vox_path_is_within(destAbs.string(), parentAbs.string())) {
        throw vox::PermissionException(
            "PermissionException",
            "zip slip: entry '" + entry.raw() + "' escapes target directory");
    }
    fs::create_directories(parentAbs);
    int idx = mz_zip_reader_locate_file(&h->archive, entry.raw().c_str(), nullptr, 0);
    if (idx < 0) {
        throw vox::FileNotFoundException(
            "FileNotFoundException", "zip entry not found: " + entry.raw());
    }
    if (!mz_zip_reader_extract_to_file(&h->archive, idx,
                                       destAbs.string().c_str(), 0)) {
        throw vox::IOException("IOException", "extract failed: " + entry.raw());
    }
}

void vox_zip_extract_all(int64_t id, vox::String destDir) {
    namespace fs = std::filesystem;
    std::shared_ptr<vox::ZipHandle> h;
    {
        std::lock_guard<std::mutex> lk(vox::zip_mtx());
        auto it = vox::zip_table().find(id);
        if (it == vox::zip_table().end() || !it->second->isReader) {
            throw vox::IOException("IOException", "zip not open for reading");
        }
        h = it->second;
    }
    fs::path root = fs::path(destDir.raw());
    fs::create_directories(root);
    mz_uint n = mz_zip_reader_get_num_files(&h->archive);
    for (mz_uint i = 0; i < n; ++i) {
        mz_zip_archive_file_stat st;
        if (!mz_zip_reader_file_stat(&h->archive, i, &st)) continue;
        if (!st.m_filename) continue;
        if (mz_zip_reader_is_file_a_directory(&h->archive, i)) continue;

        std::string name = st.m_filename;
        fs::path target = root / fs::path(name);
        // ★ 兼容 C++20：使用 string() 而不是 u8string()
        if (!vox_path_is_within(target.string(), root.string())) {
            throw vox::PermissionException(
                "PermissionException",
                "zip slip: entry '" + name + "' escapes target directory");
        }
        fs::create_directories(target.parent_path());
        if (!mz_zip_reader_extract_to_file(&h->archive, i,
                                           target.string().c_str(), 0)) {
            throw vox::IOException("IOException", "extract failed: " + name);
        }
    }
}

int64_t vox_zip_open_from_memory(vox::List<uint8_t> data, vox::String mode) {
    auto h = std::make_shared<vox::ZipHandle>();
    // 注意：mz_zip_reader_init_mem 需要传入的数据在 zip 结束前一直有效
    // 我们需要把它保存进 ZipHandle 里防释放
    h->mem_data.assign(data._data.begin(), data._data.end());
    
    if (!mz_zip_reader_init_mem(&h->archive, h->mem_data.data(), h->mem_data.size(), 0)) {
        throw vox::IOException("IOException", "invalid zip memory data");
    }
    h->isReader = true;

    std::lock_guard<std::mutex> lk(vox::zip_mtx());
    int64_t id = vox::zip_next_handle();
    vox::zip_table()[id] = h;
    return id;
}
