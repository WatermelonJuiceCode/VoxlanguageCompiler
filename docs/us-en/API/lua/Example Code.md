# lua Example Code

This page is a companion to the [lua API reference](lua.md). It covers `Code.lua`'s `LuaState`, `LuaUserdata`, and the public helper entry points in the source. Examples start with:

```vox
using Code;
using Code.lua;
```

> **Precondition**: `Code.lua` uses the Lua 5.4 static library shipped with the repository (`vendor/lua/lib/liblua.a`, currently a Windows/MinGW build). Linux/macOS archives are provided at `vendor/cross/linux/lib/liblua.a` and `vendor/cross/macos/lib/liblua.a` and were tested. `new lua.LuaState()` opens the standard libraries automatically. A `LuaState` is not thread-safe; do not use one state from multiple threads concurrently.

`exec` takes complete Lua statements or blocks. `eval*` takes a **Lua expression** and prepends `return` internally. So `lua.evalInt("20 + 22")` works, while `lua.evalString("x = 1")` does not; use `exec` for assignments.

## 1. Minimal Runnable Example

```vox
using Code;
using Code.lua;

lua.LuaState lua = new lua.LuaState();   // opens the Lua standard libraries

lua.exec("x = 20; name = 'Lua'");
Debug.log(string(lua.getGlobalInt("x")));        // 20
Debug.log(lua.getGlobalString("name"));          // Lua

Debug.log(lua.evalString("'hello ' .. name"));   // hello Lua
Debug.log(string(lua.evalInt("20 + 22")));       // 42

lua.setGlobal("fromVox", "hello from Vox");
Debug.log(lua.evalString("fromVox"));            // hello from Vox
```

## 2. Creating a `LuaState`, Version, and Standard Libraries

```vox
using Code;
using Code.lua;

lua.LuaState lua = new lua.LuaState();   // the constructor already called luaL_openlibs
Debug.log(lua.version());                // Lua 5.4
lua.openLibs();                          // opens the standard libraries again; rarely needed
Debug.log(string(lua.evalInt("6 * 7")));  // 42
```

### Two Public Helpers from the Source

The API overview does not list the following entry points, but they are public in `Lib/Code/lua/_init_.v`: `LuaState.getHandle()` returns the underlying Lua handle, and top-level `lua.luaVersion()` returns the embedded Lua version. When calling the top-level function, do not let a local variable named `lua` shadow the module prefix:

```vox
using Code;
using Code.lua;

lua.LuaState state = new lua.LuaState();   // distinct name: "lua" is the module prefix
Debug.log(lua.luaVersion());             // Lua 5.4
Debug.log(string(state.getHandle()));    // underlying int64 handle; for native bridging only
```

## 3. `exec` and `eval*`

```vox
using Code;
using Code.lua;

lua.LuaState lua = new lua.LuaState();

// exec: run complete statements; the second argument (chunkName) defaults to "<vox>"
lua.exec("answer = 6 * 7", "setup");

// evalInt / evalDouble / evalBool: evaluate an expression and return the chosen type
Debug.log(string(lua.evalInt("answer")));          // 42
Debug.log(string(lua.evalDouble("answer / 2")));   // 21
Debug.log(string(lua.evalBool("answer > 40")));    // true

// evalString: evaluate an expression and return its string form
Debug.log(lua.evalString("tostring(answer)"));     // 42

// eval: alias of evalString
Debug.log(lua.eval("'v' .. 'ox'"));                // vox
```

`evalString` / `evalInt` / `evalDouble` / `evalBool` / `eval` all accept an optional second `chunkName` argument. `exec(code, chunkName="<vox>")` throws `LuaException` on failure (catchable as `Exception`).

## 4. Globals and Vox Functions

### 4.1 Reading and Writing Globals

```vox
using Code;
using Code.lua;

lua.LuaState lua = new lua.LuaState();

// setGlobal is the string alternative
lua.setGlobal("greeting", "hello");
lua.setGlobalString("title", "Vox");      // explicit string variant
lua.setGlobalInt("count", 3);             // integer
lua.setGlobalDouble("ratio", 0.5);        // floating point
lua.setGlobalBool("enabled", true);       // bool

Debug.log(string(lua.hasGlobal("title")));        // true
Debug.log(lua.getGlobalString("title"));          // Vox
Debug.log(string(lua.getGlobalInt("count")));     // 3
Debug.log(string(lua.getGlobalDouble("ratio")));  // 0.5
Debug.log(string(lua.getGlobalBool("enabled")));  // true

lua.setGlobalNil("count");                        // remove the global
Debug.log(string(lua.hasGlobal("count")));        // false
```

`hasGlobal(name)` is `true` only when the global exists and is not `nil`. `getGlobalString` and the other typed getters return the requested type; conversion follows Lua's rules when types differ, so convert explicitly with `tostring` / `tonumber` inside Lua when in doubt.

### 4.2 Exposing Vox Lambdas to Lua

