# Arbitrary-Precision Numbers (dynamic.v)

`Code.dynamic` provides two numbers that grow as large as you need: `DynamicInt` stores an integer of any length, and `DynamicDouble` adds a decimal `scale` on top of it for high-precision fractional arithmetic. Both support the usual `+`, `-`, `*`, `/`, `%` and comparisons, making them useful when `int64` or `double` is not enough.

```vox
using Code;
using Code.dynamic;
```

> Call through the `dynamic.` prefix, e.g. `dynamic.DynamicInt`. To use short names such as `DynamicInt`, write `using Code.dynamic.*;`.

---

## 1. Minimal Example

```vox
using Code;
using Code.dynamic;

// Big integers
dynamic.DynamicInt a = new dynamic.DynamicInt("123456789012345678901234567890");
dynamic.DynamicInt b = new dynamic.DynamicInt(1000);

dynamic.DynamicInt sum = a + b;
dynamic.DynamicInt quotient = a / b;
Debug.log(sum);
Debug.log(quotient);

// High-precision decimals
dynamic.DynamicDouble x = new dynamic.DynamicDouble("1.0");
dynamic.DynamicDouble y = new dynamic.DynamicDouble("3.0");
Debug.log(x / y);   // 0.33333333333333333333
```

---

## 2. `dynamic.DynamicInt`

### 2.1 Fields

| Field | Type | Description |
|---|---|---|
| `digits` | `List<int>` | Base-10000 groups in little-endian order; `digits[0]` is the lowest four decimal places |
| `isNegative` | `bool` | Whether the value is negative |

The fields are public, but **do not edit them manually**: `digits` must have no leading zero groups and every element must stay in `0..9999`, or arithmetic will produce wrong results.

### 2.2 Constructors

| Form | Description |
|---|---|
| `new DynamicInt()` | Zero |
| `new DynamicInt(int val)` | From a built-in `int` (negatives allowed) |
| `new DynamicInt(string s)` | From a decimal string; one leading `-` is allowed |

```vox
dynamic.DynamicInt zero = new dynamic.DynamicInt();
dynamic.DynamicInt small = new dynamic.DynamicInt(-42);
dynamic.DynamicInt huge = new dynamic.DynamicInt("999999999999999999999999999999");
```

`DynamicInt` also provides `_new_(int)` and `_new_(string)` conversion constructors, so declarations and assignments can use literals directly:

```vox
dynamic.DynamicInt a = 0;
dynamic.DynamicInt b = "123";
```

> The string constructor does **no validation**. `"12a3"`, `"1,000"` and `" 42 "` do not raise; they simply produce a wrong value. Validate the text yourself first.

### 2.3 Operators

| Expression | Result | Description |
|---|---|---|
| `a + b` | `DynamicInt` | Addition |
| `a - b` | `DynamicInt` | Subtraction |
| `a * b` | `DynamicInt` | Multiplication |
| `a / b` | `DynamicInt` | Integer division, truncated toward zero |
| `a % b` | `DynamicInt` | Remainder; sign follows the dividend |
| `a < b` | `bool` | Less than |
| `a > b` | `bool` | Greater than (derived from `<`) |
| `a <= b` | `bool` | Less than or equal (derived from `<`) |
| `a >= b` | `bool` | Greater than or equal (derived from `<`) |
| `a == b` | `bool` | Numeric equality |
| `a != b` | `bool` | Inequality (derived from `_eq_`) |
| `a++` / `a--` | `DynamicInt` | Postfix increment/decrement; returns the old value and writes back to `a` (requires a constructor accepting `int`) |

```vox
dynamic.DynamicInt a = new dynamic.DynamicInt("100000000000000000000");
dynamic.DynamicInt b = new dynamic.DynamicInt(3);

Debug.log(a / b);   // 33333333333333333333
Debug.log(a % b);   // 1
Debug.log(a < b);   // false
```

- Dividing by zero raises `ZeroDivisionException`.
- Division and remainder work on absolute values, so `/` truncates toward zero and `%` takes the dividend's sign.
- `==` / `!=` compare numeric values (non-significant leading zeros are ignored); `!=` is derived from `_eq_`.
- `++` / `--` use `_add_` / `_sub_` with `new DynamicInt(1)`; postfix returns the old value. `a++` saves the old value and then updates `a`.

