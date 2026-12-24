/-!
## limits (module)

Storage ranges for Vox's built-in numeric and boolean types.

## limits（基础类型存储范围）

Vox 内置数值类型与 bool 的存储范围常量。
用法：

```vox
using Code.limits;

Debug.log(limits.MAX_INT);    // 2147483647
Debug.log(limits.MIN_INT);    // -2147483648
Debug.log(limits.MAX_UINT8);  // 255
```

也可以 `from Code.limits using MAX_INT;` 只导入需要的常量。
-/

// int / int32: C++ int, 32-bit signed
const int MIN_INT = -2147483647 - 1;
const int MAX_INT = 2147483647;

// fixed-width signed integers
const int8 MIN_INT8 = -128;
const int8 MAX_INT8 = 127;
const int16 MIN_INT16 = -32768;
const int16 MAX_INT16 = 32767;
const int32 MIN_INT32 = -2147483647 - 1;
const int32 MAX_INT32 = 2147483647;
const int64 MIN_INT64 = -9223372036854775807 - 1;
const int64 MAX_INT64 = 9223372036854775807;

// fixed-width unsigned integers
const uint8 MIN_UINT8 = 0;
const uint8 MAX_UINT8 = 255;
const uint16 MIN_UINT16 = 0;
const uint16 MAX_UINT16 = 65535;
const uint32 MIN_UINT32 = 0;
const uint32 MAX_UINT32 = 4294967295;
const uint64 MIN_UINT64 = 0;
const uint64 MAX_UINT64 = (uint64)(-1);

// byte is the same storage type as uint8
const byte MIN_BYTE = 0;
const byte MAX_BYTE = 255;

// bool and char
const bool MIN_BOOL = false;
const bool MAX_BOOL = true;
const char MIN_CHAR = -128;
const char MAX_CHAR = 127;

// IEEE-754 single precision
const float MIN_FLOAT = -3.4028234663852886e38;
const float MAX_FLOAT = 3.4028234663852886e38;

// IEEE-754 double precision
const double MIN_DOUBLE = -1.7976931348623157e308;
const double MAX_DOUBLE = 1.7976931348623157e308;
