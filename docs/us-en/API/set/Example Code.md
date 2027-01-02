# Set Example Code

[`Code.set`](set.md) contains a single generic class `Set<T>`; there are no top-level functions or constants. It keeps insertion order in a `List<T>` and uses a `Dict<string, int>` index for membership. The examples below cover the core members and set operations; see the API reference for the new symmetric-difference, subset/superset, clone and in-place bulk operations.

## Import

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

`using Code.set.*;` brings `Set` into the current scope. With only `using Code.set;`, write the qualified name `set.Set<T>`:

```vox
using Code;
using Code.set;

set.Set<int> ids;
ids.add(7);
Debug.log(ids.toString());    // Set(7)
```

## Minimal Runnable Example

```vox
using Code;
using Code.set.*;

Set<string> tags;
tags.add("vox");
tags.add("docs");
tags.add("vox");

Debug.log(tags.size());          // 2
Debug.log(tags.contains("docs")); // true
Debug.log(tags.toString());      // Set(vox, docs)
```

Save the code as a `.v` file and run it with `vox run <file name>`.

## Creation: Declaration and new

```vox
using Code;
using Code.set.*;

Set<int> a;                    // a declaration creates an empty set
Set<string> b;
Set<any> c;

Set<int> d = new Set();        // inferred from the target type
Set<int> e = new Set<>();      // diamond
Set<int> f = new Set<int>();   // explicit generic argument

a.add(1);
d.add(2);
e.add(3);
f.add(4);
Debug.log(a.size(), d.size(), e.size(), f.size());
```

`Set<T>` has no initializer-list constructor; fill an empty set with `add` / `addAll`.

## Adding and Querying

```vox
using Code;
using Code.set.*;

Set<int> numbers;
numbers.add(1);
numbers.add(2);
numbers.add(2);                 // duplicate ignored
numbers.addAll([3, 4, 4]);       // add several values
Debug.log(numbers.toString());   // Set(1, 2, 3, 4)
Debug.log(numbers.size());       // 4
Debug.log(numbers.contains(4));  // true
Debug.log(numbers.has(5));       // false (has is an alias for contains)
Debug.log(numbers.empty());      // false
Debug.log(numbers.isEmpty());    // false

Set<int> blank;
Debug.log(blank.empty(), blank.isEmpty(), blank.size()); // true true 0
```

`add` and `contains` are O(1) on average; `has` calls `contains`; `empty` and `isEmpty` both test whether the element count is zero.

## Removing and Clearing

```vox
using Code;
using Code.set.*;

Set<string> names;
names.addAll(["alice", "bob", "carol"]);

names.remove("bob");
names.remove("missing");          // missing values are ignored
Debug.log(names.toString());      // Set(alice, carol)
Debug.log(names.size());          // 2

names.clear();                    // clear both values and index
Debug.log(names.size());          // 0
Debug.log(names.empty());         // true
Debug.log(names.contains("alice")); // false
```

`remove` rebuilds the indexes of every element after the removed one, so it is O(n); `clear` empties both `_values` and `_index`.

## Exporting and Iteration

```vox
using Code;
using Code.set.*;

Set<int> s;
s.addAll([10, 20, 30]);

List<int> ordered = s.toList();   // exported in insertion order
List<int> same = s.values();      // alias of toList
Debug.log(ordered.size(), same.size()); // 3 3

// Store the result in a List<int> variable before foreach for clean typing
List<int> items = s.toList();
foreach (int x; x in items) {
    Debug.log(x);
}
Debug.log(s.toString());          // Set(10, 20, 30)
```

`toList()` / `values()` **return the internal `_values` list directly** (`return self._values;` in the current source), not a copy. Do not call `add` / `remove` / `clear` on the returned list: that bypasses `_index` and leaves the set internally inconsistent. If you need a snapshot, copy the elements into a new list yourself. Storing the result in a `List<T>` local before iterating is also safer than writing `s.toList()` directly in `foreach` (the current compiler is conservative about type inference on chained generic member calls).

## Set Operations

```vox
using Code;
using Code.set.*;

Set<int> a;
a.addAll([1, 2, 3]);

Set<int> b;
b.addAll([2, 3, 4]);

Set<int> u = a.unionWith(b);      // union
Set<int> i = a.intersection(b);   // intersection
Set<int> d = a.difference(b);     // difference (in a, not in b)

Debug.log(u.toString());          // Set(1, 2, 3, 4)
Debug.log(i.toString());          // Set(2, 3)
Debug.log(d.toString());          // Set(1)
Debug.log(a.toString());          // Set(1, 2, 3), the original is unchanged
Debug.log(b.toString());          // Set(2, 3, 4)
```

All three operations return a new `Set<T>` and leave the operands unchanged. The union lists the elements of `a` first and then the new elements of `b`; intersection and difference keep `a`'s insertion order. The method is named `unionWith` because `union` is a C++ keyword.

## Set<any>: Mixed Types

```vox
using Code;
using Code.set.*;

Set<any> mixed;
mixed.add(1);
mixed.add("1");
mixed.add(true);
mixed.add(1);                     // duplicate int 1 ignored

Debug.log(mixed.size());          // 3
Debug.log(mixed.contains(1));     // true
Debug.log(mixed.contains("1"));   // true (different typeof from int 1)
Debug.log(mixed.toString());      // Set(1, 1, true)
```

A `Set<any>` can mix types. In printed output `int 1` and `string "1"` both look like `1`, but the index key includes `typeof`, so they are distinct elements.

## Summary

### Typical Workflow

1. Add `using Code; using Code.set.*;` and declare a `Set<T>` (or construct it with `new Set()`).
2. Fill it with `add` / `addAll`, test membership with `contains` / `has`, and inspect state with `size` / `empty` / `isEmpty`.
3. For list operations, call `toList()` / `values()`, store the result in a `List<T>` variable and iterate or copy it yourself.
4. Modify with `remove` / `clear`; for union, intersection or difference use `unionWith` / `intersection` / `difference`, which produce new sets.

### Choosing What to Use

- Use `add` for one value and `addAll` for a batch; there is no initializer-list constructor.
- `contains` and `has` are equivalent; so are `empty` and `isEmpty`, and `toList` and `values`.
- Use `unionWith` / `intersection` / `difference` when you need new sets in insertion order; they never mutate the originals.
- Use `empty()` / `isEmpty()` for a boolean check and `size()` for the count.

### Cautions

- **Equality is not `==` or a hash**: the index key is `typeof(value) + ":" + string(value)`. Two custom objects of the same type whose `toString()` is equal collapse into one element, while different types stay distinct even when they print the same.
- **`toList()` / `values()` return an internal-list alias, not a snapshot**; mutating the result breaks the pairing between `_index` and `_values`.
- **Order**: `add` appends at the end; removing an element rebuilds indexes while keeping the relative order of the rest. Set-operation results also keep insertion order.
- **Complexity**: `add` / `contains` are O(1) on average and `remove` is O(n); all three set operations traverse the receiver and call `contains`.
- **Generic restrictions**: the generic class has no `where` constraints or specializations; the element type is whatever `T` is.
- **Naming**: `union` is a C++ keyword, so the union method is called `unionWith`.
- **Thread safety**: `Set<T>` has no internal lock; concurrent mutation needs external synchronization.
