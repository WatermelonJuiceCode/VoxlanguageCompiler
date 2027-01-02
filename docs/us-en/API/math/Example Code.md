# math Example Code

[`Code.math`](math.md) is a dependency-free math toolkit: constants, trigonometry / inverse trigonometry / hyperbolic functions, powers and logs, numeric helpers, integer algorithms, statistics, a quadratic solver, 2D / 3D vectors, a 2×2 matrix and a deterministic LCG random class. Everything is pure Vox (series expansions, Newton iteration and so on), so it runs wherever Vox runs. The examples below are grouped by constants, top-level functions and classes and cover every public name in the API documentation.

## Import

```vox
using Code;
using Code.math;

Debug.log(math.PI);
Debug.log(math.sqrt(2.0));
```

Names such as `min` / `max` / `abs` / `round` are common; when several modules are imported, call them with the qualified form `math.min(...)`. `math.Random` and `Code.random`'s `Random` are also two different classes.

## Minimal Runnable Example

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

Save the code as a `.v` file and run it with `vox run <file name>`.

## Constants

```vox
using Code;
using Code.math;

Debug.log(math.PI);            // 3.14159265...
Debug.log(math.E);             // 2.71828182...
Debug.log(math.TAU);           // 6.28318530..., 2 * PI
Debug.log(math.HALF_PI);       // 1.57079632..., PI / 2
Debug.log(math.QUARTER_PI);    // 0.78539816..., PI / 4
Debug.log(math.INV_PI);        // 1 / PI
Debug.log(math.INV_2PI);       // 1 / (2 * PI)
Debug.log(math.SQRT2);         // square root of 2
Debug.log(math.INV_SQRT2);     // 1 / square root of 2
Debug.log(math.LN2);           // ln 2
Debug.log(math.LN10);          // ln 10
Debug.log(math.EPSILON);       // 1e-10, default comparison tolerance
```

## Top-Level Functions: Basics and Numeric Helpers

```vox
using Code;
using Code.math;

double root = math.sqrt(2.0);                 // square root by Newton iteration
double absD = math.abs(-3.5);                 // double overload
int absI = math.abs(-7);                      // int overload
double low = math.floor(2.7);                 // 2.0, still a double
double high = math.ceil(2.1);                 // 3.0
double nearest = math.round(2.5);             // 3.0, exact halves go away from zero
double nearestNeg = math.round(-2.5);         // -3.0
double minD = math.min(1.5, 2.5);             // double overload
int minI = math.min(7, 3);                    // int overload
double maxD = math.max(1.5, 2.5);             // double overload
int maxI = math.max(7, 3);                    // int overload
double clamped = math.clamp(12.0, 0.0, 10.0); // clamp into [lo, hi] -> 10.0
double unit = math.clamp01(1.5);              // clamp into [0, 1] -> 1.0
int sgn = math.sign(-3.0);                    // -1, 0 or 1
double squared = math.sqr(5.0);               // 25.0
double frac = math.fract(2.75);               // 0.75, always in [0, 1)
double mod1 = math.mod(-1.0, 5.0);            // 4.0, the sign follows y
double mod2 = math.mod(1.0, -5.0);            // -4.0
double blended = math.lerp(10.0, 20.0, 0.25); // 12.5
double smooth = math.smoothstep(0.0, 100.0, 42.0);
double smoother = math.smootherstep(0.0, 100.0, 42.0);
bool approx = math.isApprox(0.1 + 0.2, 0.3, 1e-9); // true

Debug.log(root, absD, absI, low, high, nearest, nearestNeg);
Debug.log(minD, minI, maxD, maxI, clamped, unit, sgn);
Debug.log(squared, frac, mod1, mod2, blended, smooth, smoother, approx);
```

`min` / `max` / `abs` each have `int` and `double` overloads; `round` rounds exact halves away from zero; the sign of `mod` follows `y` (`y == 0` returns 0); `isApprox` takes the absolute value of `eps` before comparing. `sqrt(-1)` returns 0 — boundary inputs do not throw.

## Top-Level Functions: Trigonometry, Inverse and Hyperbolic

