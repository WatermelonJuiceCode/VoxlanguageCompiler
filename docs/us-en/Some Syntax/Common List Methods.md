# Common List Methods

> These methods were added in **2.5.1+**.

These methods are available on `List<T>`; `FinalList<T>` also inherits them.

## `extend(other)`

Appends all elements from another list to this list in place:

```vox
List<int> a = [1, 2];
List<int> b = [3, 4];
a.extend(b); // [1, 2, 3, 4]
a.extend(a); // self-extension is safe: [1, 2, 3, 4, 1, 2, 3, 4]
```

## `any` / `all`

```vox
List<int> xs = [1, 2, 3];
bool(int) isTwo = bool(int x) => x == 2;
bool(int) isPositive = bool(int x) => x > 0;

xs.any(isTwo);      // true
xs.all(isPositive); // true
```

- `any(predicate)`: true if at least one element satisfies the predicate (empty list: false).
- `all(predicate)`: true if every element satisfies the predicate (empty list: true).
- No-argument `any()` / `all()` test Vox truthiness of the elements themselves.

Prefer explicitly typed function variables for callbacks, such as `bool(int)` above. An untyped `(x) => ...` lambda generates `any` parameters and an `any` return value; some numeric operators do not accept `any`.

## `each`

```vox
int total = 0;
void(int) addToTotal = void(int x) => ref { total = total + x; };
[1, 2, 3].each(addToTotal); // total == 6
```

The callback receives the current element (a two-parameter callback may also receive `(index, element)`). `each` returns `void`.

## `map`

```vox
int(int) twice = int(int x) => x * 2;
List<int> doubled = [1, 2, 3].map(twice); // [2, 4, 6]
```

`map` does not modify the original list; it returns a new `List` with each element replaced by the callback result, in order.

## `swap`

```vox
List<int> xs = [10, 20, 30];
xs.swap(0, 2); // [30, 20, 10]
List<int> ys = [1, 2];
xs.swap(ys);   // swap the complete contents of two lists
```

`swap(i, j)` swaps two elements by index (negative indices supported; out of range throws `IndexOutException`). `swap(otherList)` swaps the two lists' contents.

## `pop`

```vox
List<int> xs = [1, 2, 3];
int last = xs.pop();   // 3, xs == [1, 2]
int first = xs.pop(0); // 1, xs == [2]
```

`pop()` is the same as `pop(-1)`: removes and returns the last element. `pop(index)` removes and returns the element at that index (negative indices supported). `pop()` on an empty list throws `IndexOutException`.
