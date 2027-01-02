# any

A type-erased dynamic value box. It can hold built-in values, user-class objects, containers, functions, etc. `any` itself is **not** `VoxObject`; use `x is VoxObject` to test whether the held value is a built-in type, and `typeof(x)` / `x.typeName()` for the runtime type name.

## Core API
- `x.value`: actual value (reading it is equivalent to reading `x`); assignable (`x.value = ...`) and usable with `is`/`switch` type tests.
- `x.toString()`, `x.typeName()`, `x.isNull()`, `x.truthy()`.
- `x.read(name)` / `x.write(name, value)`: runtime public field/property read/write.
- `x.call(name, args...)`: runtime method call by name; variable argument count.
- `x.destroy()`: destroy the held object according to its lifetime rules.

## Dynamically forwarded methods
String family: `toUpper`, `toLower`, `trim`, `trimStart`, `trimEnd`, `startsWith`, `endsWith`, `contains`, `indexOf`, `lastIndexOf`, `replace`, `split`, `charCount`, `charAt`, `byteSize`, `byteAt`, `padLeft`, `padRight`, `repeat`, `reverse`, `codeAt`, `format`, `insert`, `erase`.
Container family: `size`, `empty`, `contains`, `keys`, `values`, `at`, `get`, `add`, `join`.
Numeric family: `add`, `sub`, `mul`, `div`, `mod`, `neg` (also Any operator/comopund variants). Check the actual type with `is`/`typeof` first; a wrong dynamic type fails at runtime.

## Conversions / type tests
`(T)x` / `try_cast<T>(x)` (failure throws/returns empty according to the conversion syntax). `x is int`, `x is string`, `x is SomeClass`, `x is VoxObject`; `case Type:` / `when Type` in `switch`. `List<any>[i]` remains `any`; cast or switch before concrete operations.

## Cautions
Use `any` only for heterogeneous collections, reflection and dynamic calls; prefer concrete types/`List<T>` when known. Check `isNull()`/`truthy()`/type before accessing. See [Any Type](../Some%20Syntax/Any%20Type.md).
