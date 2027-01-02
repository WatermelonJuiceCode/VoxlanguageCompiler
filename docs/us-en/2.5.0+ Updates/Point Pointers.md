# Point<T> Pointers (2.5.0)

2.5.0 is a low-level access update: alongside pixels, frames, raw handles and PCM, it adds `Point<T>`, a non-owning low-level pointer class in the `Code.point` module.

After importing `Point` from `Code.point`, `Point<T>` maps to the inline C++ template `vox::VoxPoint<T>`; without importing `point.Point`, `Point` is just an ordinary user/module class name and gets no pointer-specific syntax. It stores one raw pointer and its **known element range** from `ref`, with no heap allocation and no reference counting. `get`, `set`, indexing and pointer arithmetic remain inline operations; null accesses and out-of-range accesses through a known range throw Vox exceptions with a Traceback.

## Taking a pointer

```vox
using Code;
from Code/point using Point; // required: Point is a class from Code.point, not a global built-in

int a = 12;
Point<int> p = ref a;

Debug.log(p.get());     // 12
Debug.log(p);           // the address, e.g. 0x7ff6...
p.set(42);              // writes a
Debug.log(a);           // 42
```

`ref` works on variables, fields and writable indexes:

```vox
struct Box { public int value = 5; }

Box box = new Box();
Point<int> fieldPtr = ref box.value;
fieldPtr.set(9);
Debug.log(box.value);   // 9

List<int> xs = [1, 2, 3];
Point<int> elementPtr = ref xs[0];
elementPtr.set(10);
Debug.log(xs[0]);       // 10
```

`Point<T>` works as a function parameter and return type as well:

```vox
void addOne(Point<int> p) { p.set(p.get() + 1); }
addOne(ref a);             // a ref expression is accepted directly for a Point<T> parameter

Point<int> addressOf(ref int x) { return ref x; }
Point<int> p2 = addressOf(ref a);
```

## Methods

| Call | Return type | Meaning |
|---|---|---|
| `p.get()` | `T` | Dereference and read the target value |
| `p.set(value)` | `void` | Write `value` to the target |
| `p.getAddress()` | `int64` | Raw numeric address (for logging or bit-level work) |
| `p.isNull()` | `bool` | Whether the pointer is null |
| `Debug.log(p)` | — | Prints the `0x...` address string |
| `p[i]` | `T` | Element at offset i; readable and writable |

```vox
Debug.log(p);              // 0x7ff6...
Debug.log(p.getAddress()); // corresponding int64 address
Debug.log(p.isNull());
Point<int> empty;          // null by default
Point<int> empty2 = null;
Debug.log(empty == null, empty.isNull());
```

A `Point<T>` can also be used directly as a boolean condition: non-null is `true`, null is `false`.

## Operations

Let `p` and `q` be `Point<T>`, and `n` an integer:

| Expression | Result | Meaning |
|---|---|---|
| `p + n` / `n + p` | `Point<T>` | Offset forward by n `T` elements |
| `p - n` | `Point<T>` | Offset backward by n `T` elements |
| `p - q` | `int64` | Element distance between the two addresses |
| `p += n` / `p -= n` | `Point<T>` | Move the pointer in place |
| `p++` / `p--` | `Point<T>` | Postfix move, returning the old pointer |
| `p == q`, `p != q` | `bool` | Address equality |
| `p < q`, `p <= q`, `p > q`, `p >= q` | `bool` | Address ordering |
| `p == null` / `p != null` | `bool` | Null checks |

```vox
List<int> xs = [1, 2, 3, 4];
Point<int> p = ref xs[0];
Point<int> q = p + 2;

Debug.log(p[1]);           // 2
p[1] = 20;
Debug.log(xs[1]);          // 20

q -= 1;
Debug.log(q.get());        // 2
Debug.log(q - p);          // 1
Debug.log(p < q, p != q);  // true true
```

`get()`, `set()`, indexing and pointer arithmetic check for null and enforce the range recorded by `ref`:

