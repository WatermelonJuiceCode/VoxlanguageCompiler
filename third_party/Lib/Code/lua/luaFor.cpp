// Code/lua/luaFor.cpp — small Vox <-> Lua 5.4 binding.
// This file is included by the Vox module `Code.lua` via `using luaFor;`.
#include <cstdint>
#include <string>
#include <map>
#include <mutex>
#include <memory>
#include <vector>

#include "vox_runtime.h"
#include "lua.hpp"

namespace vox {
    struct LuaUserdataData {
        std::string typeName;
        std::map<std::string, vox::Any> fields;
        std::map<std::string, vox::Any> methods;
    };

    struct LuaStateWrap {
        lua_State* L = nullptr;
        std::string lastError;
        std::vector<vox::Any> callbacks;
        std::vector<std::shared_ptr<LuaUserdataData>> userdata;
    };

    inline std::map<int64_t, std::shared_ptr<LuaStateWrap>>& lua_table() {
        // 故意泄漏这个 map：全局 LuaState 可能在静态析构阶段才 close，
        // 普通函数内 static 会先于它被销毁，导致堆损坏。
        static auto* t = new std::map<int64_t, std::shared_ptr<LuaStateWrap>>();
        return *t;
    }
    inline std::mutex& lua_mtx() {
        static auto* m = new std::mutex();
        return *m;
    }
    inline int64_t lua_next_handle() {
        static int64_t id = 1;
        return ++id;
    }
}

static vox::LuaStateWrap* lua_get(int64_t handle) {
    std::lock_guard<std::mutex> lk(vox::lua_mtx());
    auto it = vox::lua_table().find(handle);
    if (it == vox::lua_table().end() || !it->second || !it->second->L) {
        throw vox::Exception("LuaException", "invalid LuaState handle");
    }
    return it->second.get();
}

static std::string lua_pop_error(lua_State* L) {
    const char* msg = lua_tostring(L, -1);
    std::string s = msg ? msg : "unknown Lua error";
    lua_pop(L, 1);
    return s;
}

static void lua_throw(lua_State* L, const std::string& prefix) {
    throw vox::Exception("LuaException", prefix + ": " + lua_pop_error(L));
}

static void lua_load(lua_State* L, const vox::String& code, const vox::String& chunk) {
    if (luaL_loadbufferx(L, code.raw().c_str(), code.raw().size(),
                         chunk.raw().c_str(), "t") != LUA_OK) {
        lua_throw(L, "compile error");
    }
}

// eval* 接受的是“表达式”，内部自动补 `return`，与 lupa.eval 的直觉一致。
static void lua_load_expr(lua_State* L, const vox::String& code, const vox::String& chunk) {
    std::string source = "return " + code.raw();
    if (luaL_loadbufferx(L, source.c_str(), source.size(),
                         chunk.raw().c_str(), "t") != LUA_OK) {
        lua_throw(L, "compile error");
    }
}

static void lua_exec_impl(lua_State* L, const vox::String& code, const vox::String& chunk) {
    lua_load(L, code, chunk);
    if (lua_pcall(L, 0, 0, 0) != LUA_OK) {
        lua_throw(L, "runtime error");
    }
}

static int64_t lua_eval_int_impl(lua_State* L, const vox::String& code, const vox::String& chunk) {
    lua_load_expr(L, code, chunk);
    if (lua_pcall(L, 0, 1, 0) != LUA_OK) lua_throw(L, "runtime error");
    int isnum = 0;
    lua_Integer v = lua_tointegerx(L, -1, &isnum);
    lua_pop(L, 1);
    if (!isnum) throw vox::Exception("LuaException", "result is not an integer");
    return static_cast<int64_t>(v);
}

static double lua_eval_double_impl(lua_State* L, const vox::String& code, const vox::String& chunk) {
    lua_load_expr(L, code, chunk);
    if (lua_pcall(L, 0, 1, 0) != LUA_OK) lua_throw(L, "runtime error");
    int isnum = 0;
    lua_Number v = lua_tonumberx(L, -1, &isnum);
    lua_pop(L, 1);
    if (!isnum) throw vox::Exception("LuaException", "result is not a number");
    return static_cast<double>(v);
}

