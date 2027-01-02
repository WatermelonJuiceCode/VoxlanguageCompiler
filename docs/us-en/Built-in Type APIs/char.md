# char

Single-byte character (C++ `char`). Use `string` for Unicode text.

## API / operators
- Comparison: `==`, `!=`, `<`, `<=`, `>`, `>=`; assignment.
- Conversions: `(int)c` gives the byte value, `(char)n` builds a character, `string(c)` gives a one-character string.
- No instance methods.

Use `char` for single-byte/ASCII work. For UTF-8 use `string` and `string.charAt(i)` or `foreach (string ch; ch in s)`. Whether `char` is signed is platform-defined; use `(int)c` or `uint8`/`byte` when numeric interpretation matters.
