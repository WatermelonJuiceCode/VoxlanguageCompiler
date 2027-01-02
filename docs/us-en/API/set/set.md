# Set<T> (`Code.set`)

`Set<T>` is implemented as a Vox generic class in [Lib/Code/set.v](Lib/Code/set.v).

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

> With only `using Code.set;`, refer to `set.Set<int>`.

## Creation

```vox
Set<int> a;
Set<string> b;
Set<any> c;

// target inference / diamond / explicit generic
Set<int> d = new Set();
Set<int> e = new Set<>();
Set<int> f = new Set<int>();
```

A declaration default-constructs an empty set. `new Set()`, `new Set<>()` and `new Set<int>()` are also supported.

## Members

| Method | Return | Description |
|---|---|---|
| `add(T value)` | `void` | Add a value; duplicates ignored |
| `addAll(List<T> values)` | `void` | Add all values |
| `remove(T value)` | `void` | Remove a value; missing values ignored |
| `contains(T value)` | `bool` | Membership check, average O(1) |
| `has(T value)` | `bool` | Alias for `contains` |
| `size()` | `int` | Number of elements |
| `empty()` / `isEmpty()` | `bool` | Whether the set is empty |
| `clear()` | `void` | Remove all elements |
| `toList()` / `values()` | `List<T>` | Snapshot in insertion order |
| `unionWith(Set<T> other)` | `Set<T>` | Union |
| `intersection(Set<T> other)` | `Set<T>` | Intersection |
| `difference(Set<T> other)` | `Set<T>` | Difference |
| `addAllFrom(Set<T> other)` | `void` | Add every element of another set in place |
| `clone()` | `Set<T>` | Copy the set |
| `symmetricDifference(Set<T> other)` | `Set<T>` | Symmetric difference (elements in exactly one set) |
| `isSubsetOf(Set<T> other)` | `bool` | True when this set is a subset of other |
| `isSupersetOf(Set<T> other)` | `bool` | True when this set contains all of other |
| `disjoint(Set<T> other)` | `bool` | True when the sets share no elements |
| `equals(Set<T> other)` | `bool` | True when both sets contain exactly the same elements |
| `removeAll(Set<T> other)` | `void` | Remove all elements of other in place |
| `retainAll(Set<T> other)` | `void` | Keep only elements that also occur in other in place |
| `toString()` | `string` | `Set(...)` form |

## Iteration

```vox
Set<int> s;
s.add(1);
s.add(2);

foreach (int x; x in s.toList()) {
    Debug.log(x);
}
```

## Set<any>

```vox
Set<any> mixed;
mixed.add(1);
mixed.add("1");
mixed.add(true);
```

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

`union` is a C++ keyword, so the method is `unionWith`.

## Implementation and Complexity

- `List<T> _values` stores elements in insertion order;
- `Dict<string, int> _index` maps `typeof(value) + ":" + string(value)` to position;
- `contains` / `add` average O(1);
- `remove` updates following indexes, O(n).

## Notes

- There is no initializer-list constructor; use `add` / `addAll`.
- Custom-object equality is based on `typeof + string`; two objects with the same `toString()` collapse.
- Generic classes currently have no `where` constraints, specialization or explicit `new`.