static bool lua_eval_bool_impl(lua_State* L, const vox::String& code, const vox::String& chunk) {
    lua_load_expr(L, code, chunk);
    if (lua_pcall(L, 0, 1, 0) != LUA_OK) lua_throw(L, "runtime error");
    bool v = lua_toboolean(L, -1) != 0;
    lua_pop(L, 1);
    return v;
}

static vox::String lua_eval_string_impl(lua_State* L, const vox::String& code, const vox::String& chunk) {
    lua_load_expr(L, code, chunk);
    if (lua_pcall(L, 0, 1, 0) != LUA_OK) lua_throw(L, "runtime error");

    size_t len = 0;
    const char* s = luaL_tolstring(L, -1, &len);
    std::string result = s ? std::string(s, len) : std::string();
    lua_pop(L, 2); // result + tostring value
    return vox::String(result);
}

static vox::Any lua_to_any(lua_State* L, int idx) {
    if (lua_isnil(L, idx)) return vox::Any();
    if (lua_isboolean(L, idx)) return vox::Any(lua_toboolean(L, idx) != 0);
    if (lua_isinteger(L, idx)) return vox::Any(static_cast<int64_t>(lua_tointeger(L, idx)));
    if (lua_isnumber(L, idx)) return vox::Any(static_cast<double>(lua_tonumber(L, idx)));
    if (lua_isstring(L, idx)) {
        size_t len = 0;
        const char* s = lua_tolstring(L, idx, &len);
        return vox::Any(vox::String(s ? std::string(s, len) : std::string()));
    }
    // Tables/functions/userdata are not auto-marshalled yet.
    return vox::Any();
}

static void any_to_lua(lua_State* L, const vox::Any& v) {
    if (v.isNull()) { lua_pushnil(L); return; }
    if (v.is<bool>()) { lua_pushboolean(L, *v.try_cast<bool>() ? 1 : 0); return; }
    if (v.is<int>()) { lua_pushinteger(L, *v.try_cast<int>()); return; }
    if (v.is<int64_t>()) { lua_pushinteger(L, static_cast<lua_Integer>(*v.try_cast<int64_t>())); return; }
    if (v.is<double>()) { lua_pushnumber(L, *v.try_cast<double>()); return; }
    if (v.is<vox::String>()) {
        const vox::String& s = *v.try_cast<vox::String>();
        lua_pushlstring(L, s.raw().data(), s.raw().size());
        return;
    }
    // Fallback: expose the Vox value as its string form.
    vox::String s = v.toString();
    lua_pushlstring(L, s.raw().data(), s.raw().size());
}

static vox::Any invoke_any(const vox::Any& fn, const std::vector<vox::Any>& args) {
    switch (args.size()) {
        case 0: return fn._call_();
        case 1: return fn._call_(args[0]);
        case 2: return fn._call_(args[0], args[1]);
        case 3: return fn._call_(args[0], args[1], args[2]);
        case 4: return fn._call_(args[0], args[1], args[2], args[3]);
        default: return vox::Any();
    }
}

// ---- Lua userdata objects ------------------------------------------------

