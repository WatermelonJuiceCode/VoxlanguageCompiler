# `FinalList` and `FinalDict`

> Vox 2.1.0. `FinalList` / `FinalDict` now really enforce "elements cannot be rewritten", while keeping `add` for construction and the standard library.

## 1. Why were they called "final" before?

Previously, `FinalList` / `FinalDict` only:

- hid `remove` / `clear` / `insert`;
- but still exposed a mutable reference through `using List::operator[]`.

So this could bypass the name:

```vox
FinalList<int> xs = [1, 2];
xs[0] = 9;          // old behavior: allowed, even though it is "Final"
```

That did not match the name. 2.1.0 changes this:

- `operator[]` / `at()` return **const references**;
- assigning to a `FinalList` / `FinalDict` element is rejected by the **Vox compiler**;
- normal reads, iteration, `size`, `indexOf`, `join`, etc. are unchanged.

---

## 2. The new rules

### 2.1 Reading is fine

```vox
FinalList<int> xs = [1, 2];
Debug.log(xs[0]);       // ✅ 1
Debug.log(xs.size());   // ✅ 2

FinalDict<string, int> d = {"a": 1};
Debug.log(d["a"]);      // ✅ 1
Debug.log(d.size());    // ✅ 1
```

### 2.2 Rewriting an element is rejected

```vox
FinalList<int> xs = [1, 2];
xs[0] = 9;              // ❌ cannot assign to an element of FinalList
```

```vox
FinalDict<string, int> d = {"a": 1};
d["a"] = 9;             // ❌ cannot assign to an element of FinalDict
```

The diagnostic suggests using a mutable `List` / `Dict`, or building a new `FinalList` / `FinalDict`.

### 2.3 `add` is kept

This is intentional:

```vox
FinalList<int> xs = [];
xs.add(1);
xs.add(2);              // ✅ construction/collection still works

FinalDict<string, int> d = {};
d.add("a", 1);          // ✅
```

The reason is practical: the standard library heavily uses `FinalList` as a "collect first, return a read-only result" type (`range`, `File.lines`, `csv.parse`, ...). Removing `add` would break those libraries immediately.

Current semantics:

> **You can construct/append, but you cannot rewrite an existing element.**

---

## 3. Choosing between `List` / `Dict` and `FinalList` / `FinalDict`

| Need | Use |
|---|---|
| Further insert/remove/update | `List<T>` / `Dict<K,V>` |
| Read-only return, snapshot, config, parse result | `FinalList<T>` / `FinalDict<K,V>` |
| Completely forbid `add` after construction | There is no separate builder/freeze API yet; simply do not expose `add` to callers |

Recommended:

```vox
// Mutable internally
List<string> lines = [];
lines.add("a");
lines.add("b");

// Read-only snapshot for callers
FinalList<string> snapshot = lines;
return snapshot;
```

Converting `List` → `FinalList` copies the elements; callers receive a read-only view.

---

## 4. What did not change

- `FinalList` still supports `indexOf` / `contains` / `size` / `empty` / `join` / slicing;
- `FinalDict` still supports `contains` / `get` / `keys` / `values` / `size` / `empty`;
- still no `remove` / `clear` / `insert`;
- `add` remains as the construction-time entry point;
- if an element is itself mutable, its own methods can still change its internal state — this update protects the container slot, not deep object graphs.

---

## 5. Known limitations

1. **Not deeply immutable**: in `FinalList<Box>`, `Box` methods can still modify `Box` fields; the container only guarantees that the element slot cannot be replaced.
2. **`add` is still a mutation entry point**: it is kept for standard-library compatibility. If strict immutability is required, a builder or `freeze()` API should be added later.
3. **No runtime lock**: this is a compile-time read-only view, not a thread-safe container.
4. **`FinalDict.add` can still overwrite an existing key**: `d.add("a", 2)` changes the value; `add` means construct/set, not strict insert-once.

---

## 6. Migration advice

- If code assigns to a `FinalList` / `FinalDict` element:

  ```vox
  FinalList<int> xs = ...;
  xs[0] = 9;
  ```

  first convert to a mutable container:

  ```vox
  List<int> temp = xs;
  temp[0] = 9;
  FinalList<int> result = temp;
  ```

- If a function only needs to read, return `FinalList` / `FinalDict`, not `List` / `Dict`.
- If callers really need to modify, return a copy of `List` / `Dict`.
- Do not expect `remove` / `clear` on `FinalList`; use `List`.

---

## 7. Verification

```vox
FinalList<int> xs = [1, 2];

xs.add(3);       // ✅
Debug.log(xs[0]); // ✅
xs[0] = 9;       // ❌ Vox compile-time error

FinalDict<string, int> d = {"a": 1};

d.add("b", 2);   // ✅
Debug.log(d["a"]); // ✅
d["a"] = 9;      // ❌ Vox compile-time error
```

`test-104.v` passes: `ALL PASS: 208 tests`.

## Converting containers to strings

`List` / `FinalList` / `Dict` / `FinalDict` all implement `_string_()`:

```vox
List<int> a = [1, 2, 3];
FinalList<string> b = ["x", "y"];
Dict<string, int> c = {};
FinalDict<string, int> d = {};

Debug.log((string)a);   // [1, 2, 3]
Debug.log((string)b);   // [x, y]
Debug.log((string)c);   // {key: value, ...}
Debug.log((string)d);
```

Nested containers expand recursively, and elements with their own `_string_()` are used when present.
