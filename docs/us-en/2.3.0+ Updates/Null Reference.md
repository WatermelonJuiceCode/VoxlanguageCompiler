# Null Reference Checks (`NullReferenceException`)

In Vox, classes with `_del_`, abstract classes and classes with subclasses are represented
as `std::shared_ptr<T>` in C++. Accessing a member on a `null` pointer used to crash with a
segfault (window disappears, no error); now it throws `NullReferenceException`, which can be
caught and comes with a full Vox traceback.

## When it triggers

```vox
class Node {
    public int value = 1;
    public void _del_() {}
}

class Holder {
    public Node node;   // null by default
}

Holder h = new Holder();
Debug.log(h.node.value);   // ← here
```

Output:

```
Traceback:
  File <main.v> line 12, in <top-level>
    Debug.log(h.node.value);
    ^^^^^^^^^^^^^^^^^^^^^^^
NullReferenceException: null reference: 'h.node' is null (did you forget 'new'?)
```

Fix: initialize the field.

```vox
class Holder {
    public Node node = new Node();
}
```

## Catching it

```vox
try {
    Debug.log(h.node.value);
} catch (NullReferenceException e) {
    Debug.log("null reference: " + e.message());
}
```

`NullReferenceException` is a built-in exception, just like `IndexException` /
`TypeException`; it can also be caught by `Exception`.

## Scope

- Checks apply to **`shared_ptr` dereferences**: `obj.field`, `obj.method()`, and after a
  `weak` field is `lock()`-ed;
- `self` / `super` / `other` are references, not `shared_ptr`, so they are not checked;
- value-type classes (no `_del_`, no subclasses) store fields by value — no null to check.
