# 任意精度数字（dynamic.v）

`Code.dynamic` 提供两个「想多大就多大」的数字类型：`DynamicInt` 存任意长度的整数，`DynamicDouble` 在它上面加一个小数位数 `scale`，用来做高精度小数运算。它们支持常见的 `+`、`-`、`*`、`/`、`%` 和比较运算，适合处理超出 `int64` / `double` 范围的数值。

```vox
using Code;
using Code.dynamic;
```

> 调用时使用 `dynamic.` 前缀，例如 `dynamic.DynamicInt`。如果想直接写 `DynamicInt`，可以改用 `using Code.dynamic.*;`。

---

## 1. 最小示例

```vox
using Code;
using Code.dynamic;

// 大整数
dynamic.DynamicInt a = new dynamic.DynamicInt("123456789012345678901234567890");
dynamic.DynamicInt b = new dynamic.DynamicInt(1000);

dynamic.DynamicInt sum = a + b;
dynamic.DynamicInt quotient = a / b;
Debug.log(sum);
Debug.log(quotient);

// 高精度小数
dynamic.DynamicDouble x = new dynamic.DynamicDouble("1.0");
dynamic.DynamicDouble y = new dynamic.DynamicDouble("3.0");
Debug.log(x / y);   // 0.33333333333333333333
```

---

## 2. `dynamic.DynamicInt`

### 2.1 字段

| 字段 | 类型 | 说明 |
|---|---|---|
| `digits` | `List<int>` | 以 10000 为基数的「小端」分组，`digits[0]` 是最低四位 |
| `isNegative` | `bool` | 是否为负数 |

字段是公开的，但**不建议手动修改**：`digits` 需要保持无前导零、每项在 `0..9999` 之间，否则运算结果会出错。

### 2.2 构造

| 写法 | 说明 |
|---|---|
| `new DynamicInt()` | 零值 |
| `new DynamicInt(int val)` | 从内置 `int` 构造（负数也可以） |
| `new DynamicInt(string s)` | 从十进制字符串构造，允许开头的 `-` |

```vox
dynamic.DynamicInt zero = new dynamic.DynamicInt();
dynamic.DynamicInt small = new dynamic.DynamicInt(-42);
dynamic.DynamicInt huge = new dynamic.DynamicInt("999999999999999999999999999999");
```

`DynamicInt` 还提供了 `_new_(int)` 和 `_new_(string)` 转换构造，所以声明或赋值时可以直接写：

```vox
dynamic.DynamicInt a = 0;
dynamic.DynamicInt b = "123";
```

> 字符串只按十进制数字解析，**不做合法性校验**。`"12a3"`、`"1,000"`、`" 42 "` 都不会报错，但会得到错误的结果。构造前请自己确保格式正确。

### 2.3 运算

| 运算 | 结果 | 说明 |
|---|---|---|
| `a + b` | `DynamicInt` | 加法 |
| `a - b` | `DynamicInt` | 减法 |
| `a * b` | `DynamicInt` | 乘法 |
| `a / b` | `DynamicInt` | 整除，向零截断 |
| `a % b` | `DynamicInt` | 取余，符号跟随被除数 |
| `a < b` | `bool` | 小于 |
| `a > b` | `bool` | 大于（由 `<` 自动派生） |
| `a <= b` | `bool` | 小于等于（由 `<` 自动派生） |
| `a >= b` | `bool` | 大于等于（由 `<` 自动派生） |
| `a == b` | `bool` | 数值相等 |
| `a != b` | `bool` | 不相等（由 `_eq_` 自动派生） |
| `a++` / `a--` | `DynamicInt` | 后缀自增/自减，返回旧值并写回 `a`；需要可接收 `int` 的构造函数 |

```vox
dynamic.DynamicInt a = new dynamic.DynamicInt("100000000000000000000");
dynamic.DynamicInt b = new dynamic.DynamicInt(3);

Debug.log(a / b);   // 33333333333333333333
Debug.log(a % b);   // 1
Debug.log(a < b);   // false
```

- 除数为零时抛出 `ZeroDivisionException`。
- 除法和取余都先取绝对值再计算，因此 `/` 向零截断，`%` 的符号与被除数一致。
- `==` / `!=` 按数值比较（忽略不参与数值的前导零）；`!=` 由 `_eq_` 自动派生。
- `++` / `--` 使用 `_add_` / `_sub_` 及 `new DynamicInt(1)` 实现，后缀表达式返回旧值；`a++` 等价于先保存旧值，再更新 `a`。

