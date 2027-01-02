# 数学（math.v）

`Code.math` 是一套不依赖外部库的数学工具箱：常量、三角 / 反三角 / 双曲函数、幂与对数、数值小工具、整数算法、统计函数，以及轻量的 2D / 3D 向量和 2×2 矩阵。全部是纯 Vox 实现（泰勒级数、牛顿迭代等），所以任何能跑 Vox 的平台都能用；代价是精度和速度不如 C 标准库。

```vox
using Code;
using Code.math;
```

## 1. 最小示例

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

## 2. 常量

| 常量 | 近似值 | 说明 |
|---|---|---|
| `math.PI` | 3.14159265… | 圆周率 |
| `math.E` | 2.71828182… | 自然常数 |
| `math.TAU` | 6.28318530… | `2 * PI` |
| `math.HALF_PI` | 1.57079632… | `PI / 2` |
| `math.QUARTER_PI` | 0.78539816… | `PI / 4` |
| `math.INV_PI` | 0.31830988… | `1 / PI` |
| `math.INV_2PI` | 0.15915494… | `1 / (2 * PI)` |
| `math.SQRT2` | 1.41421356… | `√2` |
| `math.INV_SQRT2` | 0.70710678… | `1 / √2` |
| `math.LN2` / `math.LN10` | 0.6931… / 2.3025… | `ln 2`、`ln 10` |
| `math.EPSILON` | `1e-10` | 默认浮点比较容差 |

## 3. 基础与数值工具

| 函数 | 说明 |
|---|---|
| `math.sqrt(double)` | 牛顿迭代开方；负数返回 `0` |
| `math.abs(double)` / `math.abs(int)` | 绝对值（两个重载） |
| `math.floor(double)` / `math.ceil(double)` | 向下 / 向上取整，结果仍是 `double` |
| `math.round(double)` | 四舍五入；正好 `.5` 时远离 0 |
| `math.min(a, b)` / `math.max(a, b)` | 较小 / 较大值，`int` 与 `double` 各一个重载 |
| `math.clamp(x, lo, hi)` | 把 `x` 限制到 `[lo, hi]` |
| `math.clamp01(x)` | 把 `x` 限制到 `[0, 1]` |
| `math.sign(double)` | 返回 `-1`、`0` 或 `1` |
| `math.sqr(double)` | `x * x` |
| `math.fract(double)` | 小数部分，落在 `[0, 1)` |
| `math.mod(x, y)` | 数学取模，结果符号跟 `y` 一致；`y == 0` 返回 `0` |
| `math.lerp(a, b, t)` | 线性插值，`t=0` 得 `a`，`t=1` 得 `b` |
| `math.smoothstep(e0, e1, x)` | 平滑阶跃，输出 `[0, 1]` |
| `math.smootherstep(e0, e1, x)` | 更平滑的阶跃（Perlin 改进版） |
| `math.isApprox(a, b, eps)` | 带容差比较两个 `double` |

```vox
double t = math.clamp01(math.smoothstep(0.0, 100.0, 42.0));
bool same = math.isApprox(0.1 + 0.2, 0.3, 1e-9);
```

## 4. 三角、反三角与双曲

| 函数 | 说明 |
|---|---|
| `math.normalizeAngle(double)` | 把角度折算到 `[-PI, PI]` |
| `math.sin` / `math.cos` / `math.tan(double)` | 正弦 / 余弦 / 正切，参数为弧度 |
| `math.asin` / `math.acos(double)` | 反正弦 / 反余弦，输入超出 `[-1, 1]` 会夹到端点 |
| `math.atan(double)` | 反正切，范围 `(-PI/2, PI/2)` |
| `math.atan2(y, x)` | 点 `(x, y)` 的极角，范围 `(-PI, PI]`；**注意参数顺序是 y 在前** |
| `math.sinh` / `math.cosh` / `math.tanh(double)` | 双曲函数 |
| `math.degToRad(double)` / `math.radToDeg(double)` | 角度 / 弧度互转 |

