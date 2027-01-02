# List<T>

Mutable generic dynamic array.

## Construction / access
Literal `[1, 2, 3]`; `add(v)`, `insert(i, v)`, `remove(i)`, `remove(v)` (value overload for non-int T), `clear()`, `size()`, `empty()`, `at(i)` / `[i]` (negative indices supported; out of range throws `IndexOutException`), `[i] = v`.

## Search / slice / text
`indexOf(v)` returns first matching index or -1; `contains(v)`; `slice(start?, end?, step?)` returns a new list (`ValueException` if step 0); `join(sep)` joins textual forms; `toString()`.

## Higher-order / utility methods (new in 2.5.1+)
- `extend(other)`: append all elements in place, self-extension safe; returns void.
- `any(predicate)`: true if some element matches; no-arg `any()` uses Vox truthiness; empty returns false.
- `all(predicate)`: true if every element matches; no-arg `all()` uses truthiness; empty returns true.
- `each(callback)`: visit elements (callback may take `(element)` or `(index, element)`); returns void.
- `map(callback)`: new List of callback results in order, original unchanged; result element type is deduced from the callback.
- `swap(i, j)`: swap by indices (negative indices supported); `swap(otherList)` swaps complete contents.
- `pop()`: remove/return last element; `pop(index)`: remove/return at index; empty throws `IndexOutException`.

See [2.5.1+ Update: List API Additions](../2.5.1+ Updates/List%20API%20Additions.md).

Example callbacks:
```vox
List<int> a = [1, 2, 3];
bool(int) isTwo = bool(int x) => x == 2;
a.any(isTwo); // true
int(int) twice = int(int x) => x * 2;
List<int> b = a.map(twice); // [2, 4, 6]
a.extend(b); a.swap(0, 1); int last = a.pop();
```

## Cautions
Prefer `List<T>` for one element type, `List<any>` only for mixed values. Use explicitly typed function variables for callbacks; an untyped `(x) => ...` lambda gets `any` parameters/returns, and some numeric operators reject `any`. On `List<int>`, `remove(1)` removes index 1, not value 1. `extend`/`swap`/`pop` mutate; `slice` returns a new list.
