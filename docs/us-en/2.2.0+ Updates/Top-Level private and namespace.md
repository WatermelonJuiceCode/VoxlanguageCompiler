# Top-Level private and private namespace

2.2.0 supports `private` on top-level module declarations and `private namespace`.

## Top-Level private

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

The semantics are **module-private**:

- visible inside the current module;
- not visible through `using Code.foo;` from another module;
- not imported by `using Code.foo.*;`;
- two modules may each have a private function with the same name and signature without a wildcard-import conflict.

Example:

```vox
private int helper(int x) { return x + 1; }

int publicApi(int x) {
    return helper(x);
}
```

External code can call `publicApi`, but not `helper`.

## private namespace

```vox
private namespace detail {
    int helper() { return 5; }
}

int publicApi() {
    return detail.helper();
}
```

- `detail` is visible only inside the current module;
- other modules cannot access `detail`;
- declarations inside a private namespace are not exported.

## Magic Methods Must Be public

```vox
class Counter {
    private void _init_() { }   // ❌ compile error
}
```

```text
magic method '_init_' must be public
```

This covers `_init_`, `_del_`, `_new_`, `_add_`, `_eq_`, `_hash_`, `_string_`, `_bool_` and other protocol methods.

## C++ Invisibility

`using Code.foo.*;` no longer generates:

```cpp
using namespace vox_mod_Code_foo;
```

That would expose private helpers to unqualified C++ lookup and could produce:

```text
Vox compiles → C++ ambiguous
```

Instead, only public top-level names get using declarations:

```cpp
using vox_mod_Code_foo::PublicFunction;
using vox_mod_Code_foo::PublicClass;
```

Private symbols are emitted in a per-module `vox_priv_<module>` anonymous namespace (internal linkage) for internal use; they are not brought in by wildcard imports and do not create externally linkable C++ symbols.

## Public APIs Cannot Expose private Types

```vox
private class Hidden { }

public Hidden makeHidden() {   // ❌
    Hidden h;
    return h;
}
```

```text
public function 'makeHidden' exposes private return type 'Hidden'
```

Public fields and public method parameters/returns are checked too.

## Library Internal `_` Symbols

2.2.0 marks these top-level `_`-prefixed internals as private:

- `argparse`: `_ArgSpec`
- `encoding`: `_byteAt`, Base64/hex/URL helpers
- `hash`: `_hashByteAt`, `_rotl32`, `_u32HexLE`, `_crc32Table`, `_ensureCrc32Table`
- `ini`: `_iniTrim`, `_iniIsComment`, and related helpers
- `log`: `_level`, `_file`, `_useTimestamp`, `_join`, `_write`, etc.
- `path` / `pathlib`: `_pathToUnix`, `_pathNormalize`, etc.
- `window.ui`: `_panelCanvasHandle`, `_panelBodyX`, etc.

Magic methods, extern interfaces and intentionally cross-module public helpers are excluded.

## Limitations

- `private` is Vox compile-time visibility, not C++ ABI access control.
- `private` in the root program has no cross-module effect.
- Public and private declarations with the same name in one module still follow normal duplicate-declaration rules.
