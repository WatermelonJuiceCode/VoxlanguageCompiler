# bool

Boolean type with literals `true` / `false`.

## API / operators
- Logic: `!`, `&&`, `||` (short-circuit).
- Comparison: `==`, `!=`.
- Conditions: `if`, `while`, ternary expressions.
- Conversion: `string(x)` gives `"true"` / `"false"`; `typeof(x)` is `bool`.
- No instance methods.

Use bool for flags and predicate callbacks (`List.any`/`all`). For an `any` value use `a.truthy()` for Vox truthiness. Do not use integers as booleans.