```vox
using Code;
using Code.math;

double folded = math.normalizeAngle(3.0 * math.PI); // PI, folded into [-PI, PI]
double s = math.sin(math.PI / 2.0);
double c = math.cos(0.0);
double t = math.tan(math.PI / 4.0);
double as = math.asin(1.0);           // PI / 2, input outside [-1,1] is clamped
double ac = math.acos(1.0);           // 0
double at = math.atan(1.0);           // PI / 4
double at2 = math.atan2(1.0, 1.0);    // PI / 4; argument order is (y, x)
double sh = math.sinh(1.0);
double ch = math.cosh(1.0);
double th = math.tanh(1.0);
double deg = math.degToRad(180.0);    // PI
double rad = math.radToDeg(math.PI);  // 180

Debug.log(folded, s, c, t, as, ac, at, at2);
Debug.log(sh, ch, th, deg, rad);
```

`atan2(y, x)` takes `y` first, returns a value in `(-PI, PI]` and distinguishes all four quadrants; `tan` returns 0 directly when the cosine is zero instead of producing `inf`; `asin` / `acos` clamp their input to `[-1, 1]`.

## Top-Level Functions: Powers and Logarithms

```vox
using Code;
using Code.math;

double p1 = math.powInt(2.0, 10);    // 1024, fast exponentiation
double p2 = math.powInt(2.0, -2);    // 0.25, n may be negative
double p3 = math.pow(2.0, 10.0);     // 1024, integer exponents use fast exponentiation
double p4 = math.pow(9.0, 0.5);      // about 3
double e = math.exp(1.0);            // about E
double n = math.ln(math.E);          // about 1
double l10 = math.log10(1000.0);     // 3
double l2 = math.log2(1024.0);       // 10
double lb = math.log(2.0, 8.0);      // 3, signature is (base, x)
double softened = math.ln(-1.0);     // 0, x <= 0 returns 0

Debug.log(p1, p2, p3, p4, e, n, l10, l2, lb, softened);
```

`pow(x, y)` takes the base first; `log(base, x)` takes the base first as well, unlike the single-argument `log10(x)` / `log2(x)`.

## Top-Level Functions: Integer Helpers

```vox
using Code;
using Code.math;

int g = math.gcd(12, 18);          // 6, always non-negative
int l = math.lcm(4, 6);            // 12; 0 when either side is 0
bool prime = math.isPrime(97);     // true
double fact = math.factorial(5);   // 120.0, the result is a double
int64 fib = math.fibonacci(10);    // 55, the 10th Fibonacci number (F(0)=0)

Debug.log(g, l, prime, fact, fib);
```

`fibonacci` overflows `int64` from `n >= 93`; `factorial` eventually overflows to `inf`; `factorial(n < 0)` and `fibonacci(n < 0)` return 0.

## Top-Level Functions: Statistics

```vox
using Code;
using Code.math;

List<double> xs = [100.0, 1.0, 4.0, 2.0, 3.0];

double total = math.sum(xs);        // 110
double avg = math.mean(xs);         // 22
double variance = math.variance(xs); // population variance (divides by n)
double sd = math.stddev(xs);
double med = math.median([4.0, 1.0, 3.0, 2.0]); // 2.5, the average of the two middle values
List<double> asc = math.sorted(xs);  // new ascending list, xs unchanged

Debug.log(total, avg, variance, sd, med);
Debug.log(xs[0]);                    // 100.0, xs keeps its input order
Debug.log(asc[0], asc[asc.size() - 1]); // 1.0 100.0
foreach (double item; item in asc) { Debug.log(item); }
```

Statistics functions accept `List<double>` only; `sum` / `mean` / `variance` / `stddev` / `median` return 0 for an empty list. `variance` is population variance (divide by n); there is no sample (n−1) variant. `sorted` is an O(n²) bubble sort.

## Top-Level Functions: Quadratic Equations

```vox
using Code;
using Code.math;

List<double> roots = math.solveQuadratic(1.0, -3.0, 2.0); // x^2 - 3x + 2 = 0
Debug.log(roots.size());          // 2
foreach (double r; r in roots) { Debug.log(r); } // 1 and 2, ascending

Debug.log(math.solveQuadratic(1.0, 2.0, 1.0).size()); // 1, a double root
Debug.log(math.solveQuadratic(1.0, 0.0, 1.0).size()); // 0, no real roots
Debug.log(math.solveQuadratic(0.0, 2.0, 4.0).size()); // 1, linear equation, root -2
Debug.log(math.solveQuadratic(0.0, 0.0, 5.0).size()); // 0, both a and b are 0
```

