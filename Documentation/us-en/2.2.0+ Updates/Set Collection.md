# Set Collection and Generic Classes

2.2.0 adds user-defined generic classes, and implements `Set<T>` in Vox itself under `Code.set`.

```vox
using Code;
using Code.set.*;

Set<int> ids;
ids.add(1);
ids.add(2);
ids.add(2);

Debug.log(ids.size());        // 2
Debug.log(ids.contains(2));   // true
```

`Set` is no longer a runtime special case and is not implemented in `vox_runtime.h`; it is an ordinary Vox generic class in [Lib/Code/set.v](Lib/Code/set.v).

---

## Generic Classes

Vox now supports:

```vox
template <typename T>
class Box {
    private T value;

    public void set(T v) {
        self.value = v;
    }

    public T get() {
        return self.value;
    }
}

Box<int> number;
number.set(42);
Debug.log(number.get());
```

- generic parameters are declared with `template <typename T>`;
- instantiate with `Box<int>`;
- nested `List<T>`, `Dict<K, V>`, `Set<T>` etc. are supported;
- `new Box<int>()`, `new Box<>()` and `new Box()` (inferred from the target type) are supported.

---

## Set<T> Implementation

`Set<T>` uses:

```vox
List<T> _values;
Dict<string, int> _index;
```

- `_values` stores the original values and preserves insertion order for `toList()`;
- `_index` maps `typeof(value) + ":" + string(value)` to the position;
- `contains` / `add` are average O(1);
- `remove` rebuilds following positions, O(n).

## Basic Usage

```vox
Set<string> tags;
tags.add("vox");
tags.add("game");
tags.add("vox");       // duplicate ignored

Set<int> numbers;
numbers.add(10);
numbers.add(20);

Debug.log(tags.size());          // 2
Debug.log(tags.contains("vox")); // true

tags.remove("vox");
Debug.log(tags.size());          // 1
```

### Iteration

```vox
Set<int> s;
s.add(1);
s.add(2);

foreach (int x; x in s.toList()) {
    Debug.log(x);
}
```

`Set` itself does not implement `_begin_`; use `toList()`. The order matches insertion order.

### Batch Add

```vox
List<string> names = ["vox", "game", "vox"];
Set<string> nameSet;
nameSet.addAll(names);
```

### Set<any>

Generics can also carry `any`:

```vox
Set<any> mixed;
mixed.add(1);
mixed.add("1");
mixed.add(true);

Debug.log(mixed.size());   // 3
```

`Set<any>` still uses string keys internally, while the values are stored in `List<any>` without losing their original values.

## Set Operations

```vox
Set<int> a;
a.add(1);
a.add(2);

Set<int> b;
b.add(2);
b.add(3);

Set<int> u = a.unionWith(b);
Set<int> i = a.intersection(b);
Set<int> d = a.difference(b);
```

> The method is `unionWith` because `union` is a C++ keyword.

## API

| Method | Return | Description |
|---|---|---|
| `add(T value)` | `void` | Add a value; duplicates ignored |
| `addAll(List<T> values)` | `void` | Add all values |
| `remove(T value)` | `void` | Remove a value; missing values ignored |
| `contains(T value)` / `has(...)` | `bool` | Membership check |
| `size()` | `int` | Number of elements |
| `empty()` / `isEmpty()` | `bool` | Whether the set is empty |
| `clear()` | `void` | Remove all elements |
| `toList()` / `values()` | `List<T>` | Snapshot in insertion order |
| `unionWith(Set<T>)` | `Set<T>` | Union |
| `intersection(Set<T>)` | `Set<T>` | Intersection |
| `difference(Set<T>)` | `Set<T>` | Difference |
| `toString()` | `string` | `Set(...)` form |

## Performance

| Operation | Complexity |
|---|---|
| `contains` / `add` | average O(1), one `Dict` lookup |
| `remove` | O(n), updates following positions |
| `toList` / iteration | O(n) |

For lookup-heavy, low-deletion workloads (entity IDs, visited markers, tag sets), `Set<T>` is much faster than `List.contains`.

## Limitations

1. `Set<int> s;`, `Set<int> s = new Set();`, `Set<int> s = new Set<>();` and `Set<int> s = new Set<int>();` are all supported.
2. There is no initializer-list constructor; use `add` / `addAll`.
3. `remove` is O(n); consider another structure for deletion-heavy workloads.
4. Generic classes currently have no `where` constraints, specialization or explicit `new`.
