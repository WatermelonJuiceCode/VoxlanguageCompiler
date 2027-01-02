# Lua 嵌入运行时（lua）

`Code.lua` 把 Lua 5.4 嵌入 Vox，提供类似 Python `lupa` 的基础能力：创建 Lua 状态、执行脚本、读写全局变量、访问全局表字段、调用 Lua 函数。

它由第三方库的形式提供：

```text
Lib/Code/lua/
├─ _init_.v      # Vox 模块
└─ luaFor.cpp    # Vox ↔ Lua C API 桥接
Lib/Code/vendor/lua/
├─ include/      # Lua 5.4 头文件
├─ src/          # Lua 5.4 源码（便于重建静态库）
└─ lib/liblua.a  # Windows/MinGW 构建；Linux/macOS 另用 vendor/cross/linux/lib/liblua.a 与 vendor/cross/macos/lib/liblua.a
```

> 这是“第三方库”式接入：编译器底层没有为 Lua 增加特殊逻辑，`Code.lua` 只是普通的 Vox 模块 + C++ 绑定。

## 快速开始

```vox
using Code;
using Code.lua;

lua.LuaState lua = new lua.LuaState();   // 自动打开标准库

lua.exec("x = 20; name = 'Lua'");
Debug.log(lua.getGlobalInt("x"));        // 20
Debug.log(lua.getGlobalString("name"));  // Lua

Debug.log(lua.evalString("'hello ' .. name")); // hello Lua
Debug.log(lua.evalInt("20 + 22"));             // 42

lua.setGlobal("fromVox", "hello from Vox");
Debug.log(lua.evalString("fromVox"));          // hello from Vox
```

`eval*` 接收的是 **Lua 表达式**，内部会自动补 `return`；`exec` 接收完整的 Lua 语句/代码块。

## `lua.LuaState`

| 成员 | 说明 |
|---|---|
| `new lua.LuaState()` | 创建状态并自动 `luaL_openlibs` |
| `version()` | 返回 `Lua 5.4` |
| `openLibs()` | 再次打开标准库（通常不需要） |
| `newUserdata(typeName)` | 创建开发者定义的 Lua userdata |
| `exec(code, chunkName="<vox>")` | 执行 Lua 代码；失败抛 `LuaException` |
| `evalString(code)` / `eval(code)` | 求值表达式并返回字符串 |
| `evalInt(code)` | 求值表达式并返回整数 |
| `evalDouble(code)` | 求值表达式并返回浮点数 |
| `evalBool(code)` | 求值表达式并返回布尔值 |

### 全局变量

| 方法 | 说明 |
|---|---|
| `setGlobal(name, value)` | 设置字符串全局变量 |
| `setGlobalString` / `setGlobalInt` / `setGlobalDouble` / `setGlobalBool` | 显式类型版本 |
| `setGlobalFunction(name, fn)` | 把 Vox lambda/函数暴露成 Lua 全局函数 |
| `setTableFunction(table, key, fn)` | 把 Vox lambda 挂到 Lua 表字段 |
| `setGlobalNil(name)` | 删除全局变量 |
| `hasGlobal(name)` | 是否存在且非 nil |
| `getGlobalString` / `getGlobalInt` / `getGlobalDouble` / `getGlobalBool` | 按类型读取 |

### 全局表

```vox
lua.exec("config = {name = 'vox-lua', version = 54}");
Debug.log(lua.getTableString("config", "name")); // vox-lua
Debug.log(lua.getTableInt("config", "version")); // 54

lua.setTableString("config", "author", "Vox");
```

支持 `getTableString/Int/Double/Bool` 和对应的 `setTable*`。

### 调用 Lua 函数

```vox
lua.exec("function add(a, b) return tonumber(a) + tonumber(b) end");

int sum = lua.callInt("add", ["20", "22"]); // 42
```

参数目前统一按字符串传入 Lua；需要数字时在 Lua 里用 `tonumber`。

| 方法 | 返回 |
|---|---|
| `callString(fn, args)` | `string` |
| `callInt(fn, args)` | `int64` |
| `callDouble(fn, args)` | `double` |
| `callBool(fn, args)` | `bool` |

## Vox 函数 / 类暴露给 Lua