`solveQuadratic(a, b, c)` solves `a*x^2 + b*x + c = 0` and returns the real roots: 0 entries (no real root), 1 entry (a double root, or the root of the linear equation when `a == 0`) or 2 entries (ascending). When `a == 0` and `b == 0` it returns an empty list.

## Class math.Vector2 (2D Vector)

### Creation, clone and toString

```vox
using Code;
using Code.math;

math.Vector2 a = new math.Vector2(3.0, 4.0); // calls _init_(double x, double y)
math.Vector2 zero = new math.Vector2();       // calls _init_(), creates (0, 0)
math.Vector2 copied = a.clone();              // returns a new vector copy

Debug.log(a.toString());     // Vector2(3, 4)
Debug.log(zero.toString());  // Vector2(0, 0)
Debug.log(copied.toString()); // Vector2(3, 4)
```

Components are available through `getX()` / `getY()`; the fields themselves remain `private`.

### Operators: _add_, _sub_, _mul_, _div_, _neg_

```vox
using Code;
using Code.math;

math.Vector2 a = new math.Vector2(3.0, 4.0);
math.Vector2 b = new math.Vector2(1.0, 2.0);
math.Vector2 scale = new math.Vector2(2.0, 10.0);

math.Vector2 add = a._add_(b);      // or write a + b
math.Vector2 sub = a._sub_(b);      // or write a - b
math.Vector2 mul = a._mul_(b);      // or write a * b, component-wise
math.Vector2 div = a._div_(scale);  // or write a / b, component-wise
math.Vector2 neg = a._neg_();       // or write -a

Debug.log((a + b).toString(), (a - b).toString(), (a * b).toString());
Debug.log(add.toString(), sub.toString(), mul.toString());
Debug.log(div.toString());          // Vector2(1.5, 0.4)
Debug.log(neg.toString());          // Vector2(-3, -4)
```

All operations return a new vector and never mutate the operands; `/` is component-wise division.

### Dot, Cross, Length and Geometry Helpers

```vox
using Code;
using Code.math;

math.Vector2 a = new math.Vector2(3.0, 4.0);
math.Vector2 b = new math.Vector2(1.0, 2.0);
math.Vector2 zero = new math.Vector2();

double dot = a._dot_(b);                    // 11, dot product has no operator, call _dot_
double cross = a.cross(b);                  // 2, the z component of the 2D cross product
double len = a.length();                    // 5
double lenSq = a.lengthSquared();           // 25
double dist = a.distance(b);                // about 2.828427
math.Vector2 unit = a.normalized();         // (0.6, 0.8)
math.Vector2 lerped = a.lerp(b, 0.5);       // (2, 3)
math.Vector2 rotated = a.rotated(math.HALF_PI); // about (-4, 3), around the origin

Debug.log(dot, cross, len, lenSq, dist);
Debug.log(unit.toString(), lerped.toString(), rotated.toString());
Debug.log(zero.normalized().toString());    // Vector2(0, 0), zero stays zero
```

### Equality: == / _eq_

```vox
using Code;
using Code.math;

math.Vector2 a = new math.Vector2(3.0, 4.0);
math.Vector2 b = new math.Vector2(3.0, 4.0);
math.Vector2 c = new math.Vector2(1.0, 2.0);

Debug.log(a == b);          // true, both components exactly equal (_eq_)
Debug.log(a._eq_(b));       // calling _eq_ directly also returns true
Debug.log(a == c);          // false
```

`rotated(radians)` rotates around the origin and returns a new vector.

## Class math.Vector3 (3D Vector)

### Creation and All Methods

