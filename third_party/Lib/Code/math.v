/-
## math (module)

A small, dependency-free math kit: constants, trigonometry, powers, vectors,
matrices and a few statistics helpers. Everything is pure Vox, so it runs
wherever Vox runs. 😊

What you get:
- Constants: PI, E, TAU, HALF_PI, EPSILON and a few more
- Trigonometry: sin, cos, tan, atan2, asin, acos, sinh ...
- Powers and logs: pow, powInt, exp, ln, log10, log2
- Vector2 / Vector3 / Matrix2 for light geometry work
- Statistics: sum, mean, variance, stddev, median, sorted
- Integer helpers: gcd, lcm, isPrime, factorial, fibonacci

**中文**

## math（数学）
不依赖外部库的数学小工具箱：常量、三角函数、幂与对数、向量、矩阵，
再加几个统计函数。全部是纯 Vox，到处都能跑。
- 常量：PI、E、TAU、HALF_PI、EPSILON 等
- 三角函数：sin、cos、tan、atan2、asin、acos、sinh 等
- 幂与对数：pow、powInt、exp、ln、log10、log2
- Vector2 / Vector3 / Matrix2 做轻量几何
- 统计：sum、mean、variance、stddev、median、sorted
- 整数工具：gcd、lcm、isPrime、factorial、fibonacci
-/

// ===================== 常量 =====================
const double PI = 3.14159265358979323846;
const double E  = 2.71828182845904523536;

// ===================== sqrt =====================
/-
Square root by Newton's method; a negative input returns 0.
用牛顿迭代法求平方根，负数返回 0。
参数：
 - x (double)：要开方的数
返回：
 - double：平方根
-/
double sqrt(double x) {
    if (x < 0.0) { return 0.0; }
    if (x == 0.0) { return 0.0; }

    double guess = x;
    if (guess < 1.0) { guess = 1.0; }

    for (int i = 0; i < 30; i++) {
        double next = (guess + x / guess) / 2.0;
        if (next == guess) { break; }
        guess = next;
    }
    return guess;
}

// ===================== 三角 =====================
/-
Folds an angle into the range [-PI, PI].
把角度折算到 [-PI, PI] 区间。
参数：
 - x (double)：弧度角
返回：
 - double：折算后的角度
-/
double normalizeAngle(double x) {
    double twoPi = 2.0 * PI;
    while (x >  PI) { x = x - twoPi; }
    while (x < -PI) { x = x + twoPi; }
    return x;
}

/-
Sine of an angle in radians, by Taylor series.
正弦，参数是弧度，用泰勒级数计算。
参数：
 - x (double)：弧度
返回：
 - double：sin(x)，落在 [-1, 1]
-/
double sin(double x) {
    x = normalizeAngle(x);
    double term = x;
    double result = x;
    for (int n = 1; n < 15; n++) {
        term = term * (-x * x) / (double)((2 * n) * (2 * n + 1));
        result = result + term;
    }
    return result;
}

/-
Cosine of an angle in radians.
余弦，参数是弧度。
参数：
 - x (double)：弧度
返回：
 - double：cos(x)，落在 [-1, 1]
-/
double cos(double x) {
    x = normalizeAngle(x);
    double term = 1.0;
    double result = 1.0;
    for (int n = 1; n < 15; n++) {
        term = term * (-x * x) / (double)((2 * n - 1) * (2 * n));
        result = result + term;
    }
    return result;
}

/-
Tangent of an angle in radians; returns 0 when the cosine is 0.
正切，参数是弧度；余弦为 0 时返回 0。
参数：
 - x (double)：弧度
返回：
 - double：tan(x)
-/
double tan(double x) {
    double c = cos(x);
    if (c == 0.0) { return 0.0; }
    return sin(x) / c;
}

// ===================== 幂 =====================
/-
Raises x to an integer power with fast exponentiation.
整数次幂，用快速幂计算。
参数：
 - x (double)：底数
 - n (int)：指数，可以是负数
返回：
 - double：x 的 n 次方
-/
double powInt(double x, int n) {
    if (n == 0) { return 1.0; }
    if (n < 0)  { return 1.0 / powInt(x, -n); }

    double result = 1.0;
    double base = x;
    while (n > 0) {
        if (n % 2 == 1) { result = result * base; }
        base = base * base;
        n = n / 2;
    }
    return result;
}

/-
e raised to the power x, by series expansion.
e 的 x 次方，用级数展开计算。
参数：
 - x (double)：指数
返回：
 - double：e^x
-/
double exp(double x) {
    double term = 1.0;
    double result = 1.0;
    for (int n = 1; n < 20; n++) {
        term = term * x / (double)n;
        result = result + term;
    }
    return result;
}