`tan` 在余弦为 0 时直接返回 `0`，不会产生 `inf`；用 `atan2` 而不是 `atan(y / x)` 才能正确处理各象限。

## 5. 幂与对数

| 函数 | 说明 |
|---|---|
| `math.powInt(x, n)` | 整数次幂，快速幂；`n` 可为负 |
| `math.pow(x, y)` | 一般幂；`y` 是整数时走精确的快速幂 |
| `math.exp(x)` | `e^x`，级数展开 |
| `math.ln(x)` | 自然对数；`x <= 0` 返回 `0` |
| `math.log10(x)` / `math.log2(x)` | 以 10 / 2 为底 |
| `math.log(base, x)` | 任意底；`base == 1` 返回 `0` |

```vox
double v = math.pow(2.0, 10.0);       // 1024
double bits = math.log2(1024.0);      // 10
```

## 6. 整数工具

| 函数 | 说明 |
|---|---|
| `math.gcd(a, b)` | 最大公约数，结果非负 |
| `math.lcm(a, b)` | 最小公倍数，任一方为 0 时返回 0 |
| `math.isPrime(n)` | 素数判断（试除到 `√n`） |
| `math.factorial(n)` | 阶乘，结果用 `double`；`n < 0` 返回 `0` |
| `math.fibonacci(n)` | 第 `n` 个斐波那契数，返回 `int64` |

`fibonacci` 在 `n >= 93` 时超出 `int64` 范围；`factorial` 结果很大时会溢出为 `inf`。

## 7. 统计

| 函数 | 说明 |
|---|---|
| `math.sum(List<double>)` | 求和，空列表为 0 |
| `math.mean(List<double>)` | 算术平均，空列表为 0 |
| `math.variance(List<double>)` | **总体**方差（除以 n） |
| `math.stddev(List<double>)` | 标准差 |
| `math.median(List<double>)` | 中位数，偶数个取中间两个的平均 |
| `math.sorted(List<double>)` | 返回升序新列表（冒泡排序，不改原列表） |

统计函数只接受 `List<double>`。`sorted` 是 O(n²) 的冒泡排序，数据量大时请自己排序；`variance` 没有样本（除以 n−1）版本。

## 8. 解一元二次方程

```vox
List<double> roots = math.solveQuadratic(1.0, -3.0, 2.0);
// roots = [1, 2]
```

返回实根列表：0 个（无实根）、1 个（重根）或 2 个（升序）。`a == 0` 时退化为一次方程；`a` 和 `b` 都为 0 时返回空列表。

## 9. `math.Vector2`（二维向量）

```vox
math.Vector2 v = new math.Vector2(3.0, 4.0);
math.Vector2 zero = new math.Vector2();        // (0, 0)
```

| 成员 | 说明 |
|---|---|
| `clone()` | 复制一个向量 |
| `getX()` / `getY()` | 读取 x / y 分量 |
| `+` `-` `*` `/` `-x` | 对应 `_add_` / `_sub_` / `_mul_` / `_div_` / `_neg_`，都返回新向量 |
| `a._dot_(b)` | 点积（普通方法调用，没有运算符语法） |
| `cross(Vector2)` | 二维叉积（三维叉积的 z 分量） |
| `length()` / `lengthSquared()` | 模 / 模的平方 |
| `normalized()` | 单位向量；零向量仍是零 |
| `distance(Vector2)` | 两点距离 |
| `lerp(Vector2 o, double t)` | 向 `o` 插值 |
| `rotated(double radians)` | 绕原点旋转 |
| `==` | 分量完全相等时为 `true`（`_eq_`） |
| `toString()` | 形如 `Vector2(3, 4)` |

向量是不可变的：所有运算都返回新对象，不会修改原向量。`/` 是逐分量除法。分量可通过 `getX()` / `getY()` 读取；字段本身仍是 `private`。

## 10. `math.Vector3`（三维向量）

