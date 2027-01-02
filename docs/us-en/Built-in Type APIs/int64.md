# int64

`int64` is a 64-bit signed integer. Range: `-9223372036854775808` .. `9223372036854775807`.

## API / operators
- Arithmetic: `+`, `-`, `*`, `/`, `%`; unary `+`, `-`; `++` / `--` (prefix and postfix).
- Comparison: `==`, `!=`, `<`, `<=`, `>`, `>=`.
- Bitwise: `&`, `|`, `^`, `~`, `<<`, `>>` (signed right shift follows the underlying type; do not use it as logical shift for unsigned data).
- Compound assignment: `+=`, `-=`, `*=`, `/=`, `%=`, `&=`, `|=`, `^=`, `<<=`, `>>=`.
- Conversions: `(int)x`, `(int64)x`, etc.; `string(x)` gives decimal text; `typeof(x)` returns the type name.
- int64 has no instance methods (use `string(x)`, not `x.toString()`).

## When to use
- Use `int64` when width/signedness matters; use `int64` / `uint64` for wider values. Use `byte` / `uint8` for raw bytes. Prefer `int` for ordinary counters.
- Make signed/unsigned mixing explicit with casts.

## Cautions
- Out-of-range literals are checked; explicit casts truncate/convert and do not preserve the numeric value.
- Integer overflow can wrap or produce unexpected results; use a wider type or range checks for boundary-sensitive code.
- `%` follows C++ remainder semantics for negative operands.
- Small fixed-width integers may undergo C++ integer promotion in expressions; cast back explicitly when the width matters.
