# self, Expression Bodies and Magic Methods

2.3.0 adds compile-time checks for `self`, brace-less method bodies, and magic method signatures.

## self

`self` is the current object. The generated C++ uses `(*this)`; Vox code never sees the raw `this` pointer.

```vox
class Counter {
    private int value = 0;

    public void inc() {
        self.value += 1;
    }

    public int get() const {
        return self.value;
    }
}
```

Rules:

- `self` is only valid in instance methods; using it in a static method is a Vox TypeException;
- assigning to `self` is rejected;
- `return self` requires the method return type to be the current class or `self`;
- `self` can be captured in a `ref` lambda:

```vox
class Counter {
    private int value = 1;

    public int get() {
        int() f = int() => ref {
            return self.value;
        };
        return f();
    }
}
```

Invalid examples:

```vox
class C {
    public static int f() { return self; }
}

class C {
    public int f() { return self; }
}
```

## Magic operators cannot call themselves

Writing self + o inside _add_ (or the matching operator inside _sub_/_mul_/_div_/_mod_) calls the same magic method again, recursing until stack overflow. The process then exits silently with no output.

The compiler now reports:

`	ext
TypeException: Class._add_() uses '_add_' on self and o — this recursively calls itself forever.
` 

Construct and return a new object instead.

## Expression bodies

A method or function can omit `{}` and write `return expression` directly:

```vox
class C {
    public int add(int x) return x + 1;
    public string name() const return "C()";
}
```

A trailing `const` is accepted, and the expression body still applies.

Braced bodies keep working as before.

## Magic methods

Every magic method has a fixed signature. Violations produce a Vox TypeException at compile time instead of leaking into C++.

| Method | Signature |
|---|---|
| `_init_` | constructor, returns `void`, cannot `return self` |
| `_new_` | conversion constructor, **exactly 1 parameter**, returns `void` |
| `_del_` | no parameters, returns `void` |
| `_string_` | no parameters, returns `string` |
| `_bool_` | no parameters, returns `bool` |
| `_int_` / `_char_` / `_float_` / `_double_` | no parameters, matching return type |
| `_hash_` | no parameters, returns `int64` |
| `_list_` / `_finalList_` | no parameters, matching container |
| `_dict_` / `_finalDict_` | no parameters, matching container |
| `_index_` | one `int` parameter, returns the element |
| `_call_` | any parameters, non-void return |
| `_neg_` | no parameters, returns the current class |
| `_not_` | no parameters, non-void return |
| `_eq_` / `_ne_` / `_lt_` / `_le_` / `_gt_` / `_ge_` | one current-class parameter, returns `bool` |
| `_add_` / `_sub_` / `_mul_` / `_div_` / `_mod_` | one current-class parameter, returns the current class |
| `_startWith_` / `_endWith_` | no parameters, returns `void` |

### `_init_` and `_new_`

```vox
class Distance {
    public int meters = 0;

    public void _new_(int m) {
        self.meters = m;
    }

    public void _init_(int a, int b) {
        self.meters = a + b;
    }
}

Distance a = 10;        // _new_
Distance b = 10, 5;     // _init_(10, 5)
```

- `_new_` takes exactly one parameter;
- when both exist, `_init_` must return `void` and cannot `return self`;
- `Class cls = 10, 5;` calls `_init_(10, 5)`;
- a class with only a one-parameter `_new_` rejects `Class cls = 10, 5;` with:

```text
ArgumentException: class 'C' has no constructor, but 2 argument(s) were given
```

### Calling lambda variables

Calls through a function-typed variable check the argument count:

```vox
int(int) f = int(int x) => { return x; };
int y = f(1, 2);
```

```text
ArgumentException: function variable 'f' expects 1 argument(s), got 2
```
