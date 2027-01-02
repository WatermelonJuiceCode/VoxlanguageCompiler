# Dict<K, V>

Key-value map. Keys without hash magic use `std::map` ordering; keys with `_hash_()` use `std::unordered_map`. Do not rely on iteration order.

## API
`add(k, v)` inserts/overwrites (void); `remove(k)` erases if present; `clear()`; `contains(k)`; `indexOf(k)` returns current traversal index or -1 (order not guaranteed); `size()`; `empty()`; `keys()` returns `List<K>`; `values()` returns `List<V>`; `get(k, default)` returns default when missing; `at(k)` / `d[k]` returns a writable reference and throws `IndexException` if missing; `toString()` gives `{key: value, ...}`. `foreach` iterates keys; `d[k] = v` writes (assignment still requires key exists for reads through `[]`). 

Use `get` for optional defaults and `at`/`[]` when missing is an error. Do not assume order; `indexOf` is a traversal position, not a key lookup. `add` overwrites, `remove` of a missing key is a no-op.