/-
Natural logarithm; x <= 0 returns 0 instead of failing.
自然对数，x <= 0 时返回 0 而不报错。
参数：
 - x (double)：要取对数的数
返回：
 - double：ln(x)
-/
double ln(double x) {
    if (x <= 0.0) { return 0.0; }
    double z = (x - 1.0) / (x + 1.0);
    double z2 = z * z;
    double term = z;
    double result = z;
    for (int n = 1; n < 30; n++) {
        term = term * z2;
        result = result + term / (double)(2 * n + 1);
    }
    return 2.0 * result;
}

/-
x raised to the power y; integer exponents stay exact.
x 的 y 次方，整数指数走精确的快速幂。
参数：
 - x (double)：底数
 - y (double)：指数
返回：
 - double：x^y；x <= 0 且 y 非整数时返回 0
-/
double pow(double x, double y) {
    int yi = (int)y;
    if ((double)yi == y) {
        return powInt(x, yi);
    }
    if (x <= 0.0) { return 0.0; }
    return exp(y * ln(x));
}

// ===================== 基础 =====================
/-
Absolute value of a double.
double 的绝对值。
参数：
 - x (double)：任意数
返回：
 - double：|x|
-/
double abs(double x) { if (x < 0.0) { return -x; } return x; }
/-
Absolute value of an int.
int 的绝对值。
参数：
 - x (int)：任意整数
返回：
 - int：|x|
-/
int    abs(int x)    { if (x < 0)   { return -x; } return x; }

/-
Rounds down to the nearest integer, still returned as a double.
向下取整，结果仍是 double。
参数：
 - x (double)：任意数
返回：
 - double：不大于 x 的最近整数
-/
double floor(double x) {
    int i = (int)x;
    if ((double)i > x) { i = i - 1; }
    return (double)i;
}

/-
Rounds up to the nearest integer.
向上取整。
参数：
 - x (double)：任意数
返回：
 - double：不小于 x 的最近整数
-/
double ceil(double x) {
    int i = (int)x;
    if ((double)i < x) { i = i + 1; }
    return (double)i;
}

/-
Rounds to the nearest integer; exact halves go away from zero.
四舍五入，正好一半时远离 0 取整。
参数：
 - x (double)：任意数
返回：
 - double：最接近的整数
-/
double round(double x) {
    if (x >= 0.0) { return floor(x + 0.5); }
    return ceil(x - 0.5);
}

/-
Smaller of two doubles.
两个 double 里较小的那个。
-/
double min(double a, double b) { if (a < b) { return a; } return b; }
/-
Larger of two doubles.
两个 double 里较大的那个。
-/
double max(double a, double b) { if (a > b) { return a; } return b; }
/-
Smaller of two ints.
两个 int 里较小的那个。
-/
int    min(int a, int b)       { if (a < b) { return a; } return b; }
/-
Larger of two ints.
两个 int 里较大的那个。
-/
int    max(int a, int b)       { if (a > b) { return a; } return b; }

/-
Keeps x inside the range [lo, hi].
把 x 限制在 [lo, hi] 之间。
参数：
 - x (double)：要夹的值
 - lo (double)：下界
 - hi (double)：上界
返回：
 - double：夹好之后的值
-/
double clamp(double x, double lo, double hi) {
    if (x < lo) { return lo; }
    if (x > hi) { return hi; }
    return x;
}

/-
Returns -1, 0 or 1 for the sign of x.
返回 -1、0 或 1，表示 x 的符号。
参数：
 - x (double)：任意数
返回：
 - int：符号
-/
int sign(double x) {
    if (x > 0.0) { return  1; }
    if (x < 0.0) { return -1; }
    return 0;
}

// ===================== Vector2 =====================
/-
A simple 2D vector with the usual operators and helpers. ✨
简单的二维向量，带常用运算符和小工具。
-/
class Vector2 {
    private double x;
    private double y;

    /-
    Creates a vector from x and y.
    用 x、y 创建一个向量。
    参数：
     - x (double)：横坐标
     - y (double)：纵坐标
    -/
    public self _init_(double x, double y) {
        self.x = x;
        self.y = y;
    }

    /-
    Creates the zero vector (0, 0).
    创建零向量 (0, 0)。
    -/
    public self _init_() {
        self.x = 0.0;
        self.y = 0.0;
    }

    /-
    X component of the vector.
    返回向量的 x 分量。
    -/
    public double getX() { return self.x; }
    /-
    Y component of the vector.
    返回向量的 y 分量。
    -/
    public double getY() { return self.y; }