- Dereferencing a null Point, or adding/indexing through one, throws `NullReferenceException`.
- Indexing, adding/subtracting, or dereferencing past the known range throws `IndexOutException`. A one-past-the-end pointer may still be formed for comparison, but dereferencing it throws.
- Subtracting pointers from different ranges throws `ValueException`.

These exceptions carry the normal Vox Traceback with the exact expression span. Every pointer obtained through `ref` knows its range: a single variable/field has 1 element; `ref list[i]` uses the list's current size.

Checks cannot detect dangling pointers, use-after-free, pointers invalidated by list growth/destruction, or forged addresses bypassing `ref`; those cases remain undefined behavior.

## Lifetime and concurrency

- `Point<T>` is non-owning: it never frees its target or extends its lifetime.
- The target must outlive the Point. Do not return a pointer to a destroyed local, to a list element after the list grows, or to an object after `quit()`.
- A Point can be copied; the copy points at the same address and does not copy the target data.
- The pointer itself is not a synchronization primitive; writes to the same target from multiple threads need external synchronization.
- `ref` cannot point to `const` storage; that is a Vox compile-time error.

## Why it maps to a runtime template

Vox has no first-class primitive for unrestricted raw-memory access. A Vox-only wrapper would have to store the address through closures/delegates or call an external function per operation, losing alias semantics and adding overhead. The implementation therefore:

- `Point` is a class in the `Code.point` module; importing `point.Point` is what enables the pointer mapping and `ref` address-expression syntax;
- uses the inline `vox::VoxPoint<T>` C++ template to store `T*` directly;
- makes `get`, `set`, indexing and operators inline, with no heap allocation, reference counting or `std::function`.

## Complete example

```vox
using Code;
from Code/point using Point;

int a = 12;
Point<int> b = ref a;

Debug.log(b.get());           // 12
Debug.log(b);                 // 0x...
b.set(21);
Debug.log(b.get() + 1);       // 22
Debug.log(b[0]);              // 21
Debug.log(b.isNull());        // false
Debug.log(b == null);         // false
```

See also: [Low-level GUI Access](Low-level%20GUI%20Access.md)

## IDE members
The Vox type shell in `Lib/Code/point.v` now declares `get()`, `set(value)`, `getAddress()` and `isNull()`, so IDE completion and type inspection can see these members while the inline `vox::VoxPoint<T>` template still provides the real behavior.

Syntax guide: [Point Pointers and ref](<../Some Syntax/Point Pointers and ref.md>)
## Optional deep pointer check: `vox run --point-check`

Null pointers and known-range overflows are already covered by normal runtime exceptions. For the remaining native undefined behavior (dangling pointers, use-after-free, elements invalidated by `List` growth/destruction, forged addresses), opt in explicitly:

```powershell
vox run main.v --point-check
```

This mode:

- runs the program in a hidden captured child process, replays stdout / stderr after it exits, and does not provide interactive stdin
- installs a native crash handler: access violations / in-page errors on Windows, `SIGSEGV` / `SIGBUS` on POSIX
- when a native access violation occurs, prints a `PointerCheckException` Traceback using the current Vox frames, pointing at the offending Vox statement
- preserves the normal exit code; ordinary Vox exceptions behave as usual and are not mislabeled as native pointer errors

```text
Traceback:
  File <main.v> line 11, in <top-level>
    Debug.log(p.get());
    ^^^^^^^^^^^^^^^^^^
PointerCheckException: suspected invalid pointer access (native access violation, read, fault address 0x...)
```

When combined with `--hot`, the hot host keeps its normal live output (no capture/replay); if the host hits a native pointer crash, `--point-check` prints the `PointerCheckException` Traceback after the host exits.

`--point-check` is a **best-effort** debugging tool, not a sanitizer: it catches only dangling addresses that actually trigger an OS access fault. If the old memory is still mapped, the program may continue or read garbage. Normal runs do not install this handler and pay no check-mode overhead. Use it for reproducing crashes in GUI, large or interactive programs rather than as a permanent runtime option.
