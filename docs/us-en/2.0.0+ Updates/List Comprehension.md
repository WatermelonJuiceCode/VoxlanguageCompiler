# List Comprehension

## What is a List Comprehension?

A list comprehension is a **syntactic sugar for quickly generating a new list from an iterable object** (such as a list or a range). It perfectly blends the elegance of functional programming with Vox's minimalist syntax.

If you're familiar with Python or Haskell, it will feel very natural. If you're used to traditional `for` loops, it will save you a lot of tedious `new List`, `add`, and indentation.

---

## How to Use List Comprehensions?

The basic syntax is:
```vox
[ result_expression ; variable_declaration in iterable when condition while condition ]
```
*(Note: Both `when` and `while` are optional.)*

### 1. Basic Comprehension (Mapping)
Combine with `range(10)` to generate a list from 0 to 9:

```vox
using Code;

// Multiply each number from 0 to 9 by 2
List<int> evens = [x * 2; int x in range(10)];
Debug.log(evens); // [0, 2, 4, 6, 8, 10, 12, 14, 16, 18]
```

### 2. Filtering and TakeWhile
Vox provides two powerful control-flow keywords:
* **`when`**: Filtering condition. When not satisfied, skips the current element and **continues** the loop.
* **`while`**: Truncation condition. When not satisfied, directly `break` and **immediately terminates** the entire loop.

```vox
// Only even numbers, but stop immediately when x exceeds 5
List<int> filtered = [x; int x in range(10) when x % 2 == 0 while x <= 5];
Debug.log(filtered); // [0, 2, 4]
```
> **Note the order**: `when` must come before `while`. This follows logic: first filter out what you want, then decide whether it's time to stop.

### 3. Multi-Variable Comprehension (Cartesian Product)
You can iterate over multiple collections at once, and it will automatically generate all combinations (like nested `for` loops):

```vox
List<string> pairs = [(string)x + ", " + (string)y; int x in range(2), int y in range(2)];
Debug.log(pairs); // ["0, 0", "0, 1", "1, 0", "1, 1"]
```

### 4. Shorthand: Shared Type
If multiple variables share the same type, you don't need to repeat the type — just enclose them in parentheses (this is Vox's syntactic sugar for multi-variable comprehensions):

```vox
// Equivalent to: int x in range(3), int y in range(3)
List<string> sameType = [(string)x + ", " + (string)y; (int x, y; x in range(3), y in range(3)); when x == 1 && y == 1];
Debug.log(sameType); // ["1, 1"]
```

---

## 🌟 Core Mechanism: The "Bucket Effect" for Unequal Lengths

If you iterate over two collections of different lengths simultaneously (e.g., `range(3)` and `range(2)`), what does Vox do?

Vox's rule is: **The longest collection determines the iteration count (the loop does not end early), and shorter collections are padded with default values.**

```vox
// Note x is int? (nullable type), y shares x's type
List<string> result = [(string)x + ", " + (string)y; (int? x, y; x in range(3), y in range(2))];
Debug.log(result); // ["0, 0", "1, 1", "2, null"]
```

**What happens?**
1. Round 1: `x=0, y=0` → outputs `"0, 0"`
2. Round 2: `x=1, y=1` → outputs `"1, 1"`
3. Round 3: `x=2`, but `y`'s `range(2)` is exhausted. Since `y` is of type `int?`, it is filled with `null` → outputs `"2, null"`.

**Padding strategy reference table:**
* If the variable is declared as **`int?`** (nullable): fill with `null` when exhausted.
* If the variable is declared as **`int`** (non-nullable): fill with the default value (`0`, `""`, or `false`) when exhausted.

> **Tip**: For code safety, it is strongly recommended to use `T?` types in multi-variable comprehensions! This way you can safely check for out-of-bounds with `if (y != null)`, instead of getting meaningless `0` or `""` (the compiler will even emit a warning to remind you of this).

---

## Underlying Logic of List Comprehensions

### 1. It's Not a Magic Library — It's Compile-Time Expansion
During parsing, list comprehensions are compiled into ordinary loops following the **iterator protocol**:

```vox
// What you write:
[x * 2; int x in range(10) while x <= 5]

// Generated C++ (pseudo-code):
vox::List<int> _vox_comp_res;
auto&& __vox_coll = range(10);
auto __vox_it = __vox_coll._begin_();
for (; !__vox_it._done_(); ) {
    auto&& x = __vox_it._current_();
    __vox_it._next_();
    
    // Check the truncation condition first (while)
    if (!vox::vox_truthy(x <= 5)) {
        break; 
    }
    _vox_comp_res.add(x * 2);
}
return _vox_comp_res;
```
It relies entirely on Vox's iterator protocol (consisting of `_begin_()`, `_current_()`, `_done_()`, and `_next_()`). Therefore, **any object that can be iterated by `foreach` can be used in a list comprehension** (List, Dict, String, custom classes).