    /-
    Returns a copy of this vector.
    返回这个向量的副本。
    -/
    public Vector2 clone() {
        return new Vector2(self.x, self.y);
    }

    /-
    Adds another vector, so you can write a + b.
    和另一个向量相加，可以直接写 a + b。
    -/
    public Vector2 _add_(Vector2 o) {
        return new Vector2(self.x + o.x, self.y + o.y);
    }
    /-
    Subtracts another vector, so you can write a - b.
    和另一个向量相减，可以直接写 a - b。
    -/
    public Vector2 _sub_(Vector2 o) {
        return new Vector2(self.x - o.x, self.y - o.y);
    }
    /-
    Multiplies component by component, so you can write a * b.
    逐分量相乘，可以直接写 a * b。
    -/
    public Vector2 _mul_(Vector2 s) {
        return new Vector2(self.x * s.x, self.y * s.y);
    }
    /-
    Divides component by component, so you can write a / b.
    逐分量相除，可以直接写 a / b。
    -/
    public Vector2 _div_(Vector2 s) {
        return new Vector2(self.x / s.x, self.y / s.y);
    }
    /-
    Negates both components, so you can write -a.
    两个分量取反，可以直接写 -a。
    -/
    public Vector2 _neg_() {
        return new Vector2(-self.x, -self.y);
    }

    /-
    Dot product with another vector.
    和另一个向量做点积。
    返回：
     - double：点积结果
    -/
    public double _dot_(Vector2 o) {
        return self.x * o.x + self.y * o.y;
    }
    /-
    2D cross product, which is the z part of the 3D cross.
    二维叉积，也就是三维叉积的 z 分量。
    返回：
     - double：叉积结果
    -/
    public double cross(Vector2 o) {
        return self.x * o.y - self.y * o.x;
    }

    /-
    Length (magnitude) of this vector.
    这个向量的长度（模）。
    -/
    public double length() {
        return sqrt(self.x * self.x + self.y * self.y);
    }
    /-
    Squared length; cheaper when you only compare lengths.
    长度的平方，只用来比大小时更省。
    -/
    public double lengthSquared() {
        return self.x * self.x + self.y * self.y;
    }

    /-
    Unit vector pointing the same way; the zero vector stays zero.
    同方向的单位向量，零向量还是零向量。
    -/
    public Vector2 normalized() {
        double len = self.length();
        if (len == 0.0) { return new Vector2(0.0, 0.0); }
        return new Vector2(self.x / len, self.y / len);
    }

    /-
    Distance to another vector.
    到另一个向量的距离。
    -/
    public double distance(Vector2 o) {
        double dx = self.x - o.x;
        double dy = self.y - o.y;
        return sqrt(dx * dx + dy * dy);
    }

    /-
    Linear interpolation toward o by t (0 gives self, 1 gives o).
    向 o 线性插值，t 为 0 时是自己，为 1 时是 o。
    参数：
     - o (Vector2)：目标向量
     - t (double)：插值比例
    -/
    public Vector2 lerp(Vector2 o, double t) {
        return new Vector2(
            self.x + (o.x - self.x) * t,
            self.y + (o.y - self.y) * t
        );
    }

    /-
    Rotates this vector around the origin by the given radians.
    绕原点旋转指定弧度。
    参数：
     - radians (double)：旋转角度（弧度）
    -/
    public Vector2 rotated(double radians) {
        double c = cos(radians);
        double s = sin(radians);
        return new Vector2(
            self.x * c - self.y * s,
            self.x * s + self.y * c
        );
    }

    /-
    True when both components are equal.
    两个分量都相等时返回 true。
    -/
    public bool _eq_(Vector2 o) {
        return self.x == o.x && self.y == o.y;
    }

    /-
    Text like "Vector2(1, 2)".
    返回 "Vector2(1, 2)" 这样的文本。
    -/
    public string toString() {
        return "Vector2(" + (string)self.x + ", " + (string)self.y + ")";
    }
}

// ===================== 扩展常量 =====================
const double TAU        = 6.28318530717958647692;
const double HALF_PI    = 1.57079632679489661923;
const double QUARTER_PI = 0.78539816339744830962;
const double INV_PI     = 0.31830988618379067154;
const double INV_2PI    = 0.15915494309189533577;
const double SQRT2      = 1.41421356237309504880;
const double INV_SQRT2  = 0.70710678118654752440;
const double LN2        = 0.69314718055994530942;
const double LN10       = 2.30258509299404568402;
const double EPSILON    = 1e-10;

// ===================== 反三角 =====================
// 用 atan 级数 + 参数约化，误差 < 1e-10
/-
Arctangent in radians; argument reduction keeps the error under 1e-10.
反正切，参数约化后误差小于 1e-10。
参数：
 - x (double)：任意数