```vox
using Code;
using Code.lua;

lua.LuaState lua = new lua.LuaState();

// setGlobalFunction: expose a Vox function/lambda as a Lua global function
lua.setGlobalFunction("doubleIt", (x) => x * 2);
Debug.log(string(lua.evalInt("doubleIt(21)")));   // 42

lua.setGlobalFunction("greet", (who) => "Hello, " + who);
Debug.log(lua.evalString("greet('Vox')"));         // Hello, Vox

// setTableFunction: attach it to a field of a global table
lua.exec("config = {}");
lua.setTableFunction("config", "label", () => "from Vox");
Debug.log(lua.evalString("config.label()"));       // from Vox
```

Vox has no runtime reflection yet, so a class instance cannot automatically become Lua userdata. A common pattern is to wrap the instance's methods in closures and expose them through `setGlobalFunction` / `setTableFunction`.

## 5. Fields of Global Tables

```vox
using Code;
using Code.lua;

lua.LuaState lua = new lua.LuaState();
lua.exec("config = {name = 'vox-lua', version = 54, ratio = 0.5, enabled = true}");

// getTable*: read fields of a global table
Debug.log(lua.getTableString("config", "name"));       // vox-lua
Debug.log(string(lua.getTableInt("config", "version"))); // 54
Debug.log(string(lua.getTableDouble("config", "ratio"))); // 0.5
Debug.log(string(lua.getTableBool("config", "enabled"))); // true

// setTable*: write fields back to a global table
lua.setTableString("config", "author", "Vox");
lua.setTableInt("config", "version", 55);
lua.setTableDouble("config", "ratio", 0.75);
lua.setTableBool("config", "enabled", false);

Debug.log(lua.evalString("config.author"));           // Vox
Debug.log(string(lua.getTableInt("config", "version"))); // 55
```

The table API only covers **field-level** access (there is no full table proxy, iteration, or metatable-object API). `getTable*` reads only a top-level field of a global table, for example `getTableString("config", "author")`. For deeper nesting, extract the value inside Lua code.

## 6. Calling Lua Functions

```vox
using Code;
using Code.lua;

lua.LuaState lua = new lua.LuaState();

lua.exec("function join(a, b) return a .. '-' .. b end");
lua.exec("function add(a, b) return tonumber(a) + tonumber(b) end");
lua.exec("function half(a) return tonumber(a) / 2 end");
lua.exec("function isBig(a) return tonumber(a) > 10 end");

// Arguments are always passed to Lua as strings; use tonumber inside Lua for numbers
Debug.log(lua.callString("join", ["vox", "lua"]));   // vox-lua
Debug.log(string(lua.callInt("add", ["20", "22"]))); // 42
Debug.log(string(lua.callDouble("half", ["5"])));    // 2.5
Debug.log(string(lua.callBool("isBig", ["11"])));    // true
```

`callString` / `callInt` / `callDouble` / `callBool` all take a `List<string>` as the second argument. `callInt` returns `int64`, `callDouble` returns `double`, and `callBool` returns `bool`. Arguments are currently strings only, so convert them in Lua with `tonumber` when numbers are needed.

## 7. Lua Userdata: Explicit Fields and Methods

```vox
using Code;
using Code.lua;

lua.LuaState lua = new lua.LuaState();

// newUserdata(typeName) creates a developer-defined Lua userdata handle
lua.LuaUserdata obj = lua.newUserdata("Counter");

// Inject fields: string / integer / floating point / bool
obj.setString("label", "counter");
obj.setInt("n", 0);
obj.setDouble("weight", 1.5);
obj.setBool("enabled", true);

// Inject a method: Lua calls it as counter:inc(); the self argument is skipped
obj.setFunction("inc", () => {
    obj.setInt("n", obj.getInt("n") + 1);
});

// Expose it as a Lua global
obj.setGlobal("counter");

// From Lua, access fields and call methods directly
lua.exec("counter.n = counter.n + 1; counter:inc(); counter:inc()");

// Read fields back from Vox
Debug.log(obj.getString("label"));              // counter
Debug.log(string(obj.getInt("n")));             // 3
Debug.log(string(obj.getDouble("weight")));     // 1.5
Debug.log(string(obj.getBool("enabled")));      // true
```

Every `LuaUserdata` field and method must be injected explicitly: write with `setString` / `setInt` / `setDouble` / `setBool` / `setFunction`, read with `getString` / `getInt` / `getDouble` / `getBool`, and expose with `setGlobal(name)`. On the Lua side `type(counter)` is `userdata`. All userdata currently share one `__index` / `__newindex` metatable implementation; there is no automatic inheritance, custom `__gc`, or full metatable API. Data is owned by the `LuaState`; handles become invalid after the state closes.

## 8. Error Handling

```vox
using Code;
using Code.lua;

lua.LuaState lua = new lua.LuaState();

try {
    lua.exec("error('boom')", "error-demo");   // deliberately raise a Lua runtime error
} catch (Exception e) {
    Debug.log("the Lua error became a Vox exception");
}

// The state is still usable after the error is caught
Debug.log(string(lua.evalInt("1 + 2")));       // 3
```

