#ifndef FILE_FOR_H
#define FILE_FOR_H

#include <filesystem>
#include <fstream>
#include <string>
#include <vector>
#include <stdexcept>
#include <iterator>
#include <system_error>

#include "vox_runtime.h"

namespace fs = std::filesystem;

// ★ 文件系统操作统一出口：std::filesystem_error 一律转成 Vox 的 IOException，
//   这样 Vox 代码里的 try { } catch (Exception e) { } 才能真正接住。
// File 路径解析：
//   useExecutionDir = false（默认）→ 相对路径按 .v 源文件目录解析；
//   useExecutionDir = true          → 保持相对 CWD（可执行文件运行目录）。
inline vox::String vox_file_resolve_path(vox::String p, bool useExecutionDir) {
    std::string path = p.raw();
    if (path.empty() || useExecutionDir) return p;
    std::filesystem::path fp(path);
    if (fp.is_absolute()) return p;
    std::string dir = vox_source_dir().raw();
    if (dir.empty()) return p;
    std::error_code ec;
    std::filesystem::path base(dir);
    if (!std::filesystem::exists(base, ec) || ec) return p;
    auto cand = (base / fp).lexically_normal();
    return vox::String(cand.string());
}

namespace vox_file_detail {
    template <typename F>
    inline void fs_guard(const char* action, const vox::String& path, F&& fn) {
        try {
            fn();
        } catch (const fs::filesystem_error& e) {
            throw vox::IOException("IOException",
                std::string(action) + " failed: " + path.raw() + " (" + e.what() + ")");
        }
    }
}

// ---- 查询类：不抛异常，出错按 false / 0 处理 ----
inline bool vox_file_exists(vox::String p) {
    std::error_code ec;
    return fs::exists(vox::vox_fs_path(vox_resolve_path(p.raw())), ec) && !ec;
}
inline bool vox_file_is_dir(vox::String p) {
    std::error_code ec;
    return fs::is_directory(vox::vox_fs_path(vox_resolve_path(p.raw())), ec) && !ec;
}
inline bool vox_file_is_file(vox::String p) {
    std::error_code ec;
    return fs::is_regular_file(vox::vox_fs_path(vox_resolve_path(p.raw())), ec) && !ec;
}
inline int vox_file_size(vox::String p) {
    std::error_code ec;
    auto s = fs::file_size(vox::vox_fs_path(vox_resolve_path(p.raw())), ec);
    return ec ? 0 : (int)s;
}

inline void vox_file_create(vox::String p) {
    std::ofstream out(vox::vox_fs_path(p.raw()));
    if (!out) throw vox::IOException("IOException", "create failed: " + p.raw());
}
inline void vox_file_create_dir(vox::String p) {
    vox_file_detail::fs_guard("create_directory", p, [&] { fs::create_directory(vox::vox_fs_path(p.raw())); });
}
inline void vox_file_create_dirs(vox::String p) {
    vox_file_detail::fs_guard("create_directories", p, [&] { fs::create_directories(vox::vox_fs_path(p.raw())); });
}

inline void vox_file_remove(vox::String p) {
    vox_file_detail::fs_guard("remove", p, [&] {
        std::error_code ec;
        fs::remove_all(vox::vox_fs_path(p.raw()), ec);
        if (ec) throw fs::filesystem_error("remove", p.raw(), ec);
    });
}
inline void vox_file_rename(vox::String a, vox::String b) {
    vox_file_detail::fs_guard("rename", a, [&] { fs::rename(vox::vox_fs_path(a.raw()), vox::vox_fs_path(b.raw())); });
}
inline void vox_file_copy_file(vox::String a, vox::String b) {
    vox_file_detail::fs_guard("copy_file", a, [&] {
        fs::copy_file(vox::vox_fs_path(a.raw()), vox::vox_fs_path(b.raw()), fs::copy_options::overwrite_existing);
    });
}
inline void vox_file_copy_dir(vox::String a, vox::String b) {
    vox_file_detail::fs_guard("copy", a, [&] {
        fs::copy(vox::vox_fs_path(a.raw()), vox::vox_fs_path(b.raw()), fs::copy_options::recursive);
    });
}

inline vox::String vox_file_read_all(vox::String p) {
    std::ifstream in(vox::vox_fs_path(vox_resolve_path(p.raw())), std::ios::binary);
    if (!in) throw vox::FileNotFoundException("FileNotFoundException", "open failed: " + p.raw());
    std::string s;
    in.seekg(0, std::ios::end);
    s.reserve((std::size_t)in.tellg());
    in.seekg(0, std::ios::beg);
    s.assign(std::istreambuf_iterator<char>(in), std::istreambuf_iterator<char>());
    return vox::String(s);
}

inline void vox_file_write_all(vox::String p, vox::String text) {
    std::ofstream out(vox::vox_fs_path(p.raw()));
    if (!out) throw vox::IOException("IOException", "open failed: " + p.raw());
    out << text.raw();
    if (!out) throw vox::IOException("IOException", "write failed: " + p.raw());
}
inline void vox_file_append_all(vox::String p, vox::String text) {
    std::ofstream out(vox::vox_fs_path(p.raw()), std::ios::app);
    if (!out) throw vox::IOException("IOException", "open failed: " + p.raw());
    out << text.raw();
    if (!out) throw vox::IOException("IOException", "append failed: " + p.raw());
}
inline void vox_file_write_bytes(vox::String p, vox::List<int> bytes) {
    std::ofstream out(vox::vox_fs_path(p.raw()), std::ios::binary);
    if (!out) throw vox::IOException("IOException", "open failed: " + p.raw());
    for (int i = 0; i < bytes.size(); ++i){
        unsigned char c = static_cast<unsigned char>(bytes[i]);
        out.write(reinterpret_cast<const char*>(&c), 1);
        if (!out) throw vox::IOException("IOException", "write failed: " + p.raw());
    }
}

inline vox::FinalList<vox::String> vox_file_read_lines(vox::String p) {
    std::ifstream in(vox::vox_fs_path(vox_resolve_path(p.raw())));
    if (!in) throw vox::IOException("IOException", "open failed: " + p.raw());
    vox::FinalList<vox::String> lines;
    std::string line;
    while (std::getline(in, line)) lines.add(vox::String(line));
    return lines;
}

inline int vox_file_line_count(vox::String p) {
    std::ifstream in(vox::vox_fs_path(vox_resolve_path(p.raw())), std::ios::binary);
    if (!in) throw vox::IOException("IOException", "open failed: " + p.raw());
    int n = 0;
    std::string line;
    while (std::getline(in, line)) ++n;
    return n;
}

inline vox::List<char> vox_file_read_chars(vox::String p) {
    std::ifstream in(vox::vox_fs_path(vox_resolve_path(p.raw())), std::ios::binary);
    if (!in) throw vox::IOException("IOException", "open failed: " + p.raw());
    vox::List<char> chars;
    char c;
    while (in.get(c)) chars.add(c);
    return chars;
}

inline vox::List<int> vox_file_read_bytes(vox::String p) {
    std::ifstream in(vox::vox_fs_path(vox_resolve_path(p.raw())), std::ios::binary);
    if (!in) throw vox::IOException("IOException", "open failed: " + p.raw());
    vox::List<int> bytes;
    unsigned char c;
    while (in.read(reinterpret_cast<char*>(&c), 1)) {
        bytes.add(static_cast<int>(c));
    }
    return bytes;
}

#endif
