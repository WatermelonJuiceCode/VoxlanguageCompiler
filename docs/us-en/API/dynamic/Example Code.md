# dynamic — Example Code

`Code.dynamic` provides two numbers that grow as large as you need: `DynamicInt` stores an integer of any length, and `DynamicDouble` adds a decimal `scale` on top of it for high-precision fractional arithmetic. Both support the usual `+`, `-`, `*`, `/`, `%` and comparisons, making them useful when `int64` / `double` is not enough. See the [dynamic API reference](dynamic.md) for full fields, constructors and operators.

## Import

```vox
using Code;
using Code.dynamic;
```

Call through the `dynamic.` prefix, e.g. `dynamic.DynamicInt`, `dynamic.DynamicDouble`. If you prefer short names, use `using Code.dynamic.*;` and write `DynamicInt` directly. Every snippet below includes its `using` lines and can be copied on its own; `Debug.log` comes from `Code`.

## Minimal Runnable Example

```vox
using Code;
using Code.dynamic;

// Big integers
dynamic.DynamicInt a = new dynamic.DynamicInt("123456789012345678901234567890");
dynamic.DynamicInt b = new dynamic.DynamicInt(1000);
Debug.log(a + b);
Debug.log(a / b);
Debug.log(a % b);

// High-precision decimals
dynamic.DynamicDouble x = new dynamic.DynamicDouble("1.0");
dynamic.DynamicDouble y = new dynamic.DynamicDouble("3.0");
Debug.log(x / y);          // 0.33333333333333333333
Debug.log(x + y);          // 4
Debug.log(x < y);          // true
```

## 1. `dynamic.DynamicInt`

### 1.1 Construction and Fields

There are three constructors: `new DynamicInt()` gives 0, `new DynamicInt(int)` accepts negatives, and `new DynamicInt(string)` parses a decimal string (one leading `-` is allowed). The `digits` field stores base-10000 groups from least to most significant, and `isNegative` holds the sign; you may read them but should not edit them by hand.

```vox
using Code;
using Code.dynamic;

dynamic.DynamicInt zero = new dynamic.DynamicInt();                 // 0
dynamic.DynamicInt small = new dynamic.DynamicInt(-42);             // from int
dynamic.DynamicInt huge = new dynamic.DynamicInt("999999999999999999999999999999");

Debug.log("zero:", zero._string_());
Debug.log("small:", small._string_());
Debug.log("huge:", huge._string_());

Debug.log("isNegative:", string(small.isNegative));    // true
Debug.log("digit groups:", string(huge.digits.size())); // base-10000 groups, least significant first
Debug.log("lowest group:", string(huge.digits[0]));
```

The string constructor validates strictly: `"12a3"`, `"1,000"`, `" 42 "` and an empty string raise `ValueException`; an optional leading `+` or `-` is accepted.

### 1.2 Arithmetic and Comparisons

```vox
using Code;
using Code.dynamic;

dynamic.DynamicInt a = new dynamic.DynamicInt("100000000000000000000");
dynamic.DynamicInt b = new dynamic.DynamicInt(3);

Debug.log("+:", a + b);
Debug.log("-:", a - b);
Debug.log("*:", a * b);
Debug.log("/:", a / b);          // 33333333333333333333, integer division truncated toward zero
Debug.log("%:", a % b);          // 1, sign follows the dividend

Debug.log("<:", string(a < b));      // false
Debug.log(">:", string(a > b));      // true
Debug.log("<=:", string(a <= b));    // false
Debug.log(">=:", string(a >= b));    // true

Debug.log("==:", string(a == b));      // false
Debug.log("!=:", string(a != b));      // true
```

Division and remainder work on absolute values, so `/` truncates toward zero and `%` takes the dividend's sign. Dividing by zero raises `ZeroDivisionException`:

```vox
using Code;
using Code.dynamic;

dynamic.DynamicInt a = new dynamic.DynamicInt(10);
dynamic.DynamicInt zero = new dynamic.DynamicInt(0);

try {
    dynamic.DynamicInt q = a / zero;
    Debug.log(q);
} catch (ZeroDivisionException e) {
    Debug.log("division by zero:", e.message());
}
```

## 2. `dynamic.DynamicDouble`

### 2.1 Construction and Fields

Only a string constructor (plus the zero-argument zero value) exists: `new DynamicDouble()` gives 0 and `new DynamicDouble("3.14")` parses a decimal string. The `val` field is a `DynamicInt` with the decimal point removed, and `scale` is the number of fractional digits; for example `"12.34"` is stored as `val = 1234`, `scale = 2`. There is no `int` / `double` constructor — `new DynamicDouble(3.14)` does not exist.

```vox
using Code;
using Code.dynamic;

dynamic.DynamicDouble zero = new dynamic.DynamicDouble();           // 0
dynamic.DynamicDouble price = new dynamic.DynamicDouble("3.14");
dynamic.DynamicDouble negative = new dynamic.DynamicDouble("-0.5");
dynamic.DynamicDouble whole = new dynamic.DynamicDouble("42");      // scale = 0

Debug.log("zero:", zero._string_());
Debug.log("price:", price._string_());
Debug.log("negative:", negative._string_());
Debug.log("whole:", whole._string_());

Debug.log("val:", string(price.val), "scale:", string(price.scale));   // 314 2
```

`DynamicDouble` accepts decimal strings and `e` / `E` scientific notation (e.g. `"1e9"`, `"1.2e-2"`), and rejects invalid characters, multiple decimal points, missing digits and malformed exponents with `ValueException`.