static int lua_userdata_index(lua_State* L) {
    auto* data = *static_cast<vox::LuaUserdataData**>(lua_touserdata(L, 1));
    if (!data) { lua_pushnil(L); return 1; }

    const char* key = lua_tostring(L, 2);
    if (!key) { lua_pushnil(L); return 1; }

    std::string name(key);
    auto mit = data->methods.find(name);
    if (mit != data->methods.end()) {
        // Bind the method to this userdata. The receiver is passed as self
        // by Lua's `obj:method(...)` syntax, so skip it in the callback.
        lua_pushlightuserdata(L, data);
        lua_pushstring(L, key);
        lua_pushcclosure(L, [](lua_State* L2) -> int {
            auto* d = static_cast<vox::LuaUserdataData*>(lua_touserdata(L2, lua_upvalueindex(1)));
            const char* k = lua_tostring(L2, lua_upvalueindex(2));
            if (!d || !k) return luaL_error(L2, "invalid Vox userdata method");
            auto it = d->methods.find(k);
            if (it == d->methods.end()) return luaL_error(L2, "method disappeared");
            try {
                std::vector<vox::Any> args;
                int n = lua_gettop(L2);
                for (int i = 2; i <= n; ++i) args.push_back(lua_to_any(L2, i));
                vox::Any result = invoke_any(it->second, args);
                any_to_lua(L2, result);
                return 1;
            } catch (const std::exception& e) {
                return luaL_error(L2, "Vox method error: %s", e.what());
            } catch (...) {
                return luaL_error(L2, "Vox method error");
            }
        }, 2);
        return 1;
    }

    auto fit = data->fields.find(name);
    if (fit != data->fields.end()) {
        any_to_lua(L, fit->second);
        return 1;
    }
    lua_pushnil(L);
    return 1;
}

static int lua_userdata_newindex(lua_State* L) {
    auto* data = *static_cast<vox::LuaUserdataData**>(lua_touserdata(L, 1));
    if (!data) return luaL_error(L, "invalid Vox userdata");
    const char* key = lua_tostring(L, 2);
    if (!key) return luaL_error(L, "Vox userdata field name must be a string");
    data->fields[std::string(key)] = lua_to_any(L, 3);
    return 0;
}

static int lua_userdata_tostring(lua_State* L) {
    auto* data = *static_cast<vox::LuaUserdataData**>(lua_touserdata(L, 1));
    std::string s = data ? ("VoxUserdata<" + data->typeName + ">") : "VoxUserdata";
    lua_pushlstring(L, s.data(), s.size());
    return 1;
}

static void lua_push_userdata(lua_State* L, vox::LuaUserdataData* data) {
    void* mem = lua_newuserdatauv(L, sizeof(vox::LuaUserdataData*), 0);
    *static_cast<vox::LuaUserdataData**>(mem) = data;

    if (luaL_newmetatable(L, "VoxUserdata")) {
        lua_pushcfunction(L, lua_userdata_index);
        lua_setfield(L, -2, "__index");
        lua_pushcfunction(L, lua_userdata_newindex);
        lua_setfield(L, -2, "__newindex");
        lua_pushcfunction(L, lua_userdata_tostring);
        lua_setfield(L, -2, "__tostring");
    }
    lua_setmetatable(L, -2);
}

static int lua_vox_callback(lua_State* L) {
    auto* wrap = static_cast<vox::LuaStateWrap*>(lua_touserdata(L, lua_upvalueindex(1)));
    int idx = static_cast<int>(lua_tointeger(L, lua_upvalueindex(2)));
    try {
        if (!wrap || idx < 0 || idx >= static_cast<int>(wrap->callbacks.size())) {
            return luaL_error(L, "invalid Vox callback");
        }
        std::vector<vox::Any> args;
        int n = lua_gettop(L);
        args.reserve(n);
        for (int i = 1; i <= n; ++i) {
            args.push_back(lua_to_any(L, i));
        }
        vox::Any result = invoke_any(wrap->callbacks[idx], args);
        any_to_lua(L, result);
        return 1;
    } catch (const std::exception& e) {
        return luaL_error(L, "Vox callback error: %s", e.what());
    } catch (...) {
        return luaL_error(L, "Vox callback error");
    }
}

static void lua_push_vox_callback(lua_State* L, vox::LuaStateWrap* wrap, int idx) {
    lua_pushlightuserdata(L, wrap);
    lua_pushinteger(L, idx);
    lua_pushcclosure(L, lua_vox_callback, 2);
}

static void lua_push_table(lua_State* L, const vox::String& name);

inline void vox_lua_set_global_function(int64_t handle, vox::String name, vox::Any fn) {
    vox::LuaStateWrap* wrap = lua_get(handle);
    lua_State* L = wrap->L;
    int idx = static_cast<int>(wrap->callbacks.size());
    wrap->callbacks.push_back(std::move(fn));
    lua_push_vox_callback(L, wrap, idx);
    lua_setglobal(L, name.raw().c_str());
}