返回：
 - double：atan(x)，范围 (-PI/2, PI/2)
-/
double atan(double x) {
    if (x < 0.0) { return -atan(-x); }
    if (x > 1.0) { return HALF_PI - atan(1.0 / x); }
    // 把 x 缩到 |x| <= 1/3，级数收敛极快
    if (x > 0.5) {
        return QUARTER_PI + atan((x - 1.0) / (x + 1.0));
    }
    double result = 0.0;
    double term = x;
    double x2 = x * x;
    for (int n = 0; n < 30; n++) {
        result = result + term / (double)(2 * n + 1);
        term = term * (-x2);
    }
    return result;
}

/-
Angle of the point (x, y) in radians, in (-PI, PI].
求点 (x, y) 的方向角，范围 (-PI, PI]。
参数：
 - y (double)：纵坐标
 - x (double)：横坐标
返回：
 - double：极角（弧度）
-/
double atan2(double y, double x) {
    if (x > 0.0) { return atan(y / x); }
    if (x < 0.0) {
        if (y >= 0.0) { return atan(y / x) + PI; }
        return atan(y / x) - PI;
    }
    if (y > 0.0) { return HALF_PI; }
    if (y < 0.0) { return -HALF_PI; }
    return 0.0;
}

/-
Arcsine in radians; input outside [-1, 1] is clamped to the ends.
反正弦，超出 [-1, 1] 的输入会夹到端点。
参数：
 - x (double)：正弦值
返回：
 - double：角度（弧度）
-/
double asin(double x) {
    if (x <= -1.0) { return -HALF_PI; }
    if (x >= 1.0)  { return  HALF_PI; }
    return atan(x / sqrt(1.0 - x * x));
}

/-
Arccosine in radians.
反余弦。
参数：
 - x (double)：余弦值
返回：
 - double：角度（弧度）
-/
double acos(double x) {
    return HALF_PI - asin(x);
}

// ===================== 双曲 =====================
/-
Hyperbolic sine.
双曲正弦。
-/
double sinh(double x) {
    double ex = exp(x);
    double einv = 1.0 / ex;
    return (ex - einv) / 2.0;
}
/-
Hyperbolic cosine.
双曲余弦。
-/
double cosh(double x) {
    double ex = exp(x);
    double einv = 1.0 / ex;
    return (ex + einv) / 2.0;
}
/-
Hyperbolic tangent.
双曲正切。
-/
double tanh(double x) {
    double ex = exp(x);
    double einv = 1.0 / ex;
    double den = ex + einv;
    if (den == 0.0) { return 0.0; }
    return (ex - einv) / den;
}

// ===================== 对数扩展 =====================
/-
Base-10 logarithm.
以 10 为底的对数。
-/
double log10(double x) { return ln(x) / LN10; }
/-
Base-2 logarithm.
以 2 为底的对数。
-/
double log2(double x)  { return ln(x) / LN2;  }
/-
Logarithm of x in an arbitrary base; base 1 returns 0.
任意底数的对数，底数为 1 时返回 0。
参数：
 - base (double)：底
 - x (double)：真数
返回：
 - double：log_base(x)
-/
double log(double base, double x) {
    double d = ln(base);
    if (d == 0.0) { return 0.0; }
    return ln(x) / d;
}

// ===================== 角度 =====================
/-
Converts degrees to radians.
角度转弧度。
-/
double degToRad(double deg) { return deg * PI / 180.0; }
/-
Converts radians to degrees.
弧度转角度。
-/
double radToDeg(double rad) { return rad * 180.0 / PI; }

// ===================== 数值工具 =====================
/-
Square of x, handy for short formulas.
x 的平方，写短公式时顺手。
-/
double sqr(double x) { return x * x; }
/-
Fractional part of x, always in [0, 1).
x 的小数部分，范围 [0, 1)。
-/
double fract(double x) { return x - floor(x); }

/-
Mathematical modulo, flattened to follow the sign of y.
数学取模，结果的符号跟 y 一致。
参数：
 - x (double)：被除数
 - y (double)：除数，为 0 时返回 0
返回：
 - double：x mod y
-/
double mod(double x, double y) {
    if (y == 0.0) { return 0.0; }
    return x - floor(x / y) * y;    // 结果符号跟 y 一致（数学 mod）
}

/-
Linear interpolation between a and b.
在 a 和 b 之间做线性插值。
参数：
 - a (double)：起点
 - b (double)：终点
 - t (double)：比例，0 给 a，1 给 b
返回：
 - double：插值结果
-/
double lerp(double a, double b, double t) { return a + (b - a) * t; }

