# 基础类型存储范围（limits.v）

`Code.limits` 提供 Vox 基础类型的存储范围常量，包括有符号/无符号整数、`char`、`bool`、`float` 和 `double`。

```vox
using Code;
using Code.limits;

Debug.log(limits.MAX_INT);    // 2147483647
Debug.log(limits.MIN_INT);    // -2147483648
Debug.log(limits.MAX_UINT8);  // 255
```

也可以只导入需要的常量：

```vox
using Code;
from Code.limits using MAX_INT, MAX_UINT64;
```

## 整数与布尔类型

| 常量 | 类型 | 值 | 说明 |
|---|---|---|---|
| `MIN_INT` / `MAX_INT` | `int` | `-2147483648` / `2147483647` | `int` 是有符号 32 位整数（等价于 `int32`） |
| `MIN_INT8` / `MAX_INT8` | `int8` | `-128` / `127` | 8 位有符号 |
| `MIN_INT16` / `MAX_INT16` | `int16` | `-32768` / `32767` | 16 位有符号 |
| `MIN_INT32` / `MAX_INT32` | `int32` | `-2147483648` / `2147483647` | 32 位有符号 |
| `MIN_INT64` / `MAX_INT64` | `int64` | `-9223372036854775808` / `9223372036854775807` | 64 位有符号 |
| `MIN_UINT8` / `MAX_UINT8` | `uint8` | `0` / `255` | 8 位无符号 |
| `MIN_UINT16` / `MAX_UINT16` | `uint16` | `0` / `65535` | 16 位无符号 |
| `MIN_UINT32` / `MAX_UINT32` | `uint32` | `0` / `4294967295` | 32 位无符号 |
| `MIN_UINT64` / `MAX_UINT64` | `uint64` | `0` / `18446744073709551615` | 64 位无符号 |
| `MIN_BYTE` / `MAX_BYTE` | `byte` | `0` / `255` | `byte` 与 `uint8` 使用相同存储 |
| `MIN_BOOL` / `MAX_BOOL` | `bool` | `false` / `true` | 布尔值 |
| `MIN_CHAR` / `MAX_CHAR` | `char` | `-128` / `127` | 当前 Windows/MinGW 工具的 `char` 是有符号字节 |

## 浮点类型

| 常量 | 类型 | 值 |
|---|---|---|
| `MIN_FLOAT` / `MAX_FLOAT` | `float` | `-3.4028234663852886e38` / `3.4028234663852886e38` |
| `MIN_DOUBLE` / `MAX_DOUBLE` | `double` | `-1.7976931348623157e308` / `1.7976931348623157e308` |

`MIN_FLOAT` / `MIN_DOUBLE` 表示最负的有限值，而不是最小正数。

`string`、`any` 和 `void` 等类型没有固定存储上限，因此不在本模块中提供 `MAX_*` 常量。