### 2.4 String Conversion

`DynamicInt` implements `_string_()`, so it prints, interpolates, and concatenates directly:

```vox
dynamic.DynamicInt v = new dynamic.DynamicInt("12345678901234567890");

Debug.log(v);              // 12345678901234567890
Debug.log($"{v}");         // 12345678901234567890
Debug.log("v = " + v);     // v = 12345678901234567890
```

There are no `toInt()` / `toDouble()` methods; parse the string yourself if you need a built-in numeric type.

---

## 3. `dynamic.DynamicDouble`

### 3.1 Fields

| Field | Type | Description |
|---|---|---|
| `val` | `DynamicInt` | The value with the decimal point removed |
| `scale` | `int` | Number of digits after the decimal point |

For example, `"12.34"` is stored as `val = 1234`, `scale = 2`.

### 3.2 Constructors

| Form | Description |
|---|---|
| `new DynamicDouble()` | Zero |
| `new DynamicDouble(string s)` | From a decimal string such as `"3.14"` |

```vox
dynamic.DynamicDouble a = new dynamic.DynamicDouble("3.14");
dynamic.DynamicDouble b = new dynamic.DynamicDouble("-0.5");
dynamic.DynamicDouble c = new dynamic.DynamicDouble("42");   // scale = 0
```

> There is only a string constructor — no `int` / `double` overload. `new DynamicDouble(3.14)` does not exist; write `new DynamicDouble("3.14")`.

### 3.3 Operators

| Expression | Result | Description |
|---|---|---|
| `a + b` | `DynamicDouble` | Align scales, then add |
| `a - b` | `DynamicDouble` | Align scales, then subtract |
| `a * b` | `DynamicDouble` | Multiply; scales are added |
| `a / b` | `DynamicDouble` | Divide, keeping 20 digits after the point |
| `a < b` | `bool` | Align scales, then compare |
| `a > b` / `a <= b` / `a >= b` | `bool` | Derived from `<` |
| `a == b` / `a != b` | `bool` | Numeric equality / inequality after aligning scales |

```vox
dynamic.DynamicDouble x = new dynamic.DynamicDouble("1.0");
dynamic.DynamicDouble y = new dynamic.DynamicDouble("3.0");

Debug.log(x / y);    // 0.33333333333333333333
Debug.log(x + y);    // 4
Debug.log(x < y);    // true
```

- Division always scales to 20 decimal places, then trims trailing zeros. So `10.0 / 2.5` prints as `4` and `1 / 8` prints as `0.125`.
- `==` / `!=` align `scale` first, so `1.50 == 1.5` is `true`.
- Dividing by zero raises `ZeroDivisionException`.

### 3.4 String Conversion

```vox
dynamic.DynamicDouble v = new dynamic.DynamicDouble("123.4500");

Debug.log(v);      // 123.45
Debug.log($"{v}"); // 123.45
```

Output strips redundant trailing zeros in the fractional part and removes leading zeros from the integer part.

---

## 4. Notes & Limitations

- **Arithmetic only**: there is no power, square root, trigonometry, or GCD. Build those from the four basic operations.
- **String constructors validate strictly**: an optional `+` / `-` sign, one decimal point and `e` / `E` scientific notation (for example `"1.2e-2"`) are accepted. Empty strings, invalid characters, multiple decimal points, missing digits and malformed exponents raise `ValueException`. `DynamicInt` accepts integer forms only.
- **Finite precision**: `DynamicDouble` precision is governed by `scale`, and division always keeps 20 decimal places. It truncates to 20 places rather than rounding, then trims zeros.
- **Performance**: internals are base-10000 long arithmetic. Multiplication is O(n²), so numbers with tens of thousands of digits get slow.
- **Do not write `digits` / `val` / `scale` directly**: they must satisfy internal invariants. Produce new values through operators instead.
- **Division by zero throws**: catch `ZeroDivisionException` when the divisor is not known to be non-zero.
- **Comparisons**: both types support the `<` family and `==` / `!=`; equality is numeric, with `DynamicDouble` aligning scales first.
