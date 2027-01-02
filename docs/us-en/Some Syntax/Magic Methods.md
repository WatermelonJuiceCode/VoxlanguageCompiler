# Magic Methods Reference

This is the complete reference for Vox class magic methods. For an introduction, see [Basic Syntax](Basic%20Syntax.md).

Magic methods use the `_xxx_` naming convention and must be `public`. The compiler validates each magic method's parameter count, parameter types and return type at compile time; an invalid signature is reported as a Vox `TypeException`, not a C++ error.

## 1. Constructor Calls vs Instance Calls

| Expression | Compile-time interpretation | Argument match | On mismatch |
|---|---|---|---|
| `new Class(args)` | Instantiation | `_init_` overloads only (structs also have automatic constructor parameters) | `ArgumentException` |
| `Class(args)` | Instantiation via class-name shorthand (warns; prefer `new`) | `_init_` only | `ArgumentException` |
| `obj(args)` where `obj` is an instance | Instance call | That class's `_call_` overloads only | No `_call_`: `TypeException`; bad arguments: `ArgumentException` |
| `Class x = value`, assignment, function argument, return value | Single-argument conversion constructor | The single argument accepted by `_new_` | `TypeException` / `ArgumentException` |

Key rules:

- **A class name is not an instance.** `Class(...)` and `new Class(...)` never call `_call_`. `_call_` is only triggered through an instance: `obj(...)`.
- **There is no precedence contest when both could match.** `Class(args)` consults `_init_`; `obj(args)` consults `_call_`. Even when a class has both an `_init_` and a `_call_` with matching arguments, a class-name call still only constructs, and an instance call still only uses `_call_`.
- **There is no fallback.** If `Class(args)` matches no `_init_` overload, it reports `no matching constructor for 'Class'` even if a `_call_` overload would accept those arguments.
- **No `_init_`.** A class with no `_init_` can be default-constructed with `new Class()` / `Class()` when no arguments are given. Any argument produces `class 'Class' has no constructor, but N argument(s) were given`, whether or not the class has `_call_`.
- **`new Class(...)` is always instantiation.** It does not call `_call_`, and it does not use `_new_` as an `_init_` argument list. `_new_` only performs single-value conversion such as `Class x = value`.
- The shorthand `Class(...)` emits a “without `new`” warning; prefer `new Class(...)`.

```vox
class Class {
    public int base = 0;
    public void _init_(int x) { self.base = x; }
    public int _call_(int x, int y) { return self.base + x + y; }
    public void _new_(string s) { self.base = 0; } // only for single-value conversion
}

Class a = Class(5);      // construction: _init_(5)
Class b = new Class(6);  // construction: _init_(6)
Debug.log(a(1, 2));      // 8: instance call to _call_(1, 2)
// Writing Class(1, 2) reports a compile-time ArgumentException: no matching _init_, no fallback to _call_
```

## 2. Complete Signature Table

| Method | Parameters | Return | Trigger |
|---|---|---|---|
| `_init_` | Constructor parameters, overloadable | `void` (legacy `self` constructor marker is still accepted) | `new Class(...)` / `Class(...)` |
| `_del_` | 0 | `void` | scope exit / `delete` / end of `with` |
| `_new_` | **Exactly 1**, not variadic | `void` | `Class x = value`, assignment, argument, return value |
| `_startWith_` / `_endWith_` | 0 | `void` | `with` entry / exit; implement as a pair |
| `_string_` | 0 | `string` | `(string)obj`, string concatenation, logging |
| `_bool_` | 0 | `bool` | `if (obj)`, `&&`, `||`, `(bool)obj` |
| `_int_` | 0 | `int` | `(int)obj` |
| `_char_` | 0 | `char` | `(char)obj` |
| `_float_` | 0 | `float` | `(float)obj` |
| `_double_` | 0 | `double` | `(double)obj` |
| `_hash_` | 0 | `int64` | `Dict` / `FinalDict` keys |
| `_list_` | 0 | `List<...>` | conversion to `List<T>` |
| `_finalList_` | 0 | `FinalList<...>` | conversion to `FinalList<T>` |
| `_dict_` | 0 | `Dict<...>` | conversion to `Dict<K, V>` |
| `_finalDict_` | 0 | `FinalDict<...>` | conversion to `FinalDict<K, V>` |
| `_index_` (getter) | **1**; any index key type | **Must not be `void`**; returns the element | `obj[index]` |
| `_index_` (setter) | **2**: `(index, value)` | Any value or `void`; assignment ignores the return value | `obj[index] = value` |
| `_call_` | Any parameters; overloadable, defaults/named/variadic allowed | Must not be `void` | `obj(args)` |
| `_neg_` | 0 | Current class | `-obj` |
| `_not_` | 0 | Non-`void` | `!obj` |
| `_eq_` / `_ne_` / `_lt_` / `_le_` / `_gt_` / `_ge_` | Exactly 1, of the current class | `bool` | `==` / `!=` / `<` / `<=` / `>` / `>=` |
| `_add_` / `_sub_` / `_mul_` / `_div_` / `_mod_` | Exactly 1, of the current class | Current class | `+` / `-` / `*` / `/` / `%` |
| `_begin_` | 0 | Iterator object (non-`void`) | `foreach` start |
| `_done_` | 0 | `bool` | `foreach` termination |
| `_current_` | 0 | Non-`void`; current element | `foreach` element read |
| `_next_` | 0 | `void` | `foreach` advance |

