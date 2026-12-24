# Primitive Type Limits (limits.v)

`Code.limits` provides storage-range constants for Vox primitive types: signed and unsigned integers, `char`, `bool`, `float` and `double`.

```vox
using Code;
using Code.limits;

Debug.log(limits.MAX_INT);    // 2147483647
Debug.log(limits.MIN_INT);    // -2147483648
Debug.log(limits.MAX_UINT8);  // 255
```

You can also import only the constants you need:

```vox
using Code;
from Code.limits using MAX_INT, MAX_UINT64;
```

## Integer and Boolean Types

| Constant | Type | Value | Notes |
|---|---|---|---|
| `MIN_INT` / `MAX_INT` | `int` | `-2147483648` / `2147483647` | `int` is a signed 32-bit integer (same as `int32`) |
| `MIN_INT8` / `MAX_INT8` | `int8` | `-128` / `127` | 8-bit signed |
| `MIN_INT16` / `MAX_INT16` | `int16` | `-32768` / `32767` | 16-bit signed |
| `MIN_INT32` / `MAX_INT32` | `int32` | `-2147483648` / `2147483647` | 32-bit signed |
| `MIN_INT64` / `MAX_INT64` | `int64` | `-9223372036854775808` / `9223372036854775807` | 64-bit signed |
| `MIN_UINT8` / `MAX_UINT8` | `uint8` | `0` / `255` | 8-bit unsigned |
| `MIN_UINT16` / `MAX_UINT16` | `uint16` | `0` / `65535` | 16-bit unsigned |
| `MIN_UINT32` / `MAX_UINT32` | `uint32` | `0` / `4294967295` | 32-bit unsigned |
| `MIN_UINT64` / `MAX_UINT64` | `uint64` | `0` / `18446744073709551615` | 64-bit unsigned |
| `MIN_BYTE` / `MAX_BYTE` | `byte` | `0` / `255` | `byte` has the same storage as `uint8` |
| `MIN_BOOL` / `MAX_BOOL` | `bool` | `false` / `true` | Boolean values |
| `MIN_CHAR` / `MAX_CHAR` | `char` | `-128` / `127` | `char` is a signed byte with the current Windows/MinGW toolchain |

## Floating-Point Types

| Constant | Type | Value |
|---|---|---|
| `MIN_FLOAT` / `MAX_FLOAT` | `float` | `-3.4028234663852886e38` / `3.4028234663852886e38` |
| `MIN_DOUBLE` / `MAX_DOUBLE` | `double` | `-1.7976931348623157e308` / `1.7976931348623157e308` |

`MIN_FLOAT` / `MIN_DOUBLE` are the most negative finite values, not the smallest positive values.

`string`, `any`, `void` and similar types have no fixed storage maximum and are not included in this module.
