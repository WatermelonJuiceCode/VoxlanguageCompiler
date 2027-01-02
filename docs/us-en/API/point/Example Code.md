# Point Example Code

[`Code.point`](point.md) exports the non-owning pointer class `Point<T>`. **You must import `Point`**: it is a class from the `Code.point` module, not a global built-in type. After importing, `Point<T>` maps to the inline C++ template `vox::VoxPoint<T>`, storing a raw pointer and the **known element range** recorded by `ref`; there is no heap allocation and no reference counting. `get`, `set`, indexing and pointer arithmetic are inline; null dereferences or accesses beyond the known range throw Vox exceptions with a Traceback.

## Import

```vox
using Code;
from Code/point using Point; // required: import the Point class from Code.point

int a = 12;
Point<int> p = ref a;

Debug.log(p.get());     // 12
Debug.log(p);           // the address, e.g. 0x7ff6...
p.set(42);              // writes a
Debug.log(a);           // 42
```

You can also write `using Code.point;` and then `point.Point<T>`; without importing `point.Point`, `Point` is just an ordinary user/module class name and gets no pointer-specific syntax. `ref` does not use `*` or `&`.

## Minimal Runnable Example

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

Save the code as a `.v` file and run it with `vox run <file name>`.

## Taking a Pointer: Variables, Fields and Writable Indexes

```vox
using Code;
from Code/point using Point;

struct Box { public int value = 5; }

int a = 12;
Point<int> variablePtr = ref a;      // variable
variablePtr.set(13);
Debug.log(a);                        // 13

Box box = new Box();
Point<int> fieldPtr = ref box.value; // field
fieldPtr.set(9);
Debug.log(box.value);                // 9

List<int> xs = [1, 2, 3];
Point<int> elementPtr = ref xs[0];   // writable index
elementPtr.set(10);
Debug.log(xs[0]);                    // 10
```

`ref` works on variables, fields and writable indexes; it cannot point to `const` storage (that is a Vox compile-time error). A single variable or field records a known range of 1 element; `ref list[i]` records the **list's current size** as its known range.

## Methods: get / set / getAddress / isNull

```vox
using Code;
from Code/point using Point;

int a = 12;
Point<int> p = ref a;

Debug.log(p.get());         // 12, dereference and read
p.set(21);                  // write to the pointed-to storage
Debug.log(a);               // 21
Debug.log(p);               // prints a 0x... address string
Debug.log(p.getAddress());  // raw numeric address as int64
Debug.log(p.isNull());      // false
Debug.log(p[0]);            // 21, indexed read
p[0] = 22;                  // indexed write, equivalent to *(p + 0) = 22
Debug.log(p.get());         // 22

Point<int> empty;           // null by default
Point<int> empty2 = null;
Debug.log(empty.isNull(), empty == null); // true true
Debug.log(empty2.isNull(), empty2 == null); // true true

if (empty) {
    Debug.log("not reached");
} else {
    Debug.log("empty is null"); // a null pointer is false as a condition
}
```

A `Point<T>` can be used directly as a boolean condition: non-null is `true`, null is `false`. `getAddress()` is for bit-level work, numeric comparison or logging a raw address; printing `p` itself gives a `0x...` string.

## Function Parameters and Return Values

```vox
using Code;
from Code/point using Point;

void addOne(Point<int> p) { p.set(p.get() + 1); }
Point<int> addressOf(ref int x) { return ref x; }

int a = 5;
addOne(ref a);                 // a ref expression is accepted directly for Point<int>
Debug.log(a);                  // 6

Point<int> p = addressOf(ref a);
p.set(10);
Debug.log(a);                  // 10
```

`Point<T>` works directly as a parameter and return type. In an initializer, an ordinary expression or a `Point<T>` parameter position, `ref a` means “take the address and produce a `Point<T>`”; this differs from the older `ref int x` reference parameter form and is decided by context.

## Pointer Arithmetic

