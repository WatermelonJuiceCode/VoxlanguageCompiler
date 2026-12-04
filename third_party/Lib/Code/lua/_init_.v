/- 
# Lua (module)

Embed Lua 5.4 in a Vox program. Create a `LuaState`, run Lua code, exchange globals and call Lua functions. Think of it as a small lupa-style bridge for Vox.

# Lua（模块）

在 Vox 里嵌入 Lua 5.4：创建 `LuaState`、执行 Lua 代码、交换全局变量、调用 Lua 函数。可以把它理解成 Vox 版的 lupa 小桥接。
-/

using Code;
using luaFor;

extern {
    int64  vox_lua_new();
    void   vox_lua_close(int64 handle);
    void   vox_lua_openlibs(int64 handle);
    string vox_lua_version();

    void   vox_lua_exec(int64 handle, string code, string chunk);
    string vox_lua_eval_string(int64 handle, string code, string chunk);
    int64  vox_lua_eval_int(int64 handle, string code, string chunk);
    double vox_lua_eval_double(int64 handle, string code, string chunk);
    bool   vox_lua_eval_bool(int64 handle, string code, string chunk);

    void   vox_lua_set_global_int(int64 handle, string name, int64 value);
    void   vox_lua_set_global_double(int64 handle, string name, double value);
    void   vox_lua_set_global_bool(int64 handle, string name, bool value);
    void   vox_lua_set_global_string(int64 handle, string name, string value);
    void   vox_lua_set_global_nil(int64 handle, string name);

    bool   vox_lua_has_global(int64 handle, string name);
    int64  vox_lua_get_global_int(int64 handle, string name);
    double vox_lua_get_global_double(int64 handle, string name);
    bool   vox_lua_get_global_bool(int64 handle, string name);
    string vox_lua_get_global_string(int64 handle, string name);

    string vox_lua_get_table_string(int64 handle, string table, string key);
    int64  vox_lua_get_table_int(int64 handle, string table, string key);
    double vox_lua_get_table_double(int64 handle, string table, string key);
    bool   vox_lua_get_table_bool(int64 handle, string table, string key);

    void   vox_lua_set_table_string(int64 handle, string table, string key, string value);
    void   vox_lua_set_table_int(int64 handle, string table, string key, int64 value);
    void   vox_lua_set_table_double(int64 handle, string table, string key, double value);
    void   vox_lua_set_table_bool(int64 handle, string table, string key, bool value);

    string vox_lua_call_string(int64 handle, string fn, List<string> args);
    int64  vox_lua_call_int(int64 handle, string fn, List<string> args);
    double vox_lua_call_double(int64 handle, string fn, List<string> args);
    bool   vox_lua_call_bool(int64 handle, string fn, List<string> args);

    void   vox_lua_set_global_function(int64 handle, string name, any fn);
    void   vox_lua_set_table_function(int64 handle, string table, string key, any fn);

    int64  vox_lua_userdata_new(int64 handle, string typeName);
    void   vox_lua_set_global_userdata(int64 handle, int64 id, string name);
    void   vox_lua_userdata_set_string(int64 handle, int64 id, string key, string value);
    void   vox_lua_userdata_set_int(int64 handle, int64 id, string key, int64 value);
    void   vox_lua_userdata_set_double(int64 handle, int64 id, string key, double value);
    void   vox_lua_userdata_set_bool(int64 handle, int64 id, string key, bool value);
    void   vox_lua_userdata_set_function(int64 handle, int64 id, string key, any fn);
    string vox_lua_userdata_get_string(int64 handle, int64 id, string key);
    int64  vox_lua_userdata_get_int(int64 handle, int64 id, string key);
    double vox_lua_userdata_get_double(int64 handle, int64 id, string key);
    bool   vox_lua_userdata_get_bool(int64 handle, int64 id, string key);
}

/- 返回当前嵌入的 Lua 版本。 -/
string luaVersion() {
    return vox_lua_version();
}

/-
A developer-defined Lua userdata object. Fields and methods are injected explicitly;
no Vox reflection is involved. Lua sees it as userdata with `__index/__newindex`.
开发者定义的 Lua userdata：字段和方法需要显式注入，不依赖 Vox 反射。
-/
class LuaUserdata {
    private int64 stateHandle = 0;
    private int64 id = 0;

    /- Creates a userdata handle owned by a LuaState. / 创建一个归属于 LuaState 的 userdata 句柄。 -/
    public self _init_(int64 stateHandle, int64 id) {
        self.stateHandle = stateHandle;
        self.id = id;
    }

