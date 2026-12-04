# 顶层 private 与 private namespace

2.2.0 支持在模块顶层声明 `private` 符号，以及 `private namespace`。

## 顶层 private

```vox
private class Helper {
    public int value = 1;
}

private int helper(int x) {
    return x + 1;
}

private const int LIMIT = 64;

private int _internalOnly() {
    return 0;
}
```

语义是**模块级私有**：

- 当前模块内部可见；
- `using Code.foo;` 后，外部不能访问；
- `using Code.foo.*;` 不会导入这些名字；
- 两个模块各自有同名、同签名的 private 函数，通配符导入时**不冲突**。

示例：

```vox
private int helper(int x) { return x + 1; }

int publicApi(int x) {
    return helper(x);
}
```

外部可以调用 `publicApi`，但不能调用 `helper`。

## private namespace

```vox
private namespace detail {
    int helper() { return 5; }
}

int publicApi() {
    return detail.helper();
}
```

- `detail` 只在当前模块内可见；
- 外部模块不能访问 `detail`；
- private namespace 中的所有声明都不会进入导出的符号表。

## 魔法方法必须 public

```vox
class Counter {
    private void _init_() { }   // ❌ 编译错误
}
```

错误：

```text
magic method '_init_' must be public
```

覆盖 `_init_`、`_del_`、`_new_`、`_add_`、`_eq_`、`_hash_`、`_string_`、`_bool_` 等协议方法。

## C++ 层不可见性

`using Code.foo.*;` 不再生成：

```cpp
using namespace vox_mod_Code_foo;
```

因为那会把 private 辅助函数也带进 C++ 名字查找，可能出现：

```text
Vox 编译通过 → C++ ambiguous
```

现在只生成 public 顶层声明的 using 声明：

```cpp
using vox_mod_Code_foo::PublicFunction;
using vox_mod_Code_foo::PublicClass;
```

private 符号会放进模块专用的 `vox_priv_<module>` 匿名命名空间（内部链接），供模块内部调用，但不会被 wildcard import 带入，也不会产生外部可链接的 C++ 符号。

## public API 不能暴露 private 类型

```vox
private class Hidden { }

public Hidden makeHidden() {   // ❌
    Hidden h;
    return h;
}
```

会报：

```text
public function 'makeHidden' exposes private return type 'Hidden'
```

public 字段、public 方法参数/返回值同样检查。

## 库内部 `_` 符号

2.2.0 已把以下库中**顶层 `_` 开头的内部符号**标记为 private：

- `argparse`：`_ArgSpec`
- `encoding`：`_byteAt`、Base64/hex/URL 辅助函数
- `hash`：`_hashByteAt`、`_rotl32`、`_u32HexLE`、`_crc32Table`、`_ensureCrc32Table`
- `ini`：`_iniTrim`、`_iniIsComment` 等
- `log`：`_level`、`_file`、`_useTimestamp` 等内部状态与 `_join`、`_write` 等
- `path` / `pathlib`：`_pathToUnix`、`_pathNormalize` 等
- `window.ui`：`_panelCanvasHandle`、`_panelBodyX` 等 Panel 内部状态

魔法方法、extern 接口和跨模块公共函数不属于这个范围。

## 限制

- `private` 是 Vox 编译期可见性，不是 C++ 的 ABI 访问控制。
- 根程序文件里写 `private` 不会产生跨模块效果。
- 同一模块内 public 与 private 同名 top-level 声明仍按普通重复声明规则处理。
