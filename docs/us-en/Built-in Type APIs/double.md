# double

64-bit double-precision floating point (C++ `double`).

## API / operators
- Arithmetic: `+`, `-`, `*`, `/`; unary `+`, `-`; compound `+=`, `-=`, `*=`, `/=`.
- Comparison: `==`, `!=`, `<`, `<=`, `>`, `>=`.
- Conversions: `(int)x`, `(int64)x`, `(float)x`, `string(x)`, `typeof(x)`.
- No instance methods, no bitwise operators or `%`.

Prefer `double` for general floating-point math. It still cannot represent most decimal fractions exactly; compare with an epsilon, and use `dynamic.DynamicDouble` or fixed-point integers for money/exact decimals.