    /- Sets a string field. / 设置字符串字段。 -/
    public void setString(string key, string value) {
        vox_lua_userdata_set_string(self.stateHandle, self.id, key, value);
    }
    /- Sets an integer field. / 设置整数字段。 -/
    public void setInt(string key, int value) {
        vox_lua_userdata_set_int(self.stateHandle, self.id, key, value);
    }
    /- Sets an int64 field. / 设置 int64 字段。 -/
    public void setInt(string key, int64 value) {
        vox_lua_userdata_set_int(self.stateHandle, self.id, key, value);
    }
    /- Sets a double field. / 设置浮点字段。 -/
    public void setDouble(string key, double value) {
        vox_lua_userdata_set_double(self.stateHandle, self.id, key, value);
    }
    /- Sets a bool field. / 设置布尔字段。 -/
    public void setBool(string key, bool value) {
        vox_lua_userdata_set_bool(self.stateHandle, self.id, key, value);
    }
    /- Injects a Vox lambda as a method. / 注入一个 Vox lambda 作为方法。 -/
    public void setFunction(string key, any fn) {
        vox_lua_userdata_set_function(self.stateHandle, self.id, key, fn);
    }
    /- Reads back a string field set from Vox or Lua. / 读回字符串字段。 -/
    public string getString(string key) {
        return vox_lua_userdata_get_string(self.stateHandle, self.id, key);
    }
    /- Reads back an integer field. / 读回整数字段。 -/
    public int64 getInt(string key) {
        return vox_lua_userdata_get_int(self.stateHandle, self.id, key);
    }
    /- Reads back a double field. / 读回浮点字段。 -/
    public double getDouble(string key) {
        return vox_lua_userdata_get_double(self.stateHandle, self.id, key);
    }
    /- Reads back a bool field. / 读回布尔字段。 -/
    public bool getBool(string key) {
        return vox_lua_userdata_get_bool(self.stateHandle, self.id, key);
    }
    /- Exposes this userdata as a Lua global. / 把它暴露成 Lua 全局变量。 -/
    public void setGlobal(string name) {
        vox_lua_set_global_userdata(self.stateHandle, self.id, name);
    }
}

/-
A Lua 5.4 interpreter state. Standard libraries are opened automatically.
Lua 5.4 解释器状态；创建时会自动打开标准库。
-/
class LuaState {
    private int64 handle = 0;

    /-
    Creates a new Lua state and opens the standard libraries.
    创建新的 Lua 状态并打开标准库。
    -/
    public self _init_() {
        self.handle = vox_lua_new();
        if (self.handle == 0) {
            raise Exception("LuaException: cannot create Lua state");
        }
        vox_lua_openlibs(self.handle);
    }

    /-
    Closes the Lua state and frees its resources.
    关闭 Lua 状态并释放资源。
    -/
    public void _del_() {
        if (self.handle != 0) {
            vox_lua_close(self.handle);
            self.handle = 0;
        }
    }

    /- Returns the underlying Lua handle. / 返回底层 Lua 句柄。 -/
    public int64 getHandle() {
        return self.handle;
    }

    /- Returns the embedded Lua version. / 返回嵌入的 Lua 版本。 -/
    public string version() {
        return vox_lua_version();
    }

    /-
    Creates a developer-defined Lua userdata. Use setString/setInt/setFunction
    on the returned object to inject fields and methods.
    创建开发者定义的 Lua userdata，通过返回对象的 setXXX/setFunction 注入字段和方法。
    -/
    public LuaUserdata newUserdata(string typeName) {
        int64 id = vox_lua_userdata_new(self.handle, typeName);
        return new LuaUserdata(self.handle, id);
    }

    /- Opens the Lua standard libraries again; usually not needed. / 再次打开标准库；通常不需要。 -/
    public void openLibs() {
        vox_lua_openlibs(self.handle);
    }

    /- Runs a Lua chunk and discards its results. / 执行一段 Lua 代码并丢弃结果。 -/
    public void exec(string code, string chunkName="<vox>") {
        vox_lua_exec(self.handle, code, chunkName);
    }

    /- Evaluates a Lua expression and returns its string form. / 求值并返回字符串形式。 -/
    public string evalString(string code, string chunkName="<vox>") {
        return vox_lua_eval_string(self.handle, code, chunkName);
    }

    /- Evaluates a Lua expression and returns an integer. / 求值并返回整数。 -/
    public int64 evalInt(string code, string chunkName="<vox>") {
        return vox_lua_eval_int(self.handle, code, chunkName);
    }

    /- Evaluates a Lua expression and returns a double. / 求值并返回浮点数。 -/
    public double evalDouble(string code, string chunkName="<vox>") {
        return vox_lua_eval_double(self.handle, code, chunkName);
    }

    /- Evaluates a Lua expression and returns a bool. / 求值并返回布尔值。 -/
    public bool evalBool(string code, string chunkName="<vox>") {
        return vox_lua_eval_bool(self.handle, code, chunkName);
    }

    /- Alias of evalString. / evalString 的别名。 -/
    public string eval(string code, string chunkName="<vox>") {
        return self.evalString(code, chunkName);
    }

