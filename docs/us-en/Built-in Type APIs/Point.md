# Point<T>

Checked pointer/view (pointer-like but with bounds/null diagnostics). Types such as `Point<int>` come from `ref` expressions or `ref list[i]`; use it for low-level memory/array access, not as a general replacement for values.

## API
- `p.get()`: read pointed value (null/out-of-range checks throw); `p.set(value)`: write through pointer.
- `p.getAddress()`: current address as `int64`; `p.isNull()`: bool.
- `p[i]`: indexed access relative to current pointer (bounds checked).
- `p + n`, `p - n`: new offset pointer; `p += n`, `p -= n`: modify in place; `++p`/`--p`: move forward/backward.
- `p1 - p2`: distance for two pointers in the same range (`int64`).
- `==`, `!=`, `<`, `<=`, `>`, `>=`: pointer/address comparison, including with `nullptr`.
- Boolean truthiness and `toString()` (address text).

## Cautions
Use Point only for low-level APIs, reference semantics, or in-place array access. It is a view, not ownership: never keep a pointer to a variable after its scope ends, and invalidate/avoid pointers into a list after list reallocation or destruction. Bounds/null checks still throw Vox runtime exceptions; do not use Point to bypass safety. Prefer `T?` or containers for nullable/collection data.