```vox
using Code;
using Code.math;

math.Vector3 a = new math.Vector3(1.0, 2.0, 3.0); // calls _init_(double x, double y, double z)
math.Vector3 b = new math.Vector3(4.0, 5.0, 6.0);
math.Vector3 zero = new math.Vector3();            // calls _init_(), creates (0, 0, 0)
math.Vector3 copied = a.clone();

math.Vector3 add = a._add_(b);   // or write a + b
math.Vector3 sub = a._sub_(b);   // or write a - b
math.Vector3 mul = a._mul_(b);   // or write a * b, component-wise
math.Vector3 div = a._div_(b);   // or write a / b, component-wise
math.Vector3 neg = a._neg_();    // or write -a

Debug.log((a + b).toString(), (a - b).toString(), (a * b).toString(), (a / b).toString());
Debug.log(add.toString(), sub.toString(), mul.toString(), div.toString(), neg.toString());
Debug.log(copied.toString(), zero.toString());

double dot = a._dot_(b);          // 32
math.Vector3 cross = a.cross(b);  // (-3, 6, -3), a real 3D cross product
Debug.log(dot, cross.toString());

double len = a.length();          // about 3.741657
double lenSq = a.lengthSquared(); // 14
double dist = a.distance(b);      // about 5.196152
Debug.log(len, lenSq, dist);
Debug.log(a.normalized().toString()); // unit vector
Debug.log(a.lerp(b, 0.5).toString()); // (2.5, 3.5, 4.5)
Debug.log(a == a.clone());         // true, _eq_ compares all three components
Debug.log(a._eq_(a.clone()));      // calling _eq_ directly
Debug.log(zero.normalized().toString()); // (0, 0, 0)
```

`Vector3` mirrors `Vector2` (`clone`, `+ - * /`, unary minus, `_dot_`, `cross`, `length`, `lengthSquared`, `normalized`, `distance`, `lerp`, `==` / `_eq_`, `toString`), except that `cross` is the real 3D cross product and `rotated(axis, radians)` rotates around an arbitrary axis. Components are available through `getX()` / `getY()` / `getZ()`.

## Class math.Matrix2 (2×2 Matrix)

```vox
using Code;
using Code.math;

math.Matrix2 m = new math.Matrix2(1.0, 2.0, 3.0, 4.0); // _init_(a, b, c, d) -> a b / c d
math.Matrix2 id = new math.Matrix2();                   // _init_(), identity matrix

math.Matrix2 sum = m._add_(id);        // or write m + id, element-wise addition
math.Matrix2 product = m._mul_(id);    // or write m * id, matrix multiplication

Debug.log(m.toString());               // Matrix2[1, 2; 3, 4]
Debug.log(id.toString());              // Matrix2[1, 0; 0, 1]
Debug.log(sum.toString());             // Matrix2[2, 2; 3, 5]
Debug.log(product.toString());         // Matrix2[1, 2; 3, 4]

Debug.log(m.det());                    // -2, determinant
Debug.log(m.transpose().toString());   // Matrix2[1, 3; 2, 4]
Debug.log(m.inverse().toString());     // Matrix2[-2, 1; 1.5, -0.5]
Debug.log(m.transformXY(1.0, 2.0).toString()); // Vector2(5, 11)

math.Matrix2 singular = new math.Matrix2(1.0, 2.0, 2.0, 4.0);
Debug.log(singular.inverse().toString()); // determinant 0 -> Matrix2[0, 0; 0, 0]
```

`Matrix2` supports element-wise `_add_`, subtraction `_sub_` (also `-`), matrix `_mul_`, scalar `scale(s)`, `transform(Vector2)` and `transformXY(x, y)`; read entries with `getA()` / `getB()` / `getC()` / `getD()`. `inverse()` returns an all-zero matrix when the determinant is 0 instead of throwing.

## Class math.Random (Deterministic LCG)

```vox
using Code;
using Code.math;

math.Random rng = new math.Random(7);     // calls _init_(int64 seed); seed 0 becomes 1
math.Random dflt = new math.Random();     // calls _init_(); default seed 12345
math.Random zero = new math.Random(0);
math.Random one = new math.Random(1);

int64 raw = rng.next();                   // next raw value, int64
double unit = rng.nextDouble();           // double in [0, 1)
int r = rng.range(1, 6);                  // integer in [1, 6), upper bound excluded
double rd = rng.rangeDouble(-1.0, 1.0);   // double in [-1.0, 1.0)

Debug.log(raw, unit, r, rd);
Debug.log(dflt.next());                   // the default seed gives the same sequence every run
Debug.log(zero.next() == one.next());     // true, seed 0 is changed to 1
```