inline void vox_lua_set_table_function(int64_t handle, vox::String table, vox::String key, vox::Any fn) {
    vox::LuaStateWrap* wrap = lua_get(handle);
    lua_State* L = wrap->L;
    lua_push_table(L, table);
    int idx = static_cast<int>(wrap->callbacks.size());
    wrap->callbacks.push_back(std::move(fn));
    lua_push_vox_callback(L, wrap, idx);
    lua_setfield(L, -2, key.raw().c_str());
    lua_pop(L, 1);
}

inline int64_t vox_lua_userdata_new(int64_t handle, vox::String typeName) {
    vox::LuaStateWrap* wrap = lua_get(handle);
    auto data = std::make_shared<vox::LuaUserdataData>();
    data->typeName = typeName.raw();
    int64_t id = static_cast<int64_t>(wrap->userdata.size());
    wrap->userdata.push_back(std::move(data));
    return id;
}

static vox::LuaUserdataData* lua_userdata_get(int64_t handle, int64_t id) {
    vox::LuaStateWrap* wrap = lua_get(handle);
    if (id < 0 || id >= static_cast<int64_t>(wrap->userdata.size()) || !wrap->userdata[id]) {
        throw vox::Exception("LuaException", "invalid Vox userdata handle");
    }
    return wrap->userdata[id].get();
}

inline void vox_lua_set_global_userdata(int64_t handle, int64_t id, vox::String name) {
    vox::LuaStateWrap* wrap = lua_get(handle);
    lua_State* L = wrap->L;
    lua_push_userdata(L, lua_userdata_get(handle, id));
    lua_setglobal(L, name.raw().c_str());
}

inline void vox_lua_userdata_set_string(int64_t handle, int64_t id, vox::String key, vox::String value) {
    lua_userdata_get(handle, id)->fields[key.raw()] = vox::Any(value);
}
inline void vox_lua_userdata_set_int(int64_t handle, int64_t id, vox::String key, int64_t value) {
    lua_userdata_get(handle, id)->fields[key.raw()] = vox::Any(value);
}
inline void vox_lua_userdata_set_double(int64_t handle, int64_t id, vox::String key, double value) {
    lua_userdata_get(handle, id)->fields[key.raw()] = vox::Any(value);
}
inline void vox_lua_userdata_set_bool(int64_t handle, int64_t id, vox::String key, bool value) {
    lua_userdata_get(handle, id)->fields[key.raw()] = vox::Any(value);
}
inline void vox_lua_userdata_set_function(int64_t handle, int64_t id, vox::String key, vox::Any fn) {
    lua_userdata_get(handle, id)->methods[key.raw()] = std::move(fn);
}

inline vox::String vox_lua_userdata_get_string(int64_t handle, int64_t id, vox::String key) {
    auto* data = lua_userdata_get(handle, id);
    auto it = data->fields.find(key.raw());
    if (it == data->fields.end()) return vox::String("");
    return it->second.toString();
}
inline int64_t vox_lua_userdata_get_int(int64_t handle, int64_t id, vox::String key) {
    auto* data = lua_userdata_get(handle, id);
    auto it = data->fields.find(key.raw());
    if (it == data->fields.end()) return 0;
    return vox::Any::castAnyTo<int64_t>(it->second);
}
inline double vox_lua_userdata_get_double(int64_t handle, int64_t id, vox::String key) {
    auto* data = lua_userdata_get(handle, id);
    auto it = data->fields.find(key.raw());
    if (it == data->fields.end()) return 0.0;
    return vox::Any::castAnyTo<double>(it->second);
}
inline bool vox_lua_userdata_get_bool(int64_t handle, int64_t id, vox::String key) {
    auto* data = lua_userdata_get(handle, id);
    auto it = data->fields.find(key.raw());
    if (it == data->fields.end()) return false;
    return vox::Any::castAnyTo<bool>(it->second);
}

