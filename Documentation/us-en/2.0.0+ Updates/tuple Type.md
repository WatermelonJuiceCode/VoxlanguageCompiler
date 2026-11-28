# The `tuple` Type

## What is `tuple`?

`tuple` is a fixed-length container in Vox used to **pack multiple values of different types together**.

If `List<T>` is like a "same-type, variable-length" array, then `tuple` is a **"different-type, fixed-length" lightweight struct**. You can think of it as an anonymous temporary data structure that doesn't require declaring a `class` in advance.

In Vox, the `tuple` type maps to the underlying `std::tuple`. Because all element types and counts are fully determined at **compile time**, it is **lighter and more efficient** than `any` and even `List` — with no heap allocation (unless the elements themselves are on the heap).

## How to Use `tuple`?

In Vox, creating a `tuple` is extremely simple — just separate values with commas and wrap them in parentheses:

```vox
using Code;

// Directly pack different types of data
tuple<int, string, bool> playerInfo = (100, "Alice", true);

// Automatic type inference
tuple<double, string> position = (10.5, "Boss");
Debug.log(position); 
// Output: [10.5, Boss] (for aesthetics, the underlying output wraps tuples in [])
```

If you only need a single element, remember **you must add a comma**: `(42, )`. Otherwise `(42)` is just an ordinary parenthesized expression.

The tuple syntax is a bit special — besides the generic form `tuple<T>`, you can also use square brackets `tuple[T]`, so you don't have to press Shift.

## Accessing and Manipulating `tuple`

### 1. Index Access (Compile-Time Constant)
You can access tuple elements by index like an array, **but the index must be a constant integer** (not a variable):

```vox
tuple[int, string, bool] t = (100, "Alice", true);

Debug.log(t[0]); // 100
Debug.log(t[1]); // Alice

// int idx = 1;
// Debug.log(t[idx]); // ✗ Compile error: only constant literals allowed
```

> **Why can't it be a variable?**
> Because the underlying code generates `std::get<0>(t)` and `std::get<1>(t)`. C++ needs to determine at compile time which element you're accessing so that the return type is known (`t[0]` is `int&`, `t[1]` is `string&`).

### 2. Getting the Length `.size()`
No need to write `len(t)` or `t.length`. Just call `.size()` — its value is replaced by a constant at compile time:

```vox
Debug.log(t.size()); // 3
```

### 3. Printing and String Conversion
`tuple` fully supports `Debug.log` and string casting:

```vox
Debug.log((1, "hello", true)); 
// Output: [1, hello, true]

string s = (string)(1, 2.5, "x");
Debug.log(s);
// Output: [1, 2.5, x]
```

## Converting Between `tuple` and `List`

Because `tuple` is fixed-length, but sometimes you just want to turn it into a `List` that can be iterated and appended to, Vox provides a very brute-force **casting mechanism** (provided the element types in the tuple are compatible with the list's element type):

```vox
tuple[int, int, int] t = (1, 2, 3);

// Cast to List<int>
List<int> lst = (List<int>)t; 
Debug.log(lst); // [1, 2, 3]

// Even cast to List<any>
List<any> anyLst = (List<any>)t; 
```

This is essentially a compile-time unrolled loop that `add`s each element of the `std::tuple` into the `List`.

## Common Pitfalls

### ❌ Cannot use `foreach` to iterate
The element types of a `tuple` can be completely different, so it **does not support `foreach`**. `foreach (x in t)` will raise an error because you cannot assign a single unified type to heterogeneous elements (unless you cast it to `List<any>`).

### ❌ Length is immutable
A `tuple`'s length is hard-coded into its type at compile time (the binary layout of `tuple<int, string>` is completely different from `tuple<int, string, bool>`). You **cannot** call `.add()` or `.remove()` on a tuple.

### ❌ Element types must match strictly
```vox
tuple[int, string] t = ("hello", 100); // ✗ Compile error! Type mismatch
```

## How is `tuple` Implemented?

Under the hood, Vox's `tuple` is mapped 1:1 to `std::tuple`:

```cpp
// In Vox: tuple<int, string> t = (1, "a");
// Generated as C++:
std::tuple<int, vox::String> t = std::make_tuple(1, vox::String("a"));
```

- **Index access `t[0]`** is generated as `std::get<0>(t)`.
- **Length `.size()`** is generated as `vox_tuple_size(t)` (which returns `sizeof...(Args)`).
- **Printing `.toString()`** iterates over each element, converts them to strings via `vox_str`, joins them with `, `, and wraps the result in `[]` to stay visually consistent with `List`.

### Advantages and Trade-offs

- **Advantages**: Perfect for high-concurrency/serialization scenarios (e.g., `async` returning multiple values, or reading a row of multiple columns from a database); no runtime type erasure or pointer indirection — everything is a contiguous block of stack memory, extremely fast.
- **Trade-offs**: Extremely rigid. Any change to element positions or types requires redeclaring the type; it's not a dynamic array and cannot handle data of unknown length.

## Summary: When to Use `tuple` vs. `List` / `any`?

| Scenario | Recommended Type |
| :--- | :--- |
| A group of **same-type** data, variable count | `List<int>` / `List<string>` |
| A group of **different-type** data, fixed and known count | `tuple<int, string, bool>` |
| Temporarily returning multiple different values from a function | `return (1, "Success")` |
| Completely unknown/dynamic data requiring casting and messing around | `any` |

`tuple` is Vox's "scalpel" for data-oriented programming — precise and lightweight. As long as you know how many values you have and what types they are, it's the most efficient and elegant choice.