### 2. Type Inference
The comprehension **automatically infers the resulting List type** from the inner result expression.
* `[x * 2; int x in range(10)]` results in `List<int>`.
* `[(string)x; int x in range(10)]` results in `List<string>`.
* You can also explicitly specify: `List<any> data = [x; int x in ...]`, and the compiler will automatically upcast the elements to `any`.

---

## ⚠️ Common Pitfalls

### Pitfall 1: Lexical Ambiguity Caused by Commas
Sometimes you want to generate a list of tuples, like `[(x, y); int x in ..., int y in ...]`, which will correctly generate a `tuple`.
But if you write `[x, y; ...]`, Vox may interpret `x, y` as a tuple expression. To be safe, add parentheses or explicitly write the tuple.

### Pitfall 2: Syntactic Position of `when` / `while` in Multi-Variable Comprehensions
```vox
// Legal
[x; int x in range(10) when x > 2]
[x; int x in range(10) while x < 5]
[x; int x in range(10) when x % 2 == 0 while x < 5]
[x; int x in range(10), int y in range(2); when x == y while x < 5] // After a semicolon
[x; (int x, y; x in range(10), y in range(2)) when x == y while x < 5]
```
Regardless of which variable declaration shorthand is used, **`when` and `while` must follow the variable declaration, and `when` must come before `while`**.

### Pitfall 3: Don't Abuse Comprehensions for Huge Datasets
Comprehensions are internally full function calls with `List::add` (which involves dynamic resizing). If you just want to compute a sum, write a `for` loop and accumulate directly, rather than generating a giant `List` first and then iterating over it.

---

## 🧐 Some Questions

Q: Can a list comprehension be written as a literal like `[x; int x in [0, 2, 4, 6, 8, 10]]`?
A: **Absolutely.** List literals natively possess the iterator protocol.

```vox
using Code;
List<int> evens = [x; int x in [0, 2, 4, 6, 8, 10]];
Debug.log(evens); // [0, 2, 4, 6, 8, 10]
```

---

Q: Can I define a custom class with the iterator protocol to iterate over?
A: **Absolutely, and this is Vox's hidden "magic"!**

As long as your class satisfies the underlying **iterator protocol** (i.e., it has a `_begin_()` method, and the returned object has `_done_()`, `_current_()`, and `_next_()` methods), it can be iterated by `foreach` and **list comprehensions**!

```vox
using Code;

class FibonacciIterator {
    public int a = 0;
    public int b = 1;
    public int count = 0;
    public int max_count = 10;

    public bool _done_() { return self.count >= self.max_count; }
    public void _next_() {
        int temp = self.a + self.b;
        self.a = self.b;
        self.b = temp;
        self.count += 1;
    }
    public int _current_() { return self.a; }
}

class FibonacciCollection {
    public FibonacciIterator _begin_() { return new FibonacciIterator(); }
}

List<int> fibList = [x * 2; int x in new FibonacciCollection()];
Debug.log(fibList); // [0, 2, 2, 6, 10, 16, 26, 42, 68, 110]
```

---

## 🎁 Advanced: Custom Infinite Streams (with `while`)

In older versions, accidentally iterating over an infinite stream would cause an out-of-memory deadlock. But now with the **`while`** truncation syntax, we can perfectly and safely consume infinite streams!

```vox
using Code;

// This is an infinite natural number iterator that never ends
class NaturalNumIterator {
    public int current = 1;
    public bool _done_() { return false; } // Always returns false
    public void _next_() { self.current += 1; }
    public int _current_() { return self.current; }
}

class Naturals {
    public NaturalNumIterator _begin_() { return new NaturalNumIterator(); }
}

Naturals nats = new Naturals();

// Safely take the first 5 elements: break immediately when x > 5!
List<int> firstFive = [x; int x in nats while x <= 5];
Debug.log(firstFive); // [1, 2, 3, 4, 5]
```

## Summary

1. **`when`** is used to skip elements (equivalent to `continue`), and **`while`** is used to terminate early (equivalent to `break`). The order must be `when` first, then `while`.
2. **Custom classes** automatically unlock `foreach` and **list comprehension** capabilities as long as they implement `_begin_()`, `_done_()`, `_current_()`, and `_next_()`.
3. This design makes Vox's iterators very flexible. You can implement traversal for any type (such as custom trees, graphs, file streams, or even infinite streams) without inheriting from a specific base class.