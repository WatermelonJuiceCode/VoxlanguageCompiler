# Math (math.v)

`Code.math` is a dependency-free math kit: constants, trigonometry, inverse and hyperbolic functions, powers and logs, numeric helpers, integer algorithms, statistics, plus lightweight 2D/3D vectors and a 2×2 matrix. Everything is implemented in pure Vox with series expansions and Newton iteration, so it runs anywhere Vox does — at the cost of some accuracy and speed compared with a native math library.

```vox
using Code;
using Code.math;
```

## 1. Minimal Example

```vox
using Code;
using Code.math;

Debug.log("PI = ", math.PI);
Debug.log("sin(PI/2) = ", math.sin(math.PI / 2.0));
Debug.log("sqrt(2) = ", math.sqrt(2.0));
Debug.log("gcd(12, 18) = ", math.gcd(12, 18));

math.Vector2 a = new math.Vector2(3.0, 4.0);
math.Vector2 b = new math.Vector2(1.0, 2.0);
Debug.log("a + b = ", (a + b).toString());
Debug.log("|a| = ", a.length());
Debug.log("a dot b = ", a._dot_(b));

List<double> xs = [1.0, 2.0, 3.0, 4.0];
Debug.log("mean = ", math.mean(xs), " stddev = ", math.stddev(xs));

math.Matrix2 m = new math.Matrix2(2.0, 0.0, 0.0, 2.0);
Debug.log("det = ", m.det());
```

## 2. Constants

| Constant | Approx. value | Meaning |
| --- | --- | --- |
| `math.PI` | 3.14159265… | Pi |
| `math.E` | 2.71828182… | Euler's number |
| `math.TAU` | 6.28318530… | `2 * PI` |
| `math.HALF_PI` | 1.57079632… | `PI / 2` |
| `math.QUARTER_PI` | 0.78539816… | `PI / 4` |
| `math.INV_PI` | 0.31830988… | `1 / PI` |
| `math.INV_2PI` | 0.15915494… | `1 / (2 * PI)` |
| `math.SQRT2` | 1.41421356… | `√2` |
| `math.INV_SQRT2` | 0.70710678… | `1 / √2` |
| `math.LN2` / `math.LN10` | 0.6931… / 2.3025… | `ln 2`, `ln 10` |
| `math.EPSILON` | `1e-10` | Default tolerance for float comparison |

## 3. Basics and Numeric Helpers

