# Type Aliases

Vox reuses `using` for type aliases; no extra `as` keyword is needed.

## `using OriginName = Alias;` — rename an existing type

The left side must be an existing type name (built-in type, user class, or imported class); the right side is the new name:

```vox
using string = Text;
Text s = "ok";
// string t = "x"; // compile error: original name is hidden
```

The hidden original reports:

```text
type name 'string' is no longer available after 'using' rename
```

Class aliases can be used with `new`, variables, fields, parameters, return types, generic arguments, `is`, and `when`.

## `using Alias = ExistingType;` — ordinary alias

When the left side is a new name, it creates an alias while the original name stays available:

```vox
using MyInt = int;
using IntList = List<int>;
```

`using` without `=` keeps its module-import meaning. Aliases only affect the compiler's type names; `typeof()` still returns the underlying runtime type name.
