# float

32-bit single-precision floating point (C++ `float`).

## API / operators
- Arithmetic: `+`, `-`, `*`, `/`; unary `+`, `-`; compound `+=`, `-=`, `*=`, `/=`.
- Comparison: `==`, `!=`, `<`, `<=`, `>`, `>=`.
- Conversions: `(int)x`, `(int64)x`, `(double)x`, `string(x)`, `typeof(x)`.
- No instance methods, no integer bitwise operators or `%`.

Use `float` when an API asks for it (audio samples, graphics) or memory matters; prefer `double` for general/high-precision calculations. Floating point is inexact: compare with an epsilon instead of direct `==` on computed values.