inline int64_t vox_lua_new() {
    lua_State* L = luaL_newstate();
    if (!L) return 0;
    auto wrap = std::make_shared<vox::LuaStateWrap>();
    wrap->L = L;
    std::lock_guard<std::mutex> lk(vox::lua_mtx());
    int64_t h = vox::lua_next_handle();
    vox::lua_table()[h] = std::move(wrap);
    return h;
}

inline void vox_lua_close(int64_t handle) {
    std::shared_ptr<vox::LuaStateWrap> wrap;
    {
        std::lock_guard<std::mutex> lk(vox::lua_mtx());
        auto it = vox::lua_table().find(handle);
        if (it == vox::lua_table().end()) return;
        wrap = it->second;
        vox::lua_table().erase(it);
    }
    if (wrap && wrap->L) {
        lua_close(wrap->L);
        wrap->L = nullptr;
    }
}

inline void vox_lua_openlibs(int64_t handle) {
    lua_State* L = lua_get(handle)->L;
    luaL_openlibs(L);
}

inline vox::String vox_lua_version() {
    return vox::String(LUA_VERSION);
}

inline void vox_lua_exec(int64_t handle, vox::String code, vox::String chunk) {
    lua_State* L = lua_get(handle)->L;
    lua_exec_impl(L, code, chunk);
}

inline vox::String vox_lua_eval_string(int64_t handle, vox::String code, vox::String chunk) {
    return lua_eval_string_impl(lua_get(handle)->L, code, chunk);
}
inline int64_t vox_lua_eval_int(int64_t handle, vox::String code, vox::String chunk) {
    return lua_eval_int_impl(lua_get(handle)->L, code, chunk);
}
inline double vox_lua_eval_double(int64_t handle, vox::String code, vox::String chunk) {
    return lua_eval_double_impl(lua_get(handle)->L, code, chunk);
}
inline bool vox_lua_eval_bool(int64_t handle, vox::String code, vox::String chunk) {
    return lua_eval_bool_impl(lua_get(handle)->L, code, chunk);
}

inline void vox_lua_set_global_int(int64_t handle, vox::String name, int64_t value) {
    lua_State* L = lua_get(handle)->L;
    lua_pushinteger(L, static_cast<lua_Integer>(value));
    lua_setglobal(L, name.raw().c_str());
}
inline void vox_lua_set_global_double(int64_t handle, vox::String name, double value) {
    lua_State* L = lua_get(handle)->L;
    lua_pushnumber(L, static_cast<lua_Number>(value));
    lua_setglobal(L, name.raw().c_str());
}
inline void vox_lua_set_global_bool(int64_t handle, vox::String name, bool value) {
    lua_State* L = lua_get(handle)->L;
    lua_pushboolean(L, value ? 1 : 0);
    lua_setglobal(L, name.raw().c_str());
}
inline void vox_lua_set_global_string(int64_t handle, vox::String name, vox::String value) {
    lua_State* L = lua_get(handle)->L;
    lua_pushlstring(L, value.raw().data(), value.raw().size());
    lua_setglobal(L, name.raw().c_str());
}
inline void vox_lua_set_global_nil(int64_t handle, vox::String name) {
    lua_State* L = lua_get(handle)->L;
    lua_pushnil(L);
    lua_setglobal(L, name.raw().c_str());
}

inline bool vox_lua_has_global(int64_t handle, vox::String name) {
    lua_State* L = lua_get(handle)->L;
    lua_getglobal(L, name.raw().c_str());
    bool ok = !lua_isnil(L, -1);
    lua_pop(L, 1);
    return ok;
}