### 2.4 转成字符串

`DynamicInt` 实现了 `_string_()`，所以可以直接打印、插值或和字符串拼接：

```vox
dynamic.DynamicInt v = new dynamic.DynamicInt("12345678901234567890");

Debug.log(v);              // 12345678901234567890
Debug.log($"{v}");         // 12345678901234567890
Debug.log("v = " + v);     // v = 12345678901234567890
```

没有 `toInt()` / `toDouble()` 之类的转换方法；需要内置数值时请自己解析字符串。

---

## 3. `dynamic.DynamicDouble`

### 3.1 字段

| 字段 | 类型 | 说明 |
|---|---|---|
| `val` | `DynamicInt` | 去掉小数点后的整数部分 |
| `scale` | `int` | 小数点后的位数 |

例如 `"12.34"` 会存成 `val = 1234`、`scale = 2`。

### 3.2 构造

| 写法 | 说明 |
|---|---|
| `new DynamicDouble()` | 零值 |
| `new DynamicDouble(string s)` | 从 `"3.14"` 这样的十进制字符串构造 |

```vox
dynamic.DynamicDouble a = new dynamic.DynamicDouble("3.14");
dynamic.DynamicDouble b = new dynamic.DynamicDouble("-0.5");
dynamic.DynamicDouble c = new dynamic.DynamicDouble("42");   // scale = 0
```

> 只有字符串构造，没有 `int` / `double` 构造。`new DynamicDouble(3.14)` 不可用，请写 `new DynamicDouble("3.14")`。

### 3.3 运算

| 运算 | 结果 | 说明 |
|---|---|---|
| `a + b` | `DynamicDouble` | 对齐小数位后相加 |
| `a - b` | `DynamicDouble` | 对齐小数位后相减 |
| `a * b` | `DynamicDouble` | 相乘，`scale` 相加 |
| `a / b` | `DynamicDouble` | 相除，保留小数点后 20 位 |
| `a < b` | `bool` | 对齐小数位后比较 |
| `a > b` / `a <= b` / `a >= b` | `bool` | 由 `<` 自动派生 |
| `a == b` / `a != b` | `bool` | 对齐小数位后按数值比较相等 / 不等 |

```vox
dynamic.DynamicDouble x = new dynamic.DynamicDouble("1.0");
dynamic.DynamicDouble y = new dynamic.DynamicDouble("3.0");

Debug.log(x / y);    // 0.33333333333333333333
Debug.log(x + y);    // 4
Debug.log(x < y);    // true
```

- 除法固定先放大到 20 位小数，再把末尾的 `0` 去掉。所以 `10.0 / 2.5` 显示为 `4`，`1 / 8` 显示为 `0.125`。
- `==` / `!=` 会先对齐 `scale` 再比较，因此 `1.50 == 1.5` 为 `true`。
- 除数为零时抛出 `ZeroDivisionException`。

### 3.4 转成字符串

```vox
dynamic.DynamicDouble v = new dynamic.DynamicDouble("123.4500");

Debug.log(v);      // 123.45
Debug.log($"{v}"); // 123.45
```

输出会自动去掉小数部分末尾多余的 `0`，并处理整数部分的前导零。

---

## 4. 说明与限制

- **只做四则运算**：没有幂、开方、三角函数、最大公约数等；需要时用四则运算自行实现。
- **字符串构造严格校验**：支持可选的 `+` / `-` 符号、一个小数点和 `e` / `E` 科学计数法（例如 `"1.2e-2"`）；空串、非法字符、多个小数点、缺失数字、非法指数都会抛 `ValueException`。`DynamicInt` 只接受整数形式。
- **不是无限精度小数**：`DynamicDouble` 的精度由 `scale` 决定，除法固定保留 20 位；它不会自动进行四舍五入，而是截断到 20 位后去尾零。
- **性能**：内部是 10000 进制的长整数运算，乘法是 O(n²)，超大数（几万位）会明显变慢。
- **不要直接改 `digits` / `val` / `scale`**：它们必须满足内部不变量；需要新值请用运算生成。
- **除零会抛异常**：`ZeroDivisionException`，需要时用 `try` / `catch` 捕获。
- **比较**：两个类型都支持 `<` 家族和 `==` / `!=`；相等按数值比较，`DynamicDouble` 会先对齐小数位。