```vox
math.Vector3 p = new math.Vector3(1.0, 2.0, 3.0);
math.Vector3 n = p.normalized();
math.Vector3 c = p.cross(new math.Vector3(0.0, 1.0, 0.0));
```

方法与 `Vector2` 基本一致（`clone`、`+ - * /`、取负、`_dot_`、`cross`、`length`、`lengthSquared`、`normalized`、`distance`、`lerp`、`==`、`toString`），区别是：

- `cross` 是真正的三维叉积；
- `rotated(axis, radians)` 使用 Rodrigues 公式绕任意轴旋转；轴会自动归一化，零轴时返回原向量的副本。
- 分量可通过 `getX()` / `getY()` / `getZ()` 读取；字段本身仍是 `private`。

## 11. `math.Matrix2`（2×2 矩阵）

```vox
math.Matrix2 m = new math.Matrix2(2.0, 0.0, 0.0, 2.0);   // a b / c d
math.Matrix2 id = new math.Matrix2();                     // 单位矩阵
math.Matrix2 inv = m.inverse();
math.Vector2 p = m.transformXY(1.0, 2.0);
```

| 成员 | 说明 |
|---|---|
| `_init_(a, b, c, d)` | 按 `a b / c d` 排列初始化 |
| `_init_()` | 单位矩阵 |
| `+` `-` `*` | 逐元素加法 / 逐元素减法（`_sub_`）/ 矩阵乘法（`_mul_`） |
| `scale(double s)` | 每个元素乘以标量 `s` |
| `getA()` / `getB()` / `getC()` / `getD()` | 读取 `a b / c d` 四个元素 |
| `det()` | 行列式 |
| `transpose()` | 转置（新矩阵） |
| `inverse()` | 逆矩阵；行列式为 0 时返回全零矩阵 |
| `transform(Vector2 p)` | 变换一个 `Vector2` 点 |
| `transformXY(x, y)` | 把点 `(x, y)` 变换成 `Vector2` |
| `toString()` | 形如 `Matrix2[2, 0; 0, 2]` |

`_sub_` 也可写作 `-`；`scale(s)`、`transform(Vector2)` 和 `transformXY(x, y)` 都可用。

## 12. `math.Random`（确定性 LCG）

| 成员 | 说明 |
|---|---|
| `new math.Random(int64 seed)` | 指定种子；种子 0 会被换成 1 |
| `new math.Random()` | 默认种子 12345 |
| `next()` | 下一个原始值，`int64`，范围 `[0, 2^31-1]` |
| `nextDouble()` | `[0, 1)` 的 `double` |
| `range(lo, hi)` | `[lo, hi)` 的整数；`hi <= lo` 时返回 `lo` |
| `rangeDouble(lo, hi)` | `[lo, hi)` 的 `double` |

这是模块自带的线性同余生成器，适合可复现的测试和程序化内容；它和 `Code.random` 的 `Random`（xorshift32、更多便捷方法）是两个不同的类，注意 `using` 后的名字冲突。

## 13. 注意事项

1. **精度不是标准库级**：`sin` / `cos` / `exp` / `ln` 都是级数近似，通常误差在 `1e-10` 左右；`exp` 在大参数、`ln` 在接近 0 时误差会明显变大。
2. **定义域被“软化”**：`sqrt(-1)` 返回 0、`ln(0)` 返回 0、`pow(-1, 0.5)` 返回 0，不会抛异常；需要严格报错时请自己先检查。
3. **同名函数要加前缀**：`min` / `max` / `abs` / `round` 等名字很常见，同时 `using` 多个模块时用 `math.min(...)` 明确调用。
4. **向量与矩阵分量**：字段仍是 `private`；用 `getX/getY/getZ` 和矩阵的 `getA/getB/getC/getD` 读取。向量除法是逐分量的。
6. **统计函数只吃 `List<double>`**：整数列表请先转成 `double`。
7. **`sorted` 是 O(n²)**：大数据请用标准库排序后自己算统计量。
