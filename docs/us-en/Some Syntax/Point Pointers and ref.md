# Point Pointers and `ref`

`Point<int> fieldPtr = ref box.value;` is valid syntax since 2.5.0. `Point<T>` is a non-owning pointer class exported by the `Code.point` module and requires importing `point.Point`. In initializers, expressions and `Point<T>` parameter positions, `ref` means "take the address of this lvalue"; it does not use `*` or `&`. Without importing `point.Point`, `Point` is an ordinary class name and none of this pointer syntax is enabled.

```vox
using Code;
from Code/point using Point; // required: import the class from Code.point (also gives IDE member info)

class Box {
    public int value = 5;
}

Box box = new Box();
Point<int> fieldPtr = ref box.value;
fieldPtr.set(9);
Debug.log(box.value); // 9
Debug.log(fieldPtr);  // 0x...
```

## Address-of forms

`ref` only points to writable lvalues:

```vox
int a = 12;
Point<int> p = ref a;       // variable

Box box = new Box();
Point<int> fieldPtr = ref box.value; // field

List<int> xs = [1, 2, 3];
Point<int> elementPtr = ref xs[0]; // list element
```

Null pointers:

```vox
Point<int> empty;          // null by default
Point<int> empty2 = null;
Debug.log(empty.isNull(), empty == null);
```

`Debug.log(b)` prints an address such as `0x...`; `b.getAddress()` returns the numeric `int64` address.

## Members

| Syntax | Result | Meaning |
|---|---|---|
| `p.get()` | `T` | Dereference and read |
| `p.set(value)` | — | Write the pointed-to storage |
| `p.getAddress()` | `int64` | Raw address value |
| `p.isNull()` | `bool` | Whether it is null |
| `p[i]` | `T` | Index by element offset; readable and writable |

The `get`, `set`, `getAddress` and `isNull` members are declared in the `Point` class from `Code.point`; `point.Point` must be imported to use the type and its members, and only then does the compiler map it as a pointer.

## Pointer operations

```vox
List<int> xs = [10, 20, 30, 40];
Point<int> p = ref xs[0];
Point<int> q = p + 2;       // move forward by 2 T elements

Debug.log(q.get());          // 30
Debug.log(p[1]);             // 20
p[1] = 21;                   // same as *(p + 1) = 21
Debug.log(xs[1]);            // 21

p += 1;                      // move to the next element
Debug.log(p.get());          // 21
Debug.log(q - p);            // 1, number of elements apart
Debug.log(p < q, p == q);    // true false

p++;                         // postfix increment, returns the old pointer
p--;                         // postfix decrement

Point<int> n = p + 1;
Debug.log(n == null, p != null, n.isNull());
```

Supported:

- `p + n`, `n + p`, `p - n`: remain `Point<T>`, moving by `sizeof(T)` per element
- `p - q`: difference in number of `T` elements (`int64`)
- `p += n`, `p -= n`, `p++`, `p--`
- `==`, `!=`, `<`, `<=`, `>`, `>=`
- `p == null`, `p != null`
- Direct truthiness: `if (p)` is non-null, `if (!p)` is null

After `Point<int> p = ref a;`, `p + 1` is only an address offset. `ref` records the known range (1 element for a single variable/field; the list's current size for `ref list[i]`); out-of-range pointer arithmetic/indexing and null dereferences throw Vox exceptions with a Traceback.

## Function parameters and returns

```vox
void addOne(Point<int> p) {
    p.set(p.get() + 1);
}

int a = 5;
addOne(ref a);       // ref a as a Point<int> argument
Debug.log(a);        // 6

Point<int> addressOf(ref int x) {
    return ref x;    // returns Point<int> pointing to x
}

Point<int> q = addressOf(ref a);
q.set(10);
Debug.log(a);        // 10
```

Do not confuse this with the older **ref parameter** form:

```vox
void bump(ref int x) { x += 1; }
int a = 1;
bump(ref a);         // ref parameter for bool/int, passed by reference as before
```

Both forms use `ref`; context decides: when passed to a `ref` parameter it is a reference argument; in an initializer, ordinary expression or `Point<T>` argument position it is address-of and produces `Point<T>`.

## Limitations

- `Point<T>` is non-owning and does not extend the target's lifetime; the pointer becomes invalid after the target is destroyed.
- `ref` cannot point to `const` storage.
- Dereferencing a null pointer (`get()`, `set()`, `p[i]`, or arithmetic on a null pointer) throws `NullReferenceException`.
- Indexing/arithmetic past the range recorded by `ref`, or dereferencing a one-past-the-end pointer, throws `IndexOutException`; subtracting pointers from different ranges throws `ValueException`. All of these carry a Vox Traceback.
- Dangling pointers, use-after-free, and pointers invalidated by list growth/destruction still cannot be detected and remain undefined behavior.
- `*` and `&` operators do not apply to `Point<T>`; use `ref`, `get()`, `set()` and `p[i]`.

See also: [Point Pointers](<../2.5.0+ Updates/Point Pointers.md>)

## Optional hidden crash check

The remaining native undefined behavior can be investigated with the hidden captured mode:

```powershell
vox run main.v --point-check
```

It catches native crashes that actually trigger an OS access violation and prints a `PointerCheckException` Traceback using the current Vox frames. This is best-effort: dangling memory that is still readable may not crash and will not be reported. See [Point Pointers](<../2.5.0+ Updates/Point Pointers.md>) for details.