inline int64_t vox_lua_get_global_int(int64_t handle, vox::String name) {
    lua_State* L = lua_get(handle)->L;
    lua_getglobal(L, name.raw().c_str());
    int isnum = 0;
    lua_Integer v = lua_tointegerx(L, -1, &isnum);
    lua_pop(L, 1);
    if (!isnum) throw vox::Exception("LuaException", "global '" + name.raw() + "' is not an integer");
    return static_cast<int64_t>(v);
}
inline double vox_lua_get_global_double(int64_t handle, vox::String name) {
    lua_State* L = lua_get(handle)->L;
    lua_getglobal(L, name.raw().c_str());
    int isnum = 0;
    lua_Number v = lua_tonumberx(L, -1, &isnum);
    lua_pop(L, 1);
    if (!isnum) throw vox::Exception("LuaException", "global '" + name.raw() + "' is not a number");
    return static_cast<double>(v);
}
inline bool vox_lua_get_global_bool(int64_t handle, vox::String name) {
    lua_State* L = lua_get(handle)->L;
    lua_getglobal(L, name.raw().c_str());
    bool v = lua_toboolean(L, -1) != 0;
    lua_pop(L, 1);
    return v;
}
inline vox::String vox_lua_get_global_string(int64_t handle, vox::String name) {
    lua_State* L = lua_get(handle)->L;
    lua_getglobal(L, name.raw().c_str());
    size_t len = 0;
    const char* s = luaL_tolstring(L, -1, &len);
    std::string result = s ? std::string(s, len) : std::string();
    lua_pop(L, 2);
    return vox::String(result);
}

static void lua_push_table(lua_State* L, const vox::String& name) {
    lua_getglobal(L, name.raw().c_str());
    if (!lua_istable(L, -1)) {
        lua_pop(L, 1);
        throw vox::Exception("LuaException", "'" + name.raw() + "' is not a table");
    }
}

inline vox::String vox_lua_get_table_string(int64_t handle, vox::String table, vox::String key) {
    lua_State* L = lua_get(handle)->L;
    lua_push_table(L, table);
    lua_getfield(L, -1, key.raw().c_str());
    size_t len = 0;
    const char* s = luaL_tolstring(L, -1, &len);
    std::string result = s ? std::string(s, len) : std::string();
    lua_pop(L, 3);
    return vox::String(result);
}
inline int64_t vox_lua_get_table_int(int64_t handle, vox::String table, vox::String key) {
    lua_State* L = lua_get(handle)->L;
    lua_push_table(L, table);
    lua_getfield(L, -1, key.raw().c_str());
    int isnum = 0;
    lua_Integer v = lua_tointegerx(L, -1, &isnum);
    lua_pop(L, 2);
    if (!isnum) throw vox::Exception("LuaException", "table field '" + key.raw() + "' is not an integer");
    return static_cast<int64_t>(v);
}
inline double vox_lua_get_table_double(int64_t handle, vox::String table, vox::String key) {
    lua_State* L = lua_get(handle)->L;
    lua_push_table(L, table);
    lua_getfield(L, -1, key.raw().c_str());
    int isnum = 0;
    lua_Number v = lua_tonumberx(L, -1, &isnum);
    lua_pop(L, 2);
    if (!isnum) throw vox::Exception("LuaException", "table field '" + key.raw() + "' is not a number");
    return static_cast<double>(v);
}
inline bool vox_lua_get_table_bool(int64_t handle, vox::String table, vox::String key) {
    lua_State* L = lua_get(handle)->L;
    lua_push_table(L, table);
    lua_getfield(L, -1, key.raw().c_str());
    bool v = lua_toboolean(L, -1) != 0;
    lua_pop(L, 2);
    return v;
}
inline void vox_lua_set_table_string(int64_t handle, vox::String table, vox::String key, vox::String value) {
    lua_State* L = lua_get(handle)->L;
    lua_push_table(L, table);
    lua_pushlstring(L, value.raw().data(), value.raw().size());
    lua_setfield(L, -2, key.raw().c_str());
    lua_pop(L, 1);
}
inline void vox_lua_set_table_int(int64_t handle, vox::String table, vox::String key, int64_t value) {
    lua_State* L = lua_get(handle)->L;
    lua_push_table(L, table);
    lua_pushinteger(L, static_cast<lua_Integer>(value));
    lua_setfield(L, -2, key.raw().c_str());
    lua_pop(L, 1);
}
inline void vox_lua_set_table_double(int64_t handle, vox::String table, vox::String key, double value) {
    lua_State* L = lua_get(handle)->L;
    lua_push_table(L, table);
    lua_pushnumber(L, static_cast<lua_Number>(value));
    lua_setfield(L, -2, key.raw().c_str());
    lua_pop(L, 1);
}
inline void vox_lua_set_table_bool(int64_t handle, vox::String table, vox::String key, bool value) {
    lua_State* L = lua_get(handle)->L;
    lua_push_table(L, table);
    lua_pushboolean(L, value ? 1 : 0);
    lua_setfield(L, -2, key.raw().c_str());
    lua_pop(L, 1);
}