```vox
using Code;
from Code/point using Point;

List<int> xs = [10, 20, 30, 40];
Point<int> p = ref xs[0];
Point<int> q = p + 2;           // offset forward by 2 ints -> &xs[2]
Point<int> r = 1 + p;           // n + p is supported -> &xs[1]

Debug.log(q.get());             // 30
Debug.log(r.get());             // 20
Debug.log(p[1]);                // 20
p[1] = 21;                      // equivalent to *(p + 1) = 21
Debug.log(xs[1]);               // 21

p += 1;                         // move in place to &xs[1]
Debug.log(p.get());             // 21
Debug.log(q - p);               // 1, element distance between the pointers
Debug.log(p < q, p <= q, q > p, q >= p); // true true true true
Debug.log(p == q, p != q);      // false true

Point<int> moved = p++;         // postfix: moved gets old &xs[1], p becomes &xs[2]
Debug.log(moved.get(), p.get()); // 21 30
moved = p--;                    // postfix: moved gets old &xs[2], p returns to &xs[1]
Debug.log(moved.get(), p.get()); // 30 21

Point<int> before = p - 1;      // offset backward by 1 int -> &xs[0]
Debug.log(before.get());        // 10

Point<int> nullPtr = null;
Debug.log(nullPtr == null, nullPtr != null); // true false
if (p) { Debug.log("p is non-null"); }
if (!nullPtr) { Debug.log("nullPtr is null"); }

// A one-past-the-end pointer may be formed for comparison, but dereferencing it throws
Point<int> first = ref xs[0];
Point<int> end = first + xs.size();
Debug.log(first < end);         // true
// Debug.log(end.get());        // would throw IndexOutException
```

Supported: `p + n`, `n + p`, `p - n` (still `Point<T>`, moving by `T`-sized elements), `p - q` (element distance as `int64`), `p += n`, `p -= n`, `p++`, `p--`, plus `==`, `!=`, `<`, `<=`, `>`, `>=`, `== null`, `!= null` and a direct boolean condition.

## Exception Rules for Null and Known Ranges

`get()`, `set()`, indexing and pointer arithmetic check for null and enforce the range recorded by `ref`; `getAddress()` and `isNull()` are not dereferences. The rules are:

- Dereferencing a null pointer, or doing arithmetic/indexing through one, throws `NullReferenceException`.
- Indexing, adding/subtracting, or dereferencing past the known range throws `IndexOutException`. A one-past-the-end pointer may still be formed for comparison, but dereferencing it throws.
- Subtracting pointers from different ranges throws `ValueException`.

These exceptions carry the normal Vox Traceback with the exact expression span. The code below only shows the situations that would throw (everything that throws is commented out so the program is not interrupted):

```vox
using Code;
from Code/point using Point;

int a = 1;
Point<int> nullPtr = null;
// nullPtr.get();                      // NullReferenceException
// nullPtr.set(2);                     // NullReferenceException
// nullPtr[0];                         // NullReferenceException
// Point<int> bad = nullPtr + 1;       // NullReferenceException

int b = 2;
Point<int> p = ref a;
Point<int> q = ref b;
// Debug.log(p - q);                   // ValueException (different ranges)

List<int> xs = [1, 2];
Point<int> first = ref xs[0];
// Debug.log(first[xs.size() + 1]);     // IndexOutException
// Point<int> tooFar = first + xs.size() + 1; // IndexOutException
// Point<int> end = first + xs.size();   // a one-past-the-end pointer may be formed
// Debug.log(end.get());                // IndexOutException
```

The checks **cannot** detect dangling pointers, use-after-free, pointers invalidated by list growth / destruction, or forged addresses that bypass `ref`; those remain undefined behavior.

## Lifetime and Concurrency

- `Point<T>` is non-owning: it never frees its target or extends the target's lifetime.
- The target must outlive the `Point`. Do not return a pointer to a destroyed local, to a list element after the list grows, or to an object after `quit()`.
- A `Point` can be copied; the copy holds the same address, not a copy of the data.
- The pointer itself is not a synchronization primitive; writes to the same target from multiple threads need external synchronization.
- `ref` cannot point to `const` storage; if the target is read-only that is a Vox compile-time error.