| Function | Description |
| --- | --- |
| `math.sqrt(double)` | Newton square root; negative input returns `0` |
| `math.abs(double)` / `math.abs(int)` | Absolute value (two overloads) |
| `math.floor(double)` / `math.ceil(double)` | Round down / up, still returned as `double` |
| `math.round(double)` | Round to nearest; exact halves go away from zero |
| `math.min(a, b)` / `math.max(a, b)` | Smaller / larger value, overloaded for `int` and `double` |
| `math.clamp(x, lo, hi)` | Keep `x` inside `[lo, hi]` |
| `math.clamp01(x)` | Keep `x` inside `[0, 1]` |
| `math.sign(double)` | Returns `-1`, `0` or `1` |
| `math.sqr(double)` | `x * x` |
| `math.fract(double)` | Fractional part in `[0, 1)` |
| `math.mod(x, y)` | Mathematical modulo; the sign follows `y`; `y == 0` gives `0` |
| `math.lerp(a, b, t)` | Linear interpolation; `t=0` gives `a`, `t=1` gives `b` |
| `math.smoothstep(e0, e1, x)` | Smooth Hermite step, output in `[0, 1]` |
| `math.smootherstep(e0, e1, x)` | Even smoother step (Perlin's improved version) |
| `math.isApprox(a, b, eps)` | Compare two doubles with a tolerance |

```vox
double t = math.clamp01(math.smoothstep(0.0, 100.0, 42.0));
bool same = math.isApprox(0.1 + 0.2, 0.3, 1e-9);
```

## 4. Trigonometry, Inverse and Hyperbolic

| Function | Description |
| --- | --- |
| `math.normalizeAngle(double)` | Fold an angle into `[-PI, PI]` |
| `math.sin` / `math.cos` / `math.tan(double)` | Sine / cosine / tangent, argument in radians |
| `math.asin` / `math.acos(double)` | Arcsine / arccosine; input outside `[-1, 1]` is clamped |
| `math.atan(double)` | Arctangent in `(-PI/2, PI/2)` |
| `math.atan2(y, x)` | Polar angle of `(x, y)` in `(-PI, PI]`; **note that `y` comes first** |
| `math.sinh` / `math.cosh` / `math.tanh(double)` | Hyperbolic functions |
| `math.degToRad(double)` / `math.radToDeg(double)` | Degrees ↔ radians |

`tan` returns `0` when the cosine is zero instead of producing `inf`. Use `atan2` rather than `atan(y / x)` when all four quadrants matter.

## 5. Powers and Logarithms

| Function | Description |
| --- | --- |
| `math.powInt(x, n)` | Integer power by fast exponentiation; `n` may be negative |
| `math.pow(x, y)` | General power; integer exponents use the exact integer path |
| `math.exp(x)` | `e^x` via series expansion |
| `math.ln(x)` | Natural log; `x <= 0` returns `0` |
| `math.log10(x)` / `math.log2(x)` | Base 10 / base 2 |
| `math.log(base, x)` | Arbitrary base; `base == 1` returns `0` |

```vox
double v = math.pow(2.0, 10.0);       // 1024
double bits = math.log2(1024.0);      // 10
```

## 6. Integer Helpers

| Function | Description |
| --- | --- |
| `math.gcd(a, b)` | Greatest common divisor, always non-negative |
| `math.lcm(a, b)` | Least common multiple; `0` when either side is `0` |
| `math.isPrime(n)` | Primality test by trial division up to `√n` |
| `math.factorial(n)` | Factorial as `double`; `n < 0` returns `0` |
| `math.fibonacci(n)` | The n-th Fibonacci number as `int64` |

`fibonacci` overflows `int64` from `n >= 93`; `factorial` eventually overflows to `inf`.

## 7. Statistics

| Function | Description |
| --- | --- |
| `math.sum(List<double>)` | Sum; empty list gives 0 |
| `math.mean(List<double>)` | Arithmetic mean; empty list gives 0 |
| `math.variance(List<double>)` | **Population** variance (divides by n) |
| `math.stddev(List<double>)` | Standard deviation |
| `math.median(List<double>)` | Median; for an even count it averages the two middle values |
| `math.sorted(List<double>)` | New ascending list (bubble sort, input untouched) |

Statistics functions accept `List<double>` only. `sorted` is an O(n²) bubble sort, so pre-sort large data yourself; there is no sample (n−1) variance variant.

## 8. Quadratic Equations

```vox
List<double> roots = math.solveQuadratic(1.0, -3.0, 2.0);
// roots = [1, 2]
```

Returns the real roots: 0 entries (no real root), 1 entry (double root) or 2 entries (ascending). With `a == 0` it degrades to a linear equation; with `a == 0` and `b == 0` the list is empty.

## 9. `math.Vector2`

```vox
math.Vector2 v = new math.Vector2(3.0, 4.0);
math.Vector2 zero = new math.Vector2();        // (0, 0)
```

| Member | Description |
| --- | --- |
| `clone()` | Copy of the vector |
| `+` `-` `*` `/` `-x` | Backed by `_add_` / `_sub_` / `_mul_` / `_div_` / `_neg_`; all return new vectors |
| `a._dot_(b)` | Dot product (a plain method call — there is no operator syntax) |
| `cross(Vector2)` | 2D cross product (the z component of the 3D cross) |
| `length()` / `lengthSquared()` | Magnitude / squared magnitude |
| `normalized()` | Unit vector; the zero vector stays zero |
| `distance(Vector2)` | Distance to another vector |
| `lerp(Vector2 o, double t)` | Interpolate toward `o` |
| `rotated(double radians)` | Rotate around the origin |
| `==` | True when both components are equal (`_eq_`) |
| `toString()` | Text such as `Vector2(3, 4)` |

Vectors are immutable: every operation returns a new object and never mutates the operands. Be aware that `/` divides **both** components by the other vector's `x` (the `_div_` implementation uses `s.x`); do component-wise division manually.

> `x` / `y` are `private` fields and the module exposes no component getters. If you need the raw numbers, keep your own copy or go through `toString()`, `distance()` and similar methods.

## 10. `math.Vector3`

```vox
math.Vector3 p = new math.Vector3(1.0, 2.0, 3.0);
math.Vector3 n = p.normalized();
math.Vector3 c = p.cross(new math.Vector3(0.0, 1.0, 0.0));
```

The API mirrors `Vector2` (`clone`, `+ - * /`, unary minus, `_dot_`, `cross`, `length`, `lengthSquared`, `normalized`, `distance`, `lerp`, `==`, `toString`), with two differences:

- `cross` is the real 3D cross product;
- there is no `rotated()` (3D rotation would need axis-angle or quaternions, which this module does not provide).

Again, `x` / `y` / `z` are `private` with no public getters.

## 11. `math.Matrix2`

```vox
math.Matrix2 m = new math.Matrix2(2.0, 0.0, 0.0, 2.0);   // a b / c d
math.Matrix2 id = new math.Matrix2();                     // identity
math.Matrix2 inv = m.inverse();
math.Vector2 p = m.transformXY(1.0, 2.0);
```

| Member | Description |
| --- | --- |
| `_init_(a, b, c, d)` | Lay the four values out as `a b / c d` |
| `_init_()` | Identity matrix |
| `+` / `*` | Element-wise addition / matrix multiplication (`_add_`, `_mul_`) |
| `det()` | Determinant |
| `transpose()` | Transposed copy |
| `inverse()` | Inverse, or an all-zero matrix when the determinant is 0 |
| `transformXY(x, y)` | Apply the matrix to a point, returning `Vector2` |
| `toString()` | Text such as `Matrix2[2, 0; 0, 2]` |

There is no subtraction, scalar multiplication or `Vector2`-argument transform; `transformXY` takes scalars specifically to avoid reaching into `Vector2`'s private fields.

## 12. `math.Random` (deterministic LCG)

| Member | Description |
| --- | --- |
| `new math.Random(int64 seed)` | Seed the generator; seed 0 becomes 1 |
| `new math.Random()` | Default seed 12345 |
| `next()` | Next raw value as `int64` in `[0, 2^31-1]` |
| `nextDouble()` | `double` in `[0, 1)` |
| `range(lo, hi)` | Integer in `[lo, hi)`; returns `lo` when `hi <= lo` |
| `rangeDouble(lo, hi)` | `double` in `[lo, hi)` |

This is the module's own linear congruential generator, handy for reproducible tests and procedural content. It is **not** the same class as `Code.random`'s `Random` (xorshift32 with more convenience methods), so watch out for name clashes when both modules are imported.

## 13. Pitfalls

1. **Accuracy is approximate** — `sin` / `cos` / `exp` / `ln` are series expansions, usually around `1e-10`; `exp` at large arguments and `ln` near 0 lose much more.
2. **Domain errors are softened** — `sqrt(-1)` gives 0, `ln(0)` gives 0, `pow(-1, 0.5)` gives 0. Validate inputs yourself if you need errors.
3. **Qualify common names** — `min`, `max`, `abs`, `round` are likely to clash with other modules; use `math.min(...)` when in doubt.
4. **Vector components are not readable** — `Vector2` / `Vector3` keep their fields private and encourage whole-vector math.
5. **`Vector2` division is not component-wise** — `_div_` divides both components by the other vector's `x`.
6. **Statistics only accept `List<double>`** — convert integer lists first.
7. **`sorted` is O(n²)** — sort large data elsewhere and compute the statistics yourself.
