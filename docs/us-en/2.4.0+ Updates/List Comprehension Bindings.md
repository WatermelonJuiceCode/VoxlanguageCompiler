# List Comprehension Bindings (2.4.0)

List comprehensions now support typed assignment clauses after the `in` clauses:

```vox
using Code;
using Code.window;

window.Image[] rockImages = [
    img;
    int i in range(6),
    string img = "rock" + i + ".png"
];
```

Each iteration binds `i`, computes `img = "rock" + i + ".png"`, and adds `img` to the result list.

## Syntax

```vox
[ resultExpr ; int i in range(6), string img = "rock" + i + ".png" ]
```

- Iterator clause: `Type name in iterable`
- Assignment clause: `Type name = expression`
- Multiple `in` / `=` clauses are separated by commas. Iterator variables are bound first; assignment clauses are then evaluated in source order;
- An assignment clause can use current iterator variables, earlier assignment variables and outer variables;
- Its variable can be used by the result expression, `when` and `while`;
- The binding is local to the comprehension iteration; it does not modify an outer variable with the same name;
- Types are checked at compile time: `int x = "a"` raises a Vox `TypeException`.

## Example: filtering

```vox
List<string> names = [
    name;
    int i in range(9),
    string name = "rock" + i + ".png",
    int odd = i % 2
    ; when odd == 1
];
Debug.log(names); // ["rock1.png", "rock3.png", "rock5.png", "rock7.png"]
```

## Example: multiple bindings

```vox
List<string> xs = [
    b;
    int i in range(5),
    string a = "n" + i,
    string b = a + "!"
];
Debug.log(xs); // ["n0!", "n1!", "n2!", "n3!", "n4!"]
```

## Notes

- Existing `in` clause semantics, `when` / `while`, and multi-variable padding rules are unchanged;
- An assignment clause only creates a per-iteration local binding; it is not a statement that appends to the result list.