## Optional Deep Pointer Check: `vox run --point-check`

Null pointers and known-range overflows are already covered by normal runtime exceptions. For native undefined behavior that can still slip through (dangling pointers, use-after-free, elements invalidated by `List` growth / destruction, forged addresses), opt in explicitly:

```powershell
vox run main.v --point-check
```

This mode:

- runs the program in a hidden captured child process, replays stdout / stderr after it exits, and does not provide interactive stdin
- installs a native crash handler: Windows captures access violations / in-page errors, POSIX captures `SIGSEGV` / `SIGBUS`
- when a native access violation occurs, prints a `PointerCheckException` Traceback using the current Vox call frames, pointing at the offending Vox statement
- preserves the normal exit code; ordinary Vox exceptions behave as before and are not mislabeled as native pointer errors

```text
Traceback:
  File <main.v> line 11, in <top-level>
    Debug.log(p.get());
    ^^^^^^^^^^^^^^^^^^
PointerCheckException: suspected invalid pointer access (native access violation, read, fault address 0x...)
```

When combined with `--hot`, the hot host keeps its normal live output (no capture / replay); if the host hits a native pointer crash, `--point-check` prints the `PointerCheckException` Traceback after the host exits.

`--point-check` is a **best-effort** debugging tool, not a sanitizer: it catches only dangling addresses that actually trigger an OS access fault; if that memory is still readable, the program may continue or silently read garbage. Normal runs do not install this handler and pay no check-mode overhead. Use it for reproducing crashes in GUI, large or interactive programs rather than as a permanent runtime option.

## Summary

### Typical Workflow

1. Add `using Code; from Code/point using Point;` (or import the module and write `point.Point<T>`).
2. Take an address with `Point<T> p = ref variable;` / `ref box.field` / `ref list[i]`, and make sure the target outlives it.
3. Read with `p.get()`, write with `p.set(v)`, or use `p[i]` for indexed access; offset with `p + n` / `p - n` / `+=` / `-=` / `++` / `--`.
4. Check for null with `p.isNull()`, `p == null` or `if (p)` before accessing.
5. Catch ordinary Vox exceptions (`NullReferenceException` / `IndexOutException` / `ValueException`); when native UB is suspected, investigate with `vox run main.v --point-check`.

### Choosing What to Use

- Use `get()` / `set()` for dereference and write, and `p[i]` for indexed element access.
- Use `getAddress()` when you need the numeric address, `Debug.log(p)` to print it, and `isNull()` or `== null` for null checks.
- Use `p - q` for the element distance and `p + n` / `p - n` / `+=` / `-=` / `++` / `--` for movement.
- Pass and return pointers with the `Point<T>` type and `ref` expressions.

### Cautions

- **The import is required**: `from Code/point using Point;` is what enables the `Point<T>` pointer mapping and `ref` address syntax; `Point` is not a global built-in type.
- **Non-owning pointers**: `Point` does not free its target or extend its lifetime; dangling pointers, use-after-free and pointers invalidated by list growth / destruction are undefined behavior not caught by normal checks.
- **Ranges and exceptions**: null dereference or arithmetic through null throws `NullReferenceException`; going beyond the known range throws `IndexOutException` (a one-past-the-end pointer can be formed for comparison but not dereferenced); subtracting pointers from different ranges throws `ValueException`. Exceptions carry a Traceback and exact span.
- **`ref` only points to writable storage**, never `const`; do not use `*` or `&` on a `Point` — use `ref`, `get()`, `set()` and `p[i]`.
- **Copying shares the address**: a copied `Point` is an alias for the same target, not copied data; cross-thread writes need external synchronization.
- **`--point-check` is a best-effort tool, not a sanitizer**: it catches only native crashes that actually trigger an OS access fault; readable stale memory may be read silently and wrongly. Normal runs pay no extra cost; enable it only when reproducing crashes.
