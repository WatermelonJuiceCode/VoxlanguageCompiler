# FinalDict<K, V>

Finalized variant of `Dict<K, V>`; inherits its public API: `add`, `remove`, `clear`, `contains`, `indexOf`, `size`, `empty`, `keys`, `values`, `get(k, default)`, `at`/`[]`, `toString`, and key iteration with `foreach`.

Use for read-only intent; the current implementation still exposes mutating inherited methods, so it is not a hard immutability guarantee. Missing keys throw `IndexException` on `[]`/`at`; `get` returns the default.