用 `setGlobalFunction` 把一个 Vox lambda 暴露成 Lua 全局函数：

```vox
lua.setGlobalFunction("doubleIt", (x) => x * 2);
Debug.log(lua.evalInt("doubleIt(21)")); // 42

lua.setGlobalFunction("greet", (who) => "Hello, " + who);
Debug.log(lua.evalString("greet('Vox')")); // Hello, Vox
```

也可以挂到 Lua 表的字段上：

```vox
lua.exec("config = {}");
lua.setTableFunction("config", "label", () => "from Vox");
Debug.log(lua.evalString("config.label()"));
```

### Vox 类怎么给 Lua 用？

Vox 目前没有运行时反射，所以不能把一个类自动变成 Lua 的 userdata。
推荐把**实例的方法包装成闭包**：

```vox
class Counter {
    private int n = 0;
    public void inc() { self.n = self.n + 1; }
    public int get() { return self.n; }
}

Counter counter = new Counter();

lua.setGlobalFunction("inc", () => { counter.inc(); });
lua.setGlobalFunction("get", () => counter.get());

lua.exec("inc(); inc(); inc()");
Debug.log(lua.callInt("get", [])); // 3
```

如果以后要像 lupa 一样直接操作 Vox 对象字段/方法，需要在编译器层增加反射或 userdata 描述，这属于更大的特性。

## Lua userdata 注入

不想引入反射时，可以直接创建开发者定义的 Lua userdata：

```vox
lua.LuaUserdata obj = lua.newUserdata("Counter");

obj.setInt("n", 0);
obj.setString("label", "counter");

obj.setFunction("inc", () => {
    obj.setInt("n", obj.getInt("n") + 1);
});

obj.setGlobal("counter");
```

Lua 里可以直接访问字段、调用方法：

```lua
counter.n = counter.n + 1
counter:inc()
counter:inc()
```

Vox 侧读回：

```vox
Debug.log(obj.getInt("n")); // 3
```

`type(counter)` 的结果是 `userdata`。

| 方法 | 说明 |
|---|---|
| `lua.newUserdata(typeName)` | 创建 userdata 句柄 |
| `setString` / `setInt` / `setDouble` / `setBool` | 注入字段 |
| `setFunction(name, fn)` | 注入方法；Lua 用 `obj:method()` 调用 |
| `getString` / `getInt` / `getDouble` / `getBool` | 读回字段 |
| `setGlobal(name)` | 暴露成 Lua 全局变量 |

注意：

- 目前所有 userdata 共用同一套 `__index` / `__newindex` 元表逻辑；
- 没有自动继承、`__gc` 自定义或完整元表 API；
- 数据由 `LuaState` 持有，`LuaState` 关闭后句柄失效；
- 方法回调是 Vox lambda，Lua 传入 `self` 时会被跳过，回调只接收显式参数。



## 错误处理

Lua 的编译错误和运行时错误会转成 Vox 的 `Exception`：

```vox
try {
    lua.exec("error('boom')");
} catch (Exception e) {
    Debug.log("Lua error");
}
```

错误后状态仍然可用。

## 注意事项

1. **参数目前是字符串**：`callInt` 收到 Lua 返回的整数；传给 Lua 的参数是字符串，Lua 侧自行 `tonumber`。
2. **表接口只覆盖字段级读写**：没有实现 lupa 那样完整的 Lua 表代理、遍历和元表对象。
3. **协程/线程**：Lua 状态不是线程安全的；不要在多个线程同时使用同一个 `LuaState`。
4. **静态库平台**：`vendor/lua/lib/liblua.a` 是 Windows/MinGW 构建；Linux 与 macOS 目标分别使用 `vendor/cross/linux/lib/liblua.a` 和 `vendor/cross/macos/lib/liblua.a`（已由同一份 Lua 5.4 源码构建并实测）。
5. **eval 是表达式**：`evalString("1 + 2")` 可以；`evalString("x = 1")` 不行，请用 `exec`。

## 示例：Lua 插件脚本

```vox
using Code;
using Code.lua;

lua.LuaState lua = new lua.LuaState();
lua.exec("function onLoad(name) return 'Hello, ' .. name end");

string message = lua.callString("onLoad", ["Vox"]);
Debug.log(message); // Hello, Vox
```
