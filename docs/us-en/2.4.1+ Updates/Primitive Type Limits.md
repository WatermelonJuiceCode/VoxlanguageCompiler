# Primitive Type Limits (2.4.1)

2.4.1 adds the `Code.limits` standard-library module with storage upper/lower limits such as `MAX_INT`, `MAX_UINT64`, `MAX_FLOAT` and `MAX_DOUBLE`.

```vox
using Code;
using Code.limits;

Debug.log(limits.MAX_INT);    // 2147483647
Debug.log(limits.MAX_UINT8);  // 255
Debug.log(limits.MAX_FLOAT);  // 3.4028234663852886e38
```

It provides `MIN_*` / `MAX_*` constants for `int8/16/32/64`, `uint8/16/32/64`, `int`, `byte`, `bool`, `char`, `float` and `double`. `int` is a 32-bit `int32`; `MIN_FLOAT` / `MIN_DOUBLE` are the most negative finite values.

See `docs/us-en/API/limits/limits.md` for the full table.