static void lua_call_string_impl(lua_State* L, const vox::String& fn,
                                 const vox::List<vox::String>& args,
                                 vox::String& out) {
    lua_getglobal(L, fn.raw().c_str());
    if (!lua_isfunction(L, -1)) {
        lua_pop(L, 1);
        throw vox::Exception("LuaException", "global '" + fn.raw() + "' is not a function");
    }
    for (int i = 0; i < args.size(); ++i) {
        lua_pushlstring(L, args[i].raw().data(), args[i].raw().size());
    }
    if (lua_pcall(L, args.size(), 1, 0) != LUA_OK) lua_throw(L, "call error");
    size_t len = 0;
    const char* s = luaL_tolstring(L, -1, &len);
    out = vox::String(s ? std::string(s, len) : std::string());
    lua_pop(L, 2);
}

inline vox::String vox_lua_call_string(int64_t handle, vox::String fn, vox::List<vox::String> args) {
    vox::String out;
    lua_call_string_impl(lua_get(handle)->L, fn, args, out);
    return out;
}
inline int64_t vox_lua_call_int(int64_t handle, vox::String fn, vox::List<vox::String> args) {
    lua_State* L = lua_get(handle)->L;
    lua_getglobal(L, fn.raw().c_str());
    if (!lua_isfunction(L, -1)) {
        lua_pop(L, 1);
        throw vox::Exception("LuaException", "global '" + fn.raw() + "' is not a function");
    }
    for (int i = 0; i < args.size(); ++i) lua_pushlstring(L, args[i].raw().data(), args[i].raw().size());
    if (lua_pcall(L, args.size(), 1, 0) != LUA_OK) lua_throw(L, "call error");
    int isnum = 0;
    lua_Integer v = lua_tointegerx(L, -1, &isnum);
    lua_pop(L, 1);
    if (!isnum) throw vox::Exception("LuaException", "function '" + fn.raw() + "' did not return an integer");
    return static_cast<int64_t>(v);
}
inline double vox_lua_call_double(int64_t handle, vox::String fn, vox::List<vox::String> args) {
    lua_State* L = lua_get(handle)->L;
    lua_getglobal(L, fn.raw().c_str());
    if (!lua_isfunction(L, -1)) {
        lua_pop(L, 1);
        throw vox::Exception("LuaException", "global '" + fn.raw() + "' is not a function");
    }
    for (int i = 0; i < args.size(); ++i) lua_pushlstring(L, args[i].raw().data(), args[i].raw().size());
    if (lua_pcall(L, args.size(), 1, 0) != LUA_OK) lua_throw(L, "call error");
    int isnum = 0;
    lua_Number v = lua_tonumberx(L, -1, &isnum);
    lua_pop(L, 1);
    if (!isnum) throw vox::Exception("LuaException", "function '" + fn.raw() + "' did not return a number");
    return static_cast<double>(v);
}

inline bool vox_lua_call_bool(int64_t handle, vox::String fn, vox::List<vox::String> args) {
    lua_State* L = lua_get(handle)->L;
    lua_getglobal(L, fn.raw().c_str());
    if (!lua_isfunction(L, -1)) {
        lua_pop(L, 1);
        throw vox::Exception("LuaException", "global '" + fn.raw() + "' is not a function");
    }
    for (int i = 0; i < args.size(); ++i) lua_pushlstring(L, args[i].raw().data(), args[i].raw().size());
    if (lua_pcall(L, args.size(), 1, 0) != LUA_OK) lua_throw(L, "call error");
    bool v = lua_toboolean(L, -1) != 0;
    lua_pop(L, 1);
    return v;
}