- `new math.Random(int64 seed)`: seed 0 becomes 1; `new math.Random()` uses the default seed 12345.
- `next()` returns the raw `int64` value; the documented range is `[0, 2^31 - 1]`. `nextDouble()` returns `[0, 1)`.
- `range(int lo, int hi)`: half-open `[lo, hi)`; returns `lo` when `hi <= lo`.
- `rangeDouble(double lo, double hi)`: `[lo, hi)`; unlike `range`, the source has no special case for `hi <= lo`, so callers should keep `lo < hi`.

This is the module's own linear congruential generator. It is not the same class as `Code.random`'s `Random` (xorshift32 with a different interface); when both modules are imported, write the qualified `math.Random` / `random.Random`.

## Summary

### Typical Workflow

1. Add `using Code; using Code.math;` and qualify calls as `math.constant` / `math.function(...)` when needed.
2. Numeric work: use `sqrt` / `clamp` / `lerp` / `smoothstep` and friends, convert angles with `degToRad` / `radToDeg`, and fold angles with `normalizeAngle` before trig calls.
3. Geometry: create `new math.Vector2(x, y)` / `new math.Vector3(x, y, z)` and operate on whole vectors with operators or `_add_`-style methods; use `math.Matrix2` for 2×2 transforms.
4. Statistics on a `List<double>`: `sum` / `mean` / `variance` / `stddev` / `median` / `sorted`.
5. Reproducible randomness: `new math.Random(seed)`; fixed seeds work in tests, and remember it differs from `Code.random.Random`.

### Choosing What to Use

- Powers: `powInt(x, n)` for integer exponents (negative allowed), `pow(x, y)` for general ones. Logs: `ln(x)` for natural log, `log10(x)` / `log2(x)` for common bases, `log(base, x)` for an arbitrary base (base first).
- `min` / `max` / `abs` have `int` and `double` overloads — the argument type selects one; use the `double` version when you need fractional results.
- Use `Vector2` for 2D (supports `rotated(radians)`) and `Vector3` for 3D (`cross` is 3D; supports `rotated(axis, radians)`). The dot product is `a._dot_(b)`; there is no dot-product operator.
- Test vector equality with `==` (`_eq_`). For approximate comparison, use `distance()` together with `isApprox`, because `_eq_` is exact.
- Statistics only accept `List<double>`; convert a sample variance yourself if needed. `Matrix2.inverse()` returns an all-zero matrix on failure — checking `det()` first avoids misuse.
- Solve equations with `solveQuadratic(a, b, c)` and use the result list's length to determine how many real roots there are (0 / 1 / 2); never assume there are always two.

### Cautions

- **Accuracy is not standard-library grade**: `sin` / `cos` / `exp` / `ln` are series approximations, usually around `1e-10`; `exp` at large arguments and `ln` near 0 become much less accurate.
- **Domain errors are softened**: `sqrt(-1)` returns 0, `ln(0)` returns 0, `pow(-1, 0.5)` returns 0 — none throw. Validate inputs yourself when you need errors.
- **Qualify common names**: with several modules imported, write `math.min(...)` / `math.max(...)` / `math.abs(...)` / `math.round(...)`.
- **Component access**: fields remain `private`; read vector components with `getX()` / `getY()` / `getZ()` and matrix entries with `getA()` / `getB()` / `getC()` / `getD()`. Vector division is component-wise.
- **`Vector2` `normalized()` on the zero vector still returns zero** (no division by zero); `Matrix2.inverse()` returns an all-zero matrix when the determinant is 0.
- **Statistics only accept `List<double>`**: convert integer lists first; `variance` is population variance; `sorted` is O(n²) bubble sort, so sort large data yourself.
- **Integer overflow**: `fibonacci` overflows `int64` from `n >= 93`; `factorial` overflows to `inf` for large values; both return 0 for negative inputs.
- **`pow` and `log` argument orders differ**: `pow(x, y)` takes the base first and `log(base, x)` also takes the base first; do not confuse them with the single-argument `ln(x)`.
- **`math.Random` is not `Code.random.Random`**: the former is an LCG (default seed 12345, `range` half-open, and `rangeDouble` does not validate `hi <= lo`); the latter is xorshift32 with closed `range`.