### 2.2 Arithmetic and Comparisons

```vox
using Code;
using Code.dynamic;

dynamic.DynamicDouble a = new dynamic.DynamicDouble("1.0");
dynamic.DynamicDouble b = new dynamic.DynamicDouble("3.0");

Debug.log("+:", a + b);          // 4
Debug.log("-:", a - b);          // -2
Debug.log("*:", a * b);          // 3
Debug.log("/:", a / b);          // 0.33333333333333333333

Debug.log("<:", string(a < b));      // true
Debug.log(">:", string(a > b));      // false
Debug.log("<=:", string(a <= b));    // true
Debug.log(">=:", string(a >= b));    // false

Debug.log("==:", string(a == b));      // false
Debug.log("!=:", string(a != b));      // true
```

Addition and subtraction align the scales first; multiplication adds the two scales; division always keeps 20 digits after the decimal point, then truncates and trims trailing zeros. For example:

```vox
using Code;
using Code.dynamic;

dynamic.DynamicDouble ten = new dynamic.DynamicDouble("10.0");
dynamic.DynamicDouble half = new dynamic.DynamicDouble("2.5");
dynamic.DynamicDouble one = new dynamic.DynamicDouble("1");
dynamic.DynamicDouble eight = new dynamic.DynamicDouble("8");

Debug.log("10.0 / 2.5 =", ten / half);   // 4
Debug.log("1 / 8 =", one / eight);       // 0.125
```

Dividing by zero raises `ZeroDivisionException`:

```vox
using Code;
using Code.dynamic;

dynamic.DynamicDouble a = new dynamic.DynamicDouble("1.0");
dynamic.DynamicDouble zero = new dynamic.DynamicDouble("0");

try {
    dynamic.DynamicDouble q = a / zero;
    Debug.log(q);
} catch (ZeroDivisionException e) {
    Debug.log("division by zero:", e.message());
}
```

### 2.3 String Output

Both classes implement `_string_()`; `Debug.log`, `$"{v}"` and string concatenation call it automatically. `DynamicDouble` drops redundant trailing zeros in the fractional part and removes leading zeros from the integer part.

```vox
using Code;
using Code.dynamic;

dynamic.DynamicInt n = new dynamic.DynamicInt("12345678901234567890");
Debug.log("int:", n._string_());
Debug.log($"int: {n}");
Debug.log("int concat: " + n);

dynamic.DynamicDouble v = new dynamic.DynamicDouble("123.4500");
Debug.log("double:", v._string_());
Debug.log($"double: {v}");        // 123.45
```

There are no `toInt()` / `toDouble()` methods; get the text with `_string_()` and parse it yourself when you need a built-in numeric type.

## 3. Typical Workflow: Accumulating a Big Integer

```vox
using Code;
using Code.dynamic;

// Compute 1 + 2 + ... + 100
dynamic.DynamicInt total = new dynamic.DynamicInt(0);
foreach (int i; i in range(1, 101)) {
    total = total + new dynamic.DynamicInt(i);
}
Debug.log("sum 1..100 =", total);

// 50! is far beyond int64; compute it directly with DynamicInt
dynamic.DynamicInt fact = new dynamic.DynamicInt(1);
foreach (int i; i in range(2, 51)) {
    fact = fact * new dynamic.DynamicInt(i);
}
Debug.log("50! =", fact);
```

## Summary

**Typical workflow**: use `DynamicInt` when you need integers beyond `int64`, and `DynamicDouble` for high-precision decimals. Construct from validated decimal strings with `new DynamicDouble("...")` / `new DynamicInt("...")`, then use `+ - * / %` and the `<` family; output goes through `_string_()` or string interpolation. Never edit `digits`, `isNegative`, `val` or `scale` directly.

**Choosing the right call**:

- `DynamicInt`: arbitrary-length integers; `/` truncates toward zero and `%` takes the dividend's sign; supports the `<` family, `==` / `!=`, and postfix `++` / `--`.
- `DynamicDouble`: decimals with a `scale`; addition/subtraction align scales, multiplication adds scales, division keeps 20 digits then trims zeros; supports numeric `==` / `!=` after aligning scales; there is no `%` operator.
- `==` / `!=` work numerically for both types; `DynamicDouble` aligns scales first.
- Division by zero raises `ZeroDivisionException`; wrap it in `try` / `catch` when the divisor is not known to be non-zero.

**Notes and platform limitations**:

1. **Arithmetic only**: no power, square root, trigonometry or GCD; build those from the four basic operations.
2. **String constructors validate strictly**: they accept an optional `+` / `-`, decimals and `e` / `E` scientific notation; invalid input raises `ValueException`.
3. **Not an infinite-precision decimal**: `DynamicDouble` precision comes from `scale`; division always keeps 20 fractional digits, truncating (not rounding) and then trimming zeros.
4. **Performance**: internals are base-10000 long arithmetic; multiplication is O(n²), so numbers with tens of thousands of digits get slow.
5. **Do not write the fields directly**: `digits`, `isNegative`, `val` and `scale` must satisfy internal invariants; produce new values through operators instead.
6. **Increment/decrement**: `DynamicInt` supports postfix `++` / `--` (returning the old value); for `DynamicDouble`, write `d = d + new DynamicDouble("1")` explicitly.
7. **No `toInt()` / `toDouble()`**: parse the text from `_string_()` yourself when you need a built-in number.
8. **`DynamicDouble` only has a string constructor**: there is no `new DynamicDouble(3.14)`; write `new DynamicDouble("3.14")`.