/-
Clamps x to [0, 1].
把 x 夹到 [0, 1]。
-/
double clamp01(double x) {
    if (x < 0.0) { return 0.0; }
    if (x > 1.0) { return 1.0; }
    return x;
}

/-
Smooth Hermite step from e0 to e1.
从 e0 到 e1 的平滑阶跃。
参数：
 - e0 (double)：起点
 - e1 (double)：终点
 - x (double)：输入
返回：
 - double：[0, 1] 之间的平滑值
-/
double smoothstep(double e0, double e1, double x) {
    if (e0 == e1) { return 0.0; }
    double t = clamp01((x - e0) / (e1 - e0));
    return t * t * (3.0 - 2.0 * t);
}

/-
Even smoother step (Perlin's improved version).
更平滑的阶跃（Perlin 改进版）。
参数：
 - e0 (double)：起点
 - e1 (double)：终点
 - x (double)：输入
返回：
 - double：[0, 1] 之间的平滑值
-/
double smootherstep(double e0, double e1, double x) {
    if (e0 == e1) { return 0.0; }
    double t = clamp01((x - e0) / (e1 - e0));
    return t * t * t * (t * (t * 6.0 - 15.0) + 10.0);
}

/-
Compares two doubles with a tolerance.
带容差地比较两个 double。
参数：
 - a (double)：第一个数
 - b (double)：第二个数
 - eps (double)：允许的误差，负数会取绝对值
返回：
 - bool：两者足够接近时为 true
-/
bool isApprox(double a, double b, double eps) {
    if (eps < 0.0) { eps = -eps; }
    double d = a - b;
    if (d < 0.0) { d = -d; }
    return d <= eps;
}

// ===================== 整数工具 =====================
/-
Greatest common divisor, always non-negative.
最大公约数，结果非负。
参数：
 - a (int)：第一个数
 - b (int)：第二个数
返回：
 - int：gcd
-/
int gcd(int a, int b) {
    if (a < 0) { a = -a; }
    if (b < 0) { b = -b; }
    while (b != 0) {
        int t = a % b;
        a = b;
        b = t;
    }
    return a;
}
/-
Least common multiple; 0 when either side is 0.
最小公倍数，任一边为 0 时返回 0。
-/
int lcm(int a, int b) {
    if (a == 0) { return 0; }
    if (b == 0) { return 0; }
    return abs(a / gcd(a, b) * b);
}
/-
True when n is a prime number.
n 是素数时返回 true。
-/
bool isPrime(int n) {
    if (n < 2) { return false; }
    if (n < 4) { return true; }
    if (n % 2 == 0) { return false; }
    if (n % 3 == 0) { return false; }
    int i = 5;
    while (i * i <= n) {
        if (n % i == 0) { return false; }
        if (n % (i + 2) == 0) { return false; }
        i = i + 6;
    }
    return true;
}
/-
n factorial as a double; negative n returns 0.
阶乘，结果用 double 表示，负数返回 0。
-/
double factorial(int n) {
    if (n < 0) { return 0.0; }
    double r = 1.0;
    for (int i = 2; i <= n; i++) {
        r = r * (double)i;
    }
    return r;
}
/-
The n-th Fibonacci number as int64.
第 n 个斐波那契数，返回 int64。
-/
int64 fibonacci(int n) {
    if (n < 0) { return 0; }
    if (n < 2) { return (int64)n; }
    int64 a = 0;
    int64 b = 1;
    for (int i = 2; i <= n; i++) {
        int64 t = a + b;
        a = b;
        b = t;
    }
    return b;
}

// ===================== 统计 =====================
/-
Sum of all values in the list.
列表里所有值相加。
返回：
 - double：总和，空列表为 0
-/
double sum(List<double> values) {
    double s = 0.0;
    for (int i = 0; i < values.size(); i++) {
        s = s + values[i];
    }
    return s;
}
/-
Arithmetic mean; an empty list gives 0.
算术平均值，空列表返回 0。
-/
double mean(List<double> values) {
    if (values.size() == 0) { return 0.0; }
    return sum(values) / (double)values.size();
}
/-
Population variance, divided by n.
总体方差，除以 n。
-/
double variance(List<double> values) {
    int n = values.size();
    if (n == 0) { return 0.0; }
    double m = mean(values);
    double s = 0.0;
    for (int i = 0; i < n; i++) {
        double d = values[i] - m;
        s = s + d * d;
    }
    return s / (double)n;
}
/-
Standard deviation.
标准差。
-/
double stddev(List<double> values) {
    return sqrt(variance(values));
}
/-
New list sorted in ascending order (bubble sort, keeps the input untouched).
返回升序排好的新列表（冒泡排序，不改动原列表）。
返回：
 - List<double>：排好序的副本
-/
List<double> sorted(List<double> values) {
    List<double> result = List<double>();
    for (int i = 0; i < values.size(); i++) {
        result.add(values[i]);
    }
    int n = result.size();
    for (int i = 0; i < n - 1; i++) {
        for (int j = 0; j < n - 1 - i; j++) {
            if (result[j] > result[j + 1]) {
                double tmp = result[j];
                result[j] = result[j + 1];
                result[j + 1] = tmp;
            }
        }
    }
    return result;
}
/-
Median value; an even count averages the two middle values.
中位数，个数为偶数时取中间两个的平均。
-/
double median(List<double> values) {
    int n = values.size();
    if (n == 0) { return 0.0; }
    List<double> s = sorted(values);
    if (n % 2 == 1) { return s[n / 2]; }
    return (s[n / 2 - 1] + s[n / 2]) / 2.0;
}

// ===================== 伪随机（确定性 LCG） =====================
/-
A tiny deterministic pseudo-random generator (LCG) — same seed, same sequence.
小巧的确定性伪随机数生成器（线性同余），同种子同序列。
-/
class Random {
    private int64 _state;

    /-
    Creates a generator from a seed; seed 0 is turned into 1.
    用种子创建生成器，种子 0 会被换成 1。
    -/
    public self _init_(int64 seed) {
        if (seed == 0) { seed = 1; }
        self._state = seed;
    }
    /-
    Creates a generator with the default seed 12345.
    用默认种子 12345 创建生成器。
    -/
    public self _init_() {
        self._state = 12345;
    }
    /-
    Next raw value in [0, 2^31 - 1].
    下一个原始值，范围 [0, 2^31 - 1]。
    -/
    public int64 next() {
        self._state = (self._state * 1103515245 + 12345) % 2147483647;
        if (self._state < 0) { self._state = self._state + 2147483647; }
        return self._state;
    }
    /-
    Next value as a double in [0, 1).
    下一个 double，范围 [0, 1)。
    -/
    public double nextDouble() {
        return (double)self.next() / 2147483647.0;
    }
    /-
    Integer in [lo, hi); returns lo when hi <= lo.
    返回 [lo, hi) 内的整数，hi <= lo 时直接返回 lo。
    -/
    public int range(int lo, int hi) {
        if (hi <= lo) { return lo; }
        int span = hi - lo;
        return lo + (int)(self.next() % (int64)span);
    }
    /-
    Double in [lo, hi).
    返回 [lo, hi) 内的 double。
    -/
    public double rangeDouble(double lo, double hi) {
        return lo + self.nextDouble() * (hi - lo);
    }
}

// ===================== 二次方程 =====================
// 返回实根列表：0 个（无解）/ 1 个（重根）/ 2 个（升序）
/-
Real roots of a*x^2 + b*x + c = 0.
解一元二次方程 a*x^2 + b*x + c = 0。
参数：
 - a (double)：二次项系数
 - b (double)：一次项系数
 - c (double)：常数项
返回：
 - List<double>：0 个（无实根）、1 个（重根）或 2 个（升序）实根
-/
List<double> solveQuadratic(double a, double b, double c) {
    List<double> result = List<double>();
    if (a == 0.0) {
        if (b == 0.0) { return result; }
        result.add(-c / b);
        return result;
    }
    double disc = b * b - 4.0 * a * c;
    if (disc < 0.0) { return result; }
    if (disc == 0.0) {
        result.add(-b / (2.0 * a));
        return result;
    }
    double sq = sqrt(disc);
    double r1 = (-b - sq) / (2.0 * a);
    double r2 = (-b + sq) / (2.0 * a);
    if (r1 > r2) {
        double t = r1;
        r1 = r2;
        r2 = t;
    }
    result.add(r1);
    result.add(r2);
    return result;
}

// ===================== Vector3 =====================
/-
A simple 3D vector with the usual operators and helpers.
简单的三维向量，带常用运算符和小工具。
-/
class Vector3 {
    private double x;
    private double y;
    private double z;

    /-
    Creates a vector from x, y and z.
    用 x、y、z 创建一个向量。
    -/
    public self _init_(double x, double y, double z) {
        self.x = x;
        self.y = y;
        self.z = z;
    }
    /-
    Creates the zero vector (0, 0, 0).
    创建零向量 (0, 0, 0)。
    -/
    public self _init_() {
        self.x = 0.0;
        self.y = 0.0;
        self.z = 0.0;
    }

    /-
    X component of the vector.
    返回向量的 x 分量。
    -/
    public double getX() { return self.x; }
    /-
    Y component of the vector.
    返回向量的 y 分量。
    -/
    public double getY() { return self.y; }
    /-
    Z component of the vector.
    返回向量的 z 分量。
    -/
    public double getZ() { return self.z; }

    /-
    Returns a copy of this vector.
    返回这个向量的副本。
    -/
    public Vector3 clone() {
        return new Vector3(self.x, self.y, self.z);
    }
    /-
    Adds another vector, so you can write a + b.
    和另一个向量相加，可以直接写 a + b。
    -/
    public Vector3 _add_(Vector3 o) {
        return new Vector3(self.x + o.x, self.y + o.y, self.z + o.z);
    }
    /-
    Subtracts another vector, so you can write a - b.
    和另一个向量相减，可以直接写 a - b。
    -/
    public Vector3 _sub_(Vector3 o) {
        return new Vector3(self.x - o.x, self.y - o.y, self.z - o.z);
    }
    /-
    Multiplies component by component, so you can write a * b.
    逐分量相乘，可以直接写 a * b。
    -/
    public Vector3 _mul_(Vector3 s) {
        return new Vector3(self.x * s.x, self.y * s.y, self.z * s.z);
    }
    /-
    Divides component by component, so you can write a / b.
    逐分量相除，可以直接写 a / b。
    -/
    public Vector3 _div_(Vector3 s) {
        return new Vector3(self.x / s.x, self.y / s.y, self.z / s.z);
    }
    /-
    Negates all three components, so you can write -a.
    三个分量取反，可以直接写 -a。
    -/
    public Vector3 _neg_() {
        return new Vector3(-self.x, -self.y, -self.z);
    }
    /-
    Dot product with another vector.
    和另一个向量做点积。
    -/
    public double _dot_(Vector3 o) {
        return self.x * o.x + self.y * o.y + self.z * o.z;
    }
    /-
    Cross product with another vector.
    和另一个向量做叉积。
    返回：
     - Vector3：垂直于两者的新向量
    -/
    public Vector3 cross(Vector3 o) {
        return new Vector3(
            self.y * o.z - self.z * o.y,
            self.z * o.x - self.x * o.z,
            self.x * o.y - self.y * o.x
        );
    }
    /-
    Length (magnitude) of this vector.
    这个向量的长度（模）。
    -/
    public double length() {
        return sqrt(self.x * self.x + self.y * self.y + self.z * self.z);
    }
    /-
    Squared length; cheaper when you only compare lengths.
    长度的平方，只用来比大小时更省。
    -/
    public double lengthSquared() {
        return self.x * self.x + self.y * self.y + self.z * self.z;
    }
    /-
    Unit vector pointing the same way; the zero vector stays zero.
    同方向的单位向量，零向量还是零向量。
    -/
    public Vector3 normalized() {
        double len = self.length();
        if (len == 0.0) { return new Vector3(0.0, 0.0, 0.0); }
        return new Vector3(self.x / len, self.y / len, self.z / len);
    }
    /-
    Distance to another vector.
    到另一个向量的距离。
    -/
    public double distance(Vector3 o) {
        double dx = self.x - o.x;
        double dy = self.y - o.y;
        double dz = self.z - o.z;
        return sqrt(dx * dx + dy * dy + dz * dz);
    }
    /-
    Linear interpolation toward o by t (0 gives self, 1 gives o).
    向 o 线性插值，t 为 0 时是自己，为 1 时是 o。
    -/
    public Vector3 lerp(Vector3 o, double t) {
        return new Vector3(
            self.x + (o.x - self.x) * t,
            self.y + (o.y - self.y) * t,
            self.z + (o.z - self.z) * t
        );
    }
    /-
    Rotates this vector around an axis by the given radians (Rodrigues' formula).
    The axis is normalized automatically; a zero axis leaves the vector unchanged.
    绕给定轴旋转指定弧度（Rodrigues 旋转公式）。轴会自动归一化；零轴时返回原向量的副本。
    参数：
     - axis (Vector3)：旋转轴
     - radians (double)：旋转角度（弧度）
    -/
    public Vector3 rotated(Vector3 axis, double radians) {
        double axisLen = axis.length();
        if (axisLen == 0.0) { return self.clone(); }
        double kx = axis.x / axisLen;
        double ky = axis.y / axisLen;
        double kz = axis.z / axisLen;
        double c = cos(radians);
        double s = sin(radians);
        double t = 1.0 - c;
        return new Vector3(
            self.x * (t * kx * kx + c) + self.y * (t * kx * ky - s * kz) + self.z * (t * kx * kz + s * ky),
            self.x * (t * ky * kx + s * kz) + self.y * (t * ky * ky + c) + self.z * (t * ky * kz - s * kx),
            self.x * (t * kz * kx - s * ky) + self.y * (t * kz * ky + s * kx) + self.z * (t * kz * kz + c)
        );
    }

    /-
    True when all three components are equal.
    三个分量都相等时返回 true。
    -/
    public bool _eq_(Vector3 o) {
        return self.x == o.x && self.y == o.y && self.z == o.z;
    }
    /-
    Text like "Vector3(1, 2, 3)".
    返回 "Vector3(1, 2, 3)" 这样的文本。
    -/
    public string toString() {
        return "Vector3(" + (string)self.x + ", " + (string)self.y + ", " + (string)self.z + ")";
    }
}

// ===================== Matrix2 =====================
/-
A 2x2 matrix with add, multiply, determinant, inverse and 2D transforms. 🧮
2x2 矩阵：加法、乘法、行列式、逆矩阵和二维变换。
-/
class Matrix2 {
    private double a; private double b;
    private double c; private double d;

    /-
    Creates a matrix from four values, laid out as a b / c d.
    用四个数创建矩阵，按 a b / c d 排列。
    -/
    public self _init_(double a, double b, double c, double d) {
        self.a = a; self.b = b;
        self.c = c; self.d = d;
    }
    /-
    Creates the identity matrix.
    创建单位矩阵。
    -/
    public self _init_() {
        self.a = 1.0; self.b = 0.0;
        self.c = 0.0; self.d = 1.0;
    }
    /-
    Read the matrix entries in a b / c d layout.
    按 a b / c d 布局读取矩阵元素。
    -/
    public double getA() { return self.a; }
    public double getB() { return self.b; }
    public double getC() { return self.c; }
    public double getD() { return self.d; }
    /-
    Subtracts another matrix element by element.
    逐元素减去另一个矩阵。
    -/
    public Matrix2 _sub_(Matrix2 m) {
        return new Matrix2(self.a - m.a, self.b - m.b, self.c - m.c, self.d - m.d);
    }
    /-
    Multiplies every entry by a scalar.
    把每个元素乘以一个标量。
    -/
    public Matrix2 scale(double s) {
        return new Matrix2(self.a * s, self.b * s, self.c * s, self.d * s);
    }
    /-
    Transforms a Vector2 point.
    变换一个 Vector2 点。
    -/
    public Vector2 transform(Vector2 p) {
        return new Vector2(self.a * p.getX() + self.b * p.getY(), self.c * p.getX() + self.d * p.getY());
    }
    /-
    Adds two matrices element by element.
    两个矩阵逐元素相加。
    -/
    public Matrix2 _add_(Matrix2 m) {
        return new Matrix2(self.a + m.a, self.b + m.b, self.c + m.c, self.d + m.d);
    }
    /-
    Multiplies two matrices.
    两个矩阵相乘。
    -/
    public Matrix2 _mul_(Matrix2 m) {
        return new Matrix2(
            self.a * m.a + self.b * m.c,
            self.a * m.b + self.b * m.d,
            self.c * m.a + self.d * m.c,
            self.c * m.b + self.d * m.d
        );
    }
    /-
    Determinant of the matrix.
    矩阵的行列式。
    -/
    public double det() { return self.a * self.d - self.b * self.c; }
    /-
    Transposed copy of the matrix.
    返回转置后的新矩阵。
    -/
    public Matrix2 transpose() {
        return new Matrix2(self.a, self.c, self.b, self.d);
    }
    /-
    Inverse matrix, or an all-zero matrix when the determinant is 0.
    逆矩阵；行列式为 0 时返回全零矩阵。
    -/
    public Matrix2 inverse() {
        double dv = self.det();
        if (dv == 0.0) { return new Matrix2(0.0, 0.0, 0.0, 0.0); }
        return new Matrix2(
            self.d / dv, -self.b / dv,
            -self.c / dv, self.a / dv
        );
    }
    // ★ 用标量参数而非 Vector2，避免跨类访问 private
    /-
    Applies the matrix to the point (x, y).
    把矩阵作用到点 (x, y) 上。
    参数：
     - x (double)：点的横坐标
     - y (double)：点的纵坐标
    返回：
     - Vector2：变换后的点
    -/
    public Vector2 transformXY(double x, double y) {
        return new Vector2(
            self.a * x + self.b * y,
            self.c * x + self.d * y
        );
    }
    /-
    Text like "Matrix2[a, b; c, d]".
    返回 "Matrix2[a, b; c, d]" 这样的文本。
    -/
    public string toString() {
        return "Matrix2[" + (string)self.a + ", " + (string)self.b + "; " +
               (string)self.c + ", " + (string)self.d + "]";
    }
}