    /- Sets a global string. / 设置全局字符串。 -/
    public void setGlobal(string name, string value) {
        vox_lua_set_global_string(self.handle, name, value);
    }
    /- Sets a global string (explicit name). / 设置全局字符串（显式名称）。 -/
    public void setGlobalString(string name, string value) {
        vox_lua_set_global_string(self.handle, name, value);
    }
    /- Sets a global integer. / 设置全局整数。 -/
    public void setGlobalInt(string name, int value) {
        vox_lua_set_global_int(self.handle, name, value);
    }
    /- Sets a global int64. / 设置全局 int64。 -/
    public void setGlobalInt(string name, int64 value) {
        vox_lua_set_global_int(self.handle, name, value);
    }
    /- Sets a global double. / 设置全局浮点数。 -/
    public void setGlobalDouble(string name, double value) {
        vox_lua_set_global_double(self.handle, name, value);
    }
    /- Sets a global bool. / 设置全局布尔值。 -/
    public void setGlobalBool(string name, bool value) {
        vox_lua_set_global_bool(self.handle, name, value);
    }
    /- Removes a global. / 删除一个全局变量。 -/
    public void setGlobalNil(string name) {
        vox_lua_set_global_nil(self.handle, name);
    }

    /- Whether a global exists. / 全局变量是否存在。 -/
    public bool hasGlobal(string name) {
        return vox_lua_has_global(self.handle, name);
    }
    /- Reads a global integer. / 读取全局整数。 -/
    public int64 getGlobalInt(string name) {
        return vox_lua_get_global_int(self.handle, name);
    }
    /- Reads a global double. / 读取全局浮点数。 -/
    public double getGlobalDouble(string name) {
        return vox_lua_get_global_double(self.handle, name);
    }
    /- Reads a global bool. / 读取全局布尔值。 -/
    public bool getGlobalBool(string name) {
        return vox_lua_get_global_bool(self.handle, name);
    }
    /- Reads a global string. / 读取全局字符串。 -/
    public string getGlobalString(string name) {
        return vox_lua_get_global_string(self.handle, name);
    }

    /- Reads a string field from a global table. / 读取全局表的字符串字段。 -/
    public string getTableString(string table, string key) {
        return vox_lua_get_table_string(self.handle, table, key);
    }
    /- Reads an integer field from a global table. / 读取全局表的整数字段。 -/
    public int64 getTableInt(string table, string key) {
        return vox_lua_get_table_int(self.handle, table, key);
    }
    /- Reads a double field from a global table. / 读取全局表的浮点字段。 -/
    public double getTableDouble(string table, string key) {
        return vox_lua_get_table_double(self.handle, table, key);
    }
    /- Reads a bool field from a global table. / 读取全局表的布尔字段。 -/
    public bool getTableBool(string table, string key) {
        return vox_lua_get_table_bool(self.handle, table, key);
    }

    /- Writes a string field to a global table. / 写入全局表的字符串字段。 -/
    public void setTableString(string table, string key, string value) {
        vox_lua_set_table_string(self.handle, table, key, value);
    }
    /- Writes an integer field to a global table. / 写入全局表的整数字段。 -/
    public void setTableInt(string table, string key, int64 value) {
        vox_lua_set_table_int(self.handle, table, key, value);
    }
    /- Writes a double field to a global table. / 写入全局表的浮点字段。 -/
    public void setTableDouble(string table, string key, double value) {
        vox_lua_set_table_double(self.handle, table, key, value);
    }
    /- Writes a bool field to a global table. / 写入全局表的布尔字段。 -/
    public void setTableBool(string table, string key, bool value) {
        vox_lua_set_table_bool(self.handle, table, key, value);
    }

    /- Calls a Lua function with string arguments and returns a string. / 用字符串参数调用 Lua 函数并返回字符串。 -/
    public string callString(string fn, List<string> args) {
        return vox_lua_call_string(self.handle, fn, args);
    }
    /- Calls a Lua function with string arguments and returns an integer. / 用字符串参数调用 Lua 函数并返回整数。 -/
    public int64 callInt(string fn, List<string> args) {
        return vox_lua_call_int(self.handle, fn, args);
    }
    /- Calls a Lua function with string arguments and returns a double. / 用字符串参数调用 Lua 函数并返回浮点数。 -/
    public double callDouble(string fn, List<string> args) {
        return vox_lua_call_double(self.handle, fn, args);
    }
    /- Calls a Lua function with string arguments and returns a bool. / 用字符串参数调用 Lua 函数并返回布尔值。 -/
    public bool callBool(string fn, List<string> args) {
        return vox_lua_call_bool(self.handle, fn, args);
    }

    /-
    Exposes a Vox function/lambda to Lua as a global function.
    把一个 Vox 函数/lambda 暴露成 Lua 全局函数。
    -/
    public void setGlobalFunction(string name, any fn) {
        vox_lua_set_global_function(self.handle, name, fn);
    }

    /-
    Exposes a Vox function/lambda as a field of a global Lua table.
    把一个 Vox 函数/lambda 暴露成 Lua 全局表的字段。
    -/
    public void setTableFunction(string table, string key, any fn) {
        vox_lua_set_table_function(self.handle, table, key, fn);
    }
}
