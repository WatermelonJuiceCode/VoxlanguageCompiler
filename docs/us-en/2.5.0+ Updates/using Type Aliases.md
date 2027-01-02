# `using` Type Aliases and Renames

`using` can now declare type aliases in addition to importing modules.

## Rename an existing type

```vox
using string = Text;

Text s = "hello"; // OK
string t = "x";   // NameException: type name 'string' is no longer available after 'using' rename
```

`using OriginName = Alias;` renames an existing type to `Alias` and hides `OriginName` for subsequent type positions. It works for built-in types and user classes, including `new Alias(...)` and generic arguments. Aliases are compile-time only and `typeof()` still reports the underlying real type name.

## Conventional alias name direction

The other direction is also accepted when the left side is a new name:

```vox
using MyInt = int;
using IntList = List<int>;
```

This keeps the original name available.

See `docs/zh-cn/一些语法/类型别名.md` and the Chinese update document for full details.