Lua compile and runtime errors become Vox `Exception`s (referred to as `LuaException` by the API reference). After the error is caught, the same `LuaState` can continue evaluating. Do not use untrusted Lua code for dangerous operations; this example only calls `error('boom')` to demonstrate the exception path.

## 9. Notes

1. **Arguments are strings for now**: functions such as `callInt` convert Lua results, but arguments passed to Lua functions are all strings; use `tonumber` inside Lua.
2. **Table access is field-level**: there is no full lupa-style table proxy, iteration, or metatable object.
3. **Coroutines / threads**: a Lua state is not thread-safe; do not share one `LuaState` across threads concurrently.
4. **Static library platform**: `vendor/lua/lib/liblua.a` is a Windows/MinGW build; Linux and macOS targets use `vendor/cross/linux/lib/liblua.a` and `vendor/cross/macos/lib/liblua.a` respectively (built from the same Lua 5.4 sources and tested).
5. **`eval` is an expression**: `evalString("1 + 2")` works; `evalString("x = 1")` does not — use `exec`.
6. **No Vox class reflection**: Vox objects do not automatically become userdata; expose methods through closures or inject explicitly with `newUserdata`.
7. **`LuaState` lifetime**: standard libraries are opened at construction; closing releases the state (handled by `_del_`). `LuaUserdata` handles belong to their `LuaState` and must not be used after it closes.
8. **Name shadowing**: in `lua.LuaState lua = ...` the local variable `lua` shadows the module prefix, so `lua.luaVersion()` would be parsed as an object method. Use a different state variable name (such as `state`) when calling the top-level `luaVersion`.

## 10. Coverage Check

`Code.lua` exposes no public constants. The table lists every method in the existing API documentation plus the public helpers found in the source. Every method name appears in a `vox` code block:

| Class / group | Methods / entry points covered | Example sections |
|---|---|---|
| `LuaState` creation and lifetime | `new lua.LuaState()`, `version`, `openLibs`, `newUserdata` | 1, 2, 5, 7 |
| Execution and evaluation | `exec`, `evalString`, `eval`, `evalInt`, `evalDouble`, `evalBool` | 1, 2, 3, 4, 5, 6, 7, 8 |
| Global writes and removal | `setGlobal`, `setGlobalString`, `setGlobalInt`, `setGlobalDouble`, `setGlobalBool`, `setGlobalNil` | 1, 4.1 |
| Global queries and reads | `hasGlobal`, `getGlobalString`, `getGlobalInt`, `getGlobalDouble`, `getGlobalBool` | 1, 4.1 |
| Global functions | `setGlobalFunction`, `setTableFunction` | 4.2 |
| Global table reads | `getTableString`, `getTableInt`, `getTableDouble`, `getTableBool` | 5 |
| Global table writes | `setTableString`, `setTableInt`, `setTableDouble`, `setTableBool` | 5 |
| Calling Lua functions | `callString`, `callInt`, `callDouble`, `callBool` | 6 |
| `LuaUserdata` writes | `setString`, `setInt` (`int` / `int64` overloads), `setDouble`, `setBool`, `setFunction`, `setGlobal` | 7 |
| `LuaUserdata` reads | `getString`, `getInt`, `getDouble`, `getBool` | 7 |
| Public helpers from the source | `LuaState.getHandle`, top-level `lua.luaVersion` | 2 |

## Summary

Typical workflow:

1. Create a state with `new lua.LuaState()` (standard libraries open automatically).
2. Use `exec` to load scripts and define functions/tables; use `evalString` / `evalInt` / `evalDouble` / `evalBool` / `eval` to evaluate expressions.
3. Exchange variables with `setGlobal*` / `getGlobal*`, test existence with `hasGlobal`, and expose Vox callbacks with `setGlobalFunction` / `setTableFunction`.
4. Use `getTable*` / `setTable*` for field-level access to global tables.
5. Call Lua functions with `callString` / `callInt` / `callDouble` / `callBool`; remember arguments are strings.
6. When Lua must access a custom object, create userdata with `newUserdata` and inject fields/methods with `set*` / `setFunction`; alternatively wrap Vox instance methods as closures and expose them to Lua.

Choosing methods: run statements with `exec`, evaluate expressions with `eval*`; read with the typed `getGlobal*` / `getTable*`, write with the matching `setGlobal*` / `setTable*`; use `setGlobal` as the string shortcut; bridge functions with `setGlobalFunction` / `setTableFunction`; use `LuaUserdata` for structured objects. When the type is uncertain, convert inside Lua with `tostring` / `tonumber`.

Notes: arguments are strings for now; table access is field-level only; `LuaState` is not thread-safe; Linux/macOS liblua.a archives are also provided and tested; `eval*` takes expressions only, so use `exec` for assignments and complete statements; Vox classes do not become userdata automatically; `LuaUserdata` handles are owned by their `LuaState` and become invalid after it closes; exceptions thrown by `exec` must be caught, and the state remains usable afterward; do not shadow the module prefix when calling top-level `lua.luaVersion()`. Do not use the Lua examples for dangerous operations; this page only calls `error('boom')` to demonstrate error handling.
