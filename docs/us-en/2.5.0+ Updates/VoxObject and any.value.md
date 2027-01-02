# `VoxObject` and `any.value`

Built-in Vox value types are treated as inheriting the built-in marker type `VoxObject`. Check them with `is`:

```vox
using Code;

int n = 1;
string s = "vox";
List<int> xs = [1, 2];

Debug.log(n is VoxObject, s is VoxObject, xs is VoxObject); // true true true
```

This covers numeric types (`int`, `int8`–`int64`, `uint8`–`uint64`, `byte`, `float`, `double`), `bool`, `char`, `string`, `List`, `FinalList`, `Dict`, `FinalDict`, `tuple`, built-in `T?`, `Reactive`, `Task`, and `Point`.

Custom user classes do **not** inherit `VoxObject` by default. They become `VoxObject` only when declared with that base: `class MyObject(VoxObject) { ... }`; derived classes inherit that result. Enums, functions/lambdas and `null` are not `VoxObject`. `any` itself is not a `VoxObject`, but `x is VoxObject` on an `any` checks the value stored in the box:

```vox
any a = 42;
any b = new MyClass(); // MyClass does not inherit VoxObject
Debug.log(a is VoxObject, b is VoxObject); // true false
```

## `any.value`

`any` now has a readable and writable `.value` property:

```vox
any v = 42;
Debug.log(v.value, v.value is VoxObject); // 42 true
v.value = "changed";
Debug.log(v.value is string);             // true
Debug.log(v is string);                   // true
```

It also works for `List<any>` elements: `xs[i] is VoxObject`.

`typeof()` returns a runtime type-name string, not a class object; use `x is VoxObject`, not `typeof(x) == VoxObject`.

## `switch`

`when VoxObject` works for type guards, and `case VoxObject:` is accepted as a direct type case:

```vox
any v = 42;
switch (v.value) {
    case VoxObject: Debug.log("built-in");
    default: Debug.log("other");
}
```

## Generic object address text

The generic fallback address text changed from `<object at ...>` to `<Vox object at ...>`. Class-specific forms such as `<MyClass object at ...>` are unchanged.
