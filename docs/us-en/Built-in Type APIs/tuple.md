# tuple

Fixed-length, heterogeneous tuple. Type: `tuple[int, string]`; value: `tuple[int, string] x = (10, "hello");`.

## API
- `x[i]`: indexed read/write (`x[0] = 12` works); the index must be a compile-time constant integer.
- `x.size()`: element count (compile-time constant).
- `toString()` / `(string)x`: textual form such as `(10, hello)`.
- Convertible to `List<any>` / `any[]` with casts `(List<any>)x` / `(any[])x`.
- Assignment requires compatible element types/count; `==`/`!=` compare elementwise.
- No `push`/`pop`/`map`: length is fixed; use `List` for dynamic containers.

Use tuples for a fixed set of values of possibly different types. Variants with different element order/types are not equivalent. Indices must be constants; use `List` when indexing with a variable.
