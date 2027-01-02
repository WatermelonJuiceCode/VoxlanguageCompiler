/-
## random (module)

A tiny xorshift32 random number generator. Seed it once, then ask for numbers;
the same seed always gives the same sequence, which is handy for tests and games. 😊

## random（随机数）
小巧的 xorshift32 随机数生成器。设置一次种子，之后不断取数；
同一个种子每次都会得到同样的序列，测试和游戏都很方便。
-/

using Code.time;

/-
A xorshift32 pseudo-random generator; seed it, then pull numbers out.
xorshift32 伪随机数生成器：先设种子，再不断取数。
-/
class Random {
    private uint32 state;

    /-
    Seeds the generator; a seed of 0 is replaced by 1.
    设置种子，种子 0 会被换成 1。
    参数：
     - seed (uint32)：种子
    -/
    public self _init_(uint32 seed) {
        if (seed == 0) { seed = 1; }
        self.state = seed;
    }

    /-
    Creates a generator seeded from the current time.
    用当前时间做种子创建一个生成器。
    -/
    public static Random now() {
        return new Random((uint32)time.now());
    }

    private uint32 nextU32() {
        uint32 x = self.state;
        x = x ^ (x << 13);
        x = x ^ (x >> 17);
        x = x ^ (x << 5);
        self.state = x;
        return x;
    }

    /-
    Integer in [0, n); returns 0 when n <= 0.
    返回 [0, n) 内的整数，n <= 0 时返回 0。
    -/
    public int next(int n) {
        if (n <= 0) { return 0; }
        uint32 v = self.nextU32();
        return int(v % uint32(n));
    }

    /-
    Integer in [min, max], both ends included.
    返回 [min, max] 内的整数，两端都包含。
    -/
    public int range(int min, int max) {
        if (max <= min) { return min; }
        return min + self.next(max - min + 1);
    }

    /-
    A random true or false.
    随机返回 true 或 false。
    -/
    public bool nextBool() {
        return (self.nextU32() & 1) == 1;
    }

    /-
    Uniform double in [0, 1), 23 bits of precision. ★
    [0, 1) 之间的均匀分布，取 23 位精度。
    -/
    public double nextDouble() {
        // 取 23 位（float 尾数长度）精度即可；如需更高精度可拼两次
        uint32 v = self.nextU32() >> 9;      // 保留高 23 位
        return (double)v / 8388608.0;         // 2^23
    }

    /-
    Uniform double in [lo, hi). ★
    [lo, hi) 之间的均匀分布。
    参数：
     - lo (double)：下界
     - hi (double)：上界
    -/
    public double rangeDouble(double lo, double hi) {
        if (hi <= lo) { return lo; }
        return lo + self.nextDouble() * (hi - lo);
    }

    /-
    Returns true with the given probability, otherwise false.
    probability <= 0 always returns false; probability >= 1 always returns true.
    以给定概率返回 true：probability <= 0 永远 false，>= 1 永远 true。
    -/
    public bool chance(double probability) {
        if (probability <= 0.0) { return false; }
        if (probability >= 1.0) { return true; }
        return self.nextDouble() < probability;
    }

    /-
    Pick an index in [0, weights.size()) with probability proportional to weight.
    Returns -1 for an empty list or when all weights are zero. Negative or NaN
    weights raise ValueException.
    按权重比例选择 [0, weights.size()) 的下标；空列表或全零权重返回 -1，
    负数或 NaN 权重抛 ValueException。
    -/
    public int weightedIndex(List<double> weights) {
        if (weights.size() == 0) { return -1; }
        double total = 0.0;
        int i = 0;
        while (i < weights.size()) {
            double w = weights[i];
            if (!(w >= 0.0)) { raise ValueException("random: weight must be finite and non-negative"); }
            total = total + w;
            i = i + 1;
        }
        if (!(total > 0.0)) { return -1; }
        double pick = self.nextDouble() * total;
        double acc = 0.0;
        i = 0;
        while (i < weights.size()) {
            acc = acc + weights[i];
            if (pick < acc) { return i; }
            i = i + 1;
        }
        // Floating-point rounding fallback: return the last positive-weight item.
        i = weights.size() - 1;
        while (i >= 0) {
            if (weights[i] > 0.0) { return i; }
            i = i - 1;
        }
        return -1;
    }

    /-
    Return a shuffled copy of an int list (Fisher-Yates, input unchanged).
    返回打乱后的 int 列表（Fisher-Yates，且不修改输入）。
    -/
    public List<int> shuffledInts(List<int> values) {
        List<int> result = [];
        int i = 0;
        while (i < values.size()) { result.add(values[i]); i = i + 1; }
        int j = result.size() - 1;
        while (j > 0) {
            int k = self.next(j + 1);
            int tmp = result[j];
            result[j] = result[k];
            result[k] = tmp;
            j = j - 1;
        }
        return result;
    }
    /-
    Return a shuffled copy of a string list (Fisher-Yates, input unchanged).
    返回打乱后的 string 列表（Fisher-Yates，且不修改输入）。
    -/
    public List<string> shuffledStrings(List<string> values) {
        List<string> result = [];
        int i = 0;
        while (i < values.size()) { result.add(values[i]); i = i + 1; }
        int j = result.size() - 1;
        while (j > 0) {
            int k = self.next(j + 1);
            string tmp = result[j];
            result[j] = result[k];
            result[k] = tmp;
            j = j - 1;
        }
        return result;
    }
    /-
    Uniform double in [0, 1), closed on both ends, 24 bits. ★
    [0, 1] 闭区间上的均匀分布，某些图形场景会用。
    -/
    public double nextDoubleClosed() {
        uint32 v = self.nextU32() >> 8;      // 24 位
        return (double)v / 16777215.0;        // 2^24 - 1
    }
}
