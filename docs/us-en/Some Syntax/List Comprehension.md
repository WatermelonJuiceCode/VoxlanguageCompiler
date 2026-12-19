# List Comprehension

A list comprehension builds a new list from an iterable:

```vox
[ resultExpr ; variableDecl in iterable when condition while condition ]
```

`when` and `while` are optional; `when` must come before `while`.

## Basics

```vox
List<int> evens = [x * 2; int x in range(10)];
Debug.log(evens); // [0, 2, 4, 6, 8, 10, 12, 14, 16, 18]
```

Filtering:

```vox
List<int> filtered = [x; int x in range(10) when x % 2 == 0 while x <= 5];
Debug.log(filtered); // [0, 2, 4]
```

Multiple iterator variables:

```vox
List<string> pairs = [(string)x + ", " + (string)y; int x in range(2), int y in range(2)];
```

Shared type shorthand:

```vox
List<string> sameType = [
    (string)x + ", " + (string)y;
    (int x, y; x in range(3), y in range(3));
    when x == 1 && y == 1
];
```

## Assignment clauses (2.4.0)

Typed assignment clauses can follow iterator clauses:

```vox
window.Image[] rockImages = [
    img;
    int i in range(6),
    string img = "rock" + i + ".png"
];
```

Multiple assignments run in source order and can use iterators and earlier assignments:

```vox
List<string> xs = [
    b;
    int i in range(5),
    string a = "n" + i,
    string b = a + "!"
];
Debug.log(xs); // ["n0!", "n1!", "n2!", "n3!", "n4!"]
```

Binding variables also work in `when`:

```vox
List<string> names = [
    name;
    int i in range(9),
    string name = "rock" + i + ".png",
    int odd = i % 2
    ; when odd == 1
];
```

Rules:

- All `in` variables are bound first; assignment clauses are evaluated in source order;
- An assignment declares a per-iteration local binding; it does not modify an outer variable with the same name;
- The assigned value must match the declared type, otherwise a compile-time `TypeException` is reported;
- An assignment clause is not a statement that appends to the result list; the result expression decides added elements.

## Unequal collection lengths

Multiple iterators run to the longest collection; exhausted collections are padded:

- `T?` gaps become `null`;
- non-nullable gaps become the default value (`0`, `""`, `false`).

```vox
List<string> result = [(string)x + ", " + (string)y; (int? x, y; x in range(3), y in range(2))];
Debug.log(result); // ["0, 0", "1, 1", "2, null"]
```

## Custom iterables

Any class implementing `_begin_()` whose iterator provides `_done_()`, `_current_()` and `_next_()` can be used in `foreach` and list comprehensions.
