# `const` and `const` methods

> Vox 2.1.0. This release turns `const` from "direct assignment checks only" into "checks for common indirect mutations", and adds proper support for `const` methods.

## 1. Why this update

Previously, `const` checked:

- a `const` variable cannot be reassigned;
- a `const` variable cannot directly write `x[0] = ...` / `obj.field = ...`;
- but some methods (such as container `add`) could still modify contents;
- user-defined classes had no method-level `const`, so a `const` object could not express "read-only calls".

As a result, `const` felt almost useless. 2.1.0 adds two layers:

1. **mutating-method checks for built-in containers**;
2. **method-level `const`**: read-only methods must be marked explicitly, and `const` objects may only call those methods.

---

## 2. Variable-level `const` is unchanged

```vox
const int answer = 42;

answer = 0;        // ❌ cannot assign to const variable
```

```vox
const List<int> xs = [1, 2];

xs[0] = 9;         // ❌ cannot assign to const variable
xs.add(3);         // ❌ cannot call mutating method 'add' on a const value
```

Common mutators such as `add` / `remove` / `clear` / `insert` / `append` / `push` / `sort` are rejected.

---

## 3. Writing a `const` method

Put `const` after the parameter list:

```vox
class Box {
    public int x = 0;

    public int get() const {
        return self.x;
    }

    public void set(int v) {
        self.x = v;
    }
}
```

- `get()` is marked `const`: it promises not to modify `self`;
- `set()` is not marked: it is a mutating method;
- constructors `_init_` and destructors `_del_` **cannot** be `const`.

---

## 4. A `const` object may only call `const` methods

```vox
const Box b = new Box();

Debug.log(b.get());   // ✅ get is const
b.set(2);             // ❌ cannot call non-const method 'set' on a const Box
```

The diagnostic looks like:

```text
cannot call non-const method 'set' on a const Box
— mark the method as 'const' if it does not modify self
```

For built-in containers, read methods (`size`, `indexOf`, `get`, ...) are allowed and mutating methods are rejected.

---

## 5. Inside a `const` method, `self` cannot be modified

```vox
class Box {
    public int x = 0;

    public void bad() const {
        self.x = 1;       // ❌ cannot assign to 'x' inside a const method
    }
}
```

Calling a non-`const` method on `self` is also rejected:

```vox
class Box {
    public void set(int v) { ... }

    public void bad() const {
        self.set(1);      // ❌ cannot call non-const method 'set' on a const Box
    }
}
```

A `const` method may:

- read fields of `self`;
- call other `const` methods;
- modify local variables;
- call ordinary functions that do not depend on `self`.

---

## 6. Relationship to C++ `const`

C++ `const` is **shallow**: `const std::vector` cannot `push_back`, but it does not guarantee the elements are deeply immutable. Vox `const` is the same:

- it guarantees that **the binding cannot be reassigned**;
- a `const` method records that **the method promises not to modify `self`**;
- it is not a runtime lock and not a deeply immutable object.

So:

```vox
const Box b = new Box();
```

does not turn `b` into physical read-only memory; it only makes the Vox compiler reject non-compliant writes and calls.

---

## 7. Known boundaries

1. **Not deep const**: a custom method can still modify global state, external resources, or data reached through `any`; the compiler cannot track everything.
2. **Explicit annotation is required**: a method on a custom class must be marked `const` before a `const` object can call it. This is intentional.
3. **`any` / casts can bypass checks**: compile-time checks are not a security sandbox.
4. **Inherited methods**: keep `const` signatures consistent between base and derived classes; report a concrete case if a valid inherited `const` call is rejected.

---

## 8. Migration advice

- Mark getters and query methods that do not modify `self` as `const`:
  ```vox
  public int size() const { return self.items.size(); }
  ```
- Keep methods that modify fields non-`const`:
  ```vox
  public void clear() { self.items.clear(); }
  ```
- When exporting read-only data, return `const` references or `FinalList` / `FinalDict` instead of exposing a mutable `List` / `Dict`.
- Do not treat `const` as a security boundary; it is a compile-time contract and error-prevention tool.

---

## 9. Verification

```vox
class Box {
    public int x = 0;
    public int get() const { return self.x; }
    public void set(int v) { self.x = v; }
}

const Box b = new Box();
Debug.log(b.get());   // ✅
b.set(1);             // ❌ Vox compile-time error
```

`test-104.v` passes: `ALL PASS: 208 tests`.
