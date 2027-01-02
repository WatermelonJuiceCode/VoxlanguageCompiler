# FinalList<T>

`FinalList<T>` is the finalized-list variant of `List<T>`, used for read-only-intent data such as `range()`/`rangeReverse()` results. It inherits the public `List<T>` API.

## API
`size()`, `empty()`, `indexOf(v)`, `contains(v)`, `at(i)` / `[i]`, `foreach`; `join(sep)`, `toString()`; `slice(start?, end?, step?)` returns `FinalList<T>` (unlike List). It also inherits `any`, `all`, `each`, `map`, `extend`, `swap`, `pop`; `map` returns `List<R>`, not `FinalList<R>`. `add` is visible in the type table but should not be used conceptually.

## Use / cautions
Use `FinalList<T>` when an API requests it (e.g. `range`) or to express read-only intent. It is not a hard immutability guarantee in the current implementation: mutating inherited methods remain callable. `slice` returns `FinalList`, while `map` returns a normal `List`; convert explicitly if needed.
