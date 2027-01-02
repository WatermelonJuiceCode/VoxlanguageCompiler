# Built-in Type APIs

This directory documents the API of every Vox built-in type: instance methods, properties/indexing, operators, and conversions. Ordinary functions such as `string(x)` and `typeof(x)` are mentioned on the relevant type pages.

Types: [int](int.md), [int8](int8.md), [int16](int16.md), [int32](int32.md), [int64](int64.md), [uint8](uint8.md), [uint16](uint16.md), [uint32](uint32.md), [uint64](uint64.md), [byte](byte.md), [float](float.md), [double](double.md), [bool](bool.md), [char](char.md), [string](string.md), [List](List.md), [FinalList](FinalList.md), [Dict](Dict.md), [FinalDict](FinalDict.md), [tuple](tuple.md), [any](any.md), [VoxObject](VoxObject.md), [Reactive](Reactive.md), [Task](Task.md), [Point](Point.md), [void](void.md).

Quick guide:
- Prefer `int` for ordinary integers, fixed-width types (`int64`, `uint32`, ...) when range or platform width matters.
- Use `string` for text; use `byteSize()` / `byteAt()` / `byteSubstr()` only when raw UTF-8 bytes are really needed.
- Prefer `List<T>` / `Dict<K,V>` when element types are known; use `List<any>` when values really vary.
- Callbacks for `map` / `each` / `any` / `all` are best declared through explicitly typed function variables.
- `FinalList` / `FinalDict` are intended as finalized containers, but the current implementation still inherits mutating methods; do not treat them as a hard immutability guarantee.