Additional constraints:

- Magic methods with a fixed parameter count cannot declare variadic parameters (`~T args`); `_call_` may.
- `_index_` parameters cannot have defaults or be variadic; `_index_` takes either one or two parameters.
- Operator magic methods require the current class as their single parameter; a wrong return type is reported at the class definition.
- `_new_` cannot be variadic; zero or more than one parameters report `._new_() must take exactly 1 parameter`.
- `_begin_` / `_done_` / `_current_` / `_next_` are also validated at the class definition, so bad signatures cannot leak into generated `foreach` C++.

## 3. `_index_`: Reading and Assigning

`_index_` can have two kinds of overloads, distinguished by parameter count:

```vox
class IndexBox {
    public int store = 0;
    public string text = "";

    // Getter: one parameter, non-void return
    public int _index_(int i) { return i * 10; }
    public bool _index_(bool b) { return !b; }
    public string _index_(string k) { return k + "!"; }

    // Setter: two parameters (index, value)
    public int _index_(int i, int v) { self.store = i + v; return self.store; }
    public int _index_(string k, int v) { self.store = v; self.text = k; return self.store; }
}

IndexBox box = new IndexBox();
int a = box[2];              // 20: _index_(int)
bool b = box[true];          // false: _index_(bool)
string s = box["hi"];        // "hi!": _index_(string)
box[3] = 7;                  // _index_(int, int), store == 10
box["key"] = 9;              // _index_(string, int), store == 9, text == "key"
```

Compile-time rules:

- A read `obj[index]` requires a one-parameter getter whose first parameter accepts the index type; otherwise the index expression reports `TypeException: no matching '_index_' getter ...`.
- An assignment `obj[index] = value` requires a two-parameter setter matching both the index type and value type. A class with only getters reports `has no two-parameter '_index_' setter`; unmatched arguments report `no matching '_index_' setter ...`. Reading from a class that only has a setter reports a getter mismatch.
- Overloads use Vox assignability; **an exact type match wins over a conversion**. For example, when both `_index_(bool)` and `_index_(string)` exist, `box["hi"]` selects the `string` overload rather than treating the literal as convertible to `bool`.
- The getter result type comes from the selected overload; different key types can return different types.
- Compound assignment through a custom `_index_` is not supported yet (`box[i] += 1`). It reports Vox `TypeException: compound assignment through custom '_index_' is not supported`; write `box[i] = box[i] + 1` instead.

## 4. `_call_` and Construction Examples

```vox
class Adder {
    public int base = 10;
    public int _call_(int x) { return self.base + x; }
    public int _call_(int x, int y = 1) { return self.base + x + y; }
}

Adder a = new Adder();
Debug.log(a(5));      // 15: _call_(int)
Debug.log(a(5, y=2)); // 17: _call_(int, int), named argument
```

- `obj(args)` resolves parameter count and types against `_call_` overloads at compile time; unmatched arguments report `ArgumentException`.
- If the class has no `_call_`, `obj(args)` reports `TypeException: class '...' has no '_call_' method, so '...' cannot be called`.
- When an instance of a class declaring `_call_` is boxed in `any`, `a(args)` still dispatches to `_call_` through reflection; `_call_` overloads with `ref` or variadic parameters are not part of reflection-based dynamic dispatch (direct instance calls still work).
- `Class(args)` and `new Class(args)` consult `_init_` only; do not use them to invoke `_call_`. See section 1.

## 5. Shared Ownership

Classes defining `_del_` use shared ownership for their variable representation. All the magic methods above—including `_call_`, typed `_index_` reads/writes, conversions, `_new_` conversion, `_hash_` dictionary keys and custom iteration—work for both shared-owned and ordinary value classes.

## 6. Iterator Protocol (Lazy)

`foreach` and list comprehensions pull elements through `_begin_` / `_done_` / `_current_` / `_next_`: entering the loop only creates iterator state, each iteration reads the current element, and `_next_` runs after the body. See [Iterator Protocol](<Iterator Protocol.md>) for the complete contract, an infinite-sequence example, multi-variable loops and the generated C++.
