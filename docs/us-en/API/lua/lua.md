# Lua Embedded Runtime (lua)

`Code.lua` embeds Lua 5.4 in Vox and provides a small lupa-style bridge: create a Lua state, run scripts, read/write globals, access fields of global tables, and call Lua functions.

It is packaged like a third-party library:

```text
Lib/Code/lua/
├─ _init_.v      # Vox module
└─ luaFor.cpp    # Vox ↔ Lua C API bridge
Lib/Code/vendor/lua/
├─ include/      # Lua 5.4 headers
├─ src/          # Lua 5.4 sources (for rebuilding the static library)
└─ lib/liblua.a  # Windows/MinGW build; Linux/macOS use vendor/cross/<target>/lib/liblua.a
```

> This is a third-party-style integration: the compiler has no special Lua logic; `Code.lua` is just a normal Vox module plus a C++ binding.

## Quick Start

```vox
using Code;
using Code.lua;

lua.LuaState lua = new lua.LuaState();   // opens the standard libraries

lua.exec("x = 20; name = 'Lua'");
Debug.log(lua.getGlobalInt("x"));        // 20
Debug.log(lua.getGlobalString("name"));  // Lua

Debug.log(lua.evalString("'hello ' .. name")); // hello Lua
Debug.log(lua.evalInt("20 + 22"));             // 42

lua.setGlobal("fromVox", "hello from Vox");
Debug.log(lua.evalString("fromVox"));          // hello from Vox
```

`eval*` takes a **Lua expression** and prepends `return` internally; `exec` takes complete statements/blocks.

## `lua.LuaState`

| Member | Description |
|---|---|
| `new lua.LuaState()` | Creates a state and calls `luaL_openlibs` |
| `version()` | Returns `Lua 5.4` |
| `openLibs()` | Opens the standard libraries again (rarely needed) |
| `newUserdata(typeName)` | Creates a developer-defined Lua userdata |
| `exec(code, chunkName="<vox>")` | Runs Lua code; throws `LuaException` on failure |
| `evalString(code)` / `eval(code)` | Evaluates an expression as a string |
| `evalInt(code)` | Evaluates an expression as an integer |
| `evalDouble(code)` | Evaluates an expression as a double |
| `evalBool(code)` | Evaluates an expression as a bool |

### Globals

| Method | Description |
|---|---|
| `setGlobal(name, value)` | Sets a string global |
| `setGlobalString` / `setGlobalInt` / `setGlobalDouble` / `setGlobalBool` | Explicit typed variants |
| `setGlobalFunction(name, fn)` | Exposes a Vox lambda/function as a Lua global |
| `setTableFunction(table, key, fn)` | Exposes a Vox lambda as a Lua table field |
| `setGlobalNil(name)` | Removes a global |
| `hasGlobal(name)` | Whether it exists and is not nil |
| `getGlobalString` / `getGlobalInt` / `getGlobalDouble` / `getGlobalBool` | Typed reads |

### Global Tables

```vox
lua.exec("config = {name = 'vox-lua', version = 54}");
Debug.log(lua.getTableString("config", "name")); // vox-lua
Debug.log(lua.getTableInt("config", "version")); // 54

lua.setTableString("config", "author", "Vox");
```

`getTableString/Int/Double/Bool` and matching `setTable*` methods are available.

### Calling Lua Functions

```vox
lua.exec("function add(a, b) return tonumber(a) + tonumber(b) end");

int sum = lua.callInt("add", ["20", "22"]); // 42
```

Arguments are currently passed as strings; use `tonumber` inside Lua when you need numbers.

| Method | Returns |
|---|---|
| `callString(fn, args)` | `string` |
| `callInt(fn, args)` | `int64` |
| `callDouble(fn, args)` | `double` |
| `callBool(fn, args)` | `bool` |

## Exposing Vox Functions / Classes to Lua

Use `setGlobalFunction` to expose a Vox lambda as a Lua global:

```vox
lua.setGlobalFunction("doubleIt", (x) => x * 2);
Debug.log(lua.evalInt("doubleIt(21)")); // 42

lua.setGlobalFunction("greet", (who) => "Hello, " + who);
Debug.log(lua.evalString("greet('Vox')")); // Hello, Vox
```

You can also attach it to a Lua table field:

```vox
lua.exec("config = {}");
lua.setTableFunction("config", "label", () => "from Vox");
Debug.log(lua.evalString("config.label()"));
```

### Using a Vox Class from Lua

Vox has no runtime reflection yet, so a class cannot be converted into a Lua userdata automatically. Wrap the **instance methods as closures**:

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

Direct field/method access like lupa would require compiler-level reflection or a userdata description, which is a larger feature.

## Injecting Lua Userdata

If you do not want reflection, create developer-defined Lua userdata explicitly:

```vox
lua.LuaUserdata obj = lua.newUserdata("Counter");

obj.setInt("n", 0);
obj.setString("label", "counter");

obj.setFunction("inc", () => {
    obj.setInt("n", obj.getInt("n") + 1);
});

obj.setGlobal("counter");
```

From Lua, fields and methods work directly:

```lua
counter.n = counter.n + 1
counter:inc()
counter:inc()
```

Back in Vox:

```vox
Debug.log(obj.getInt("n")); // 3
```

`type(counter)` is `userdata`.

| Method | Description |
|---|---|
| `lua.newUserdata(typeName)` | Creates a userdata handle |
| `setString` / `setInt` / `setDouble` / `setBool` | Injects fields |
| `setFunction(name, fn)` | Injects a method; Lua calls `obj:method()` |
| `getString` / `getInt` / `getDouble` / `getBool` | Reads fields back |
| `setGlobal(name)` | Exposes it as a Lua global |

Notes:

- All userdata currently share one `__index` / `__newindex` metatable implementation;
- there is no automatic inheritance, custom `__gc`, or full metatable API yet;
- data is owned by the `LuaState`; handles become invalid after the state closes;
- method callbacks are Vox lambdas; Lua's `self` is skipped, so callbacks receive only explicit arguments.



## Error Handling

Lua compile/runtime errors become Vox `Exception`s:

```vox
try {
    lua.exec("error('boom')");
} catch (Exception e) {
    Debug.log("Lua error");
}
```

The state remains usable afterwards.

## Notes

1. **Arguments are strings for now**: `callInt` converts a Lua integer result; arguments are strings, so Lua should call `tonumber` when needed.
2. **Table access is field-level**: there is no full lupa-style table proxy, iteration or metatable object.
3. **Coroutines/threads**: a Lua state is not thread-safe; do not share one `LuaState` across threads.
4. **Static library platform**: `vendor/lua/lib/liblua.a` is a Windows/MinGW build; Linux and macOS targets use `vendor/cross/linux/lib/liblua.a` and `vendor/cross/macos/lib/liblua.a` respectively (built from the same Lua 5.4 sources and tested).
5. **`eval` is an expression**: `evalString("1 + 2")` works; `evalString("x = 1")` does not — use `exec`.

## Example: Lua Plugin Script

```vox
using Code;
using Code.lua;

lua.LuaState lua = new lua.LuaState();
lua.exec("function onLoad(name) return 'Hello, ' .. name end");

string message = lua.callString("onLoad", ["Vox"]);
Debug.log(message); // Hello, Vox
```
