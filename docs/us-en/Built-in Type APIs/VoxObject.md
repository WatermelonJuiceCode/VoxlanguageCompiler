# VoxObject

Marker base type for Vox built-in value types. It is not an instantiable container and is not an alias for `any`.

## Usage
- `x is VoxObject`: true for built-in values (numeric/bool/char/string, List/FinalList, Dict/FinalDict, tuple, T?, Reactive, Task, Point, ...); ordinary user classes default false; a user class explicitly inheriting `VoxObject`, or inheriting such a class, is true.
- `any.value is VoxObject` / `List<any>[i] is VoxObject` test the runtime category of held values.
- `switch` `case VoxObject:` and `when VoxObject` type guards.
- `class MyType(VoxObject)` opts a user class into the built-in-value marker hierarchy.
- No methods, fields or usable constructor; do not `new VoxObject()`.

`typeof(x)` returns a string such as `"int"`; compare with `is VoxObject`, not `typeof(x) == VoxObject`. The marker does not grant other types' APIs; see the specific type page.
