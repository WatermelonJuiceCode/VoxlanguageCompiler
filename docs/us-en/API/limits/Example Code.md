# limits Example Code

[`Code.limits`](limits.md) exports only constants: the storage ranges of Vox primitive integers, `char`, `bool`, `float` and `double`. There are no classes or top-level functions. The examples below are grouped by type and touch every constant at least once.

## Import

```vox
using Code;
using Code.limits;

Debug.log(limits.MAX_INT);
```

With the whole module imported, write `limits.MIN_INT`. You can also import only the constants you need:

```vox
using Code;
from Code.limits using MIN_INT, MAX_UINT64;

Debug.log(MIN_INT, MAX_UINT64);
```

## Minimal Runnable Example

```vox
using Code;
using Code.limits;

Debug.log("int   : ", limits.MIN_INT, " .. ", limits.MAX_INT);
Debug.log("uint8 : ", limits.MIN_UINT8, " .. ", limits.MAX_UINT8);
Debug.log("bool  : ", limits.MIN_BOOL, " .. ", limits.MAX_BOOL);
```

Save the code as a `.v` file and run it with `vox run <file name>`.

## Signed Integers

```vox
using Code;
using Code.limits;

Debug.log("int   : ", limits.MIN_INT, " .. ", limits.MAX_INT);
Debug.log("int8  : ", limits.MIN_INT8, " .. ", limits.MAX_INT8);
Debug.log("int16 : ", limits.MIN_INT16, " .. ", limits.MAX_INT16);
Debug.log("int32 : ", limits.MIN_INT32, " .. ", limits.MAX_INT32);
Debug.log("int64 : ", limits.MIN_INT64, " .. ", limits.MAX_INT64);
```

`int` and `int32` share the same signed 32-bit range; `MIN_INT64` / `MAX_INT64` cover the full `int64` range.

## Unsigned Integers, byte, bool and char

```vox
using Code;
using Code.limits;

Debug.log("uint8 : ", limits.MIN_UINT8, " .. ", limits.MAX_UINT8);
Debug.log("uint16: ", limits.MIN_UINT16, " .. ", limits.MAX_UINT16);
Debug.log("uint32: ", limits.MIN_UINT32, " .. ", limits.MAX_UINT32);
Debug.log("uint64: ", limits.MIN_UINT64, " .. ", limits.MAX_UINT64);

byte loByte = limits.MIN_BYTE;
byte hiByte = limits.MAX_BYTE;
Debug.log("byte  : ", (int)loByte, " .. ", (int)hiByte);
Debug.log("bool  : ", limits.MIN_BOOL, " .. ", limits.MAX_BOOL);
Debug.log("char  : ", (int)limits.MIN_CHAR, " .. ", (int)limits.MAX_CHAR);
```

`byte` has the same storage as `uint8`. With the current Windows/MinGW toolchain, `char` is a signed byte. Printing `char` directly shows text, so it is cast to `int` here to display the numeric bounds.

## Floating-Point Types

```vox
using Code;
using Code.limits;

Debug.log("float : ", limits.MIN_FLOAT, " .. ", limits.MAX_FLOAT);
Debug.log("double: ", limits.MIN_DOUBLE, " .. ", limits.MAX_DOUBLE);
```

`MIN_FLOAT` / `MIN_DOUBLE` are the most negative finite values, not the smallest positive values; their magnitudes equal those of the matching `MAX_*` constants.

## Practical Use: Range Checks

```vox
using Code;
using Code.limits;

int id = 42;

// Check that a value fits in the int range
if (id > limits.MIN_INT && id < limits.MAX_INT) {
    Debug.log("id is inside the int range");
}

// Clamp a raw value into 0..255 before storing it in a byte
int raw = -5;
if (raw < 0) { raw = 0; }
if (raw > (int)limits.MAX_BYTE) { raw = (int)limits.MAX_BYTE; }
byte b = (byte)raw;
Debug.log((int)b);
```

## Summary

### Typical Workflow

1. Add `using Code;` and `using Code.limits;` (or `from Code.limits using ...` to pull in just the constants you need).
2. Use `limits.MIN_*` / `limits.MAX_*` for input validation, serialization checks or buffer sizing.
3. Keep both sides of an expression in the same type, especially the `uint64` `MAX_UINT64`.

### Choosing What to Use

- The module has no methods or classes, only constants; every type has a matching `MIN_*` and `MAX_*` pair.
- For the signed 32-bit bound, `MAX_INT` and `MAX_INT32` are equivalent; for unsigned 8-bit use `MAX_UINT8` or `MAX_BYTE`.
- Import only a few constants with `from Code.limits using ...`; otherwise use `using Code.limits;` and qualify with `limits.`.

### Cautions

- **`MIN_*` does not mean “smallest positive value”**: for floating point especially, `MIN_FLOAT` / `MIN_DOUBLE` are large-magnitude negative values.
- **Signedness of `char` is toolchain-dependent**: it is `-128..127` under the Windows/MinGW toolchain this documentation targets; do not assume the same elsewhere.
- **`int` is `int32` and `byte` has the same storage as `uint8`**; do not treat those names as different widths.
- **`MAX_UINT64` comes from `(uint64)(-1)` in the source**; converting that unsigned value to `int64` overflows, so keep both sides of a comparison in the same type.
- **There are no limit constants for `string` / `any` / `void`**: those types have no fixed storage bound.
- **These are constants, not runtime configuration**; changing them means editing the source module.
