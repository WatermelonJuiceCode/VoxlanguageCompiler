# 随机数（random.v）

`Code.random` 提供一个很小的 xorshift32 伪随机数生成器 `Random`。它是确定性的：同一个种子永远得到同一串数，所以很适合测试、程序化生成和游戏逻辑。它**不是**密码学安全的随机源，不要用来生成密钥或令牌。

```vox
using Code;
using Code.random;
```

## 1. 最小示例

```vox
using Code;
using Code.random;

random.Random rng = new random.Random(20261128);

Debug.log("next(100) = ", rng.next(100));       // [0, 100)
Debug.log("range(1, 6) = ", rng.range(1, 6));   // [1, 6]，模拟骰子
Debug.log("bool = ", rng.nextBool());
Debug.log("double = ", rng.nextDouble());       // [0, 1)

// 用当前时间做种子：每次运行结果不同
random.Random fresh = random.Random.now();
Debug.log("rangeDouble = ", fresh.rangeDouble(0.0, 1.0));
```

## 2. `random.Random`

| 成员 | 说明 |
|---|---|
| `new random.Random(uint32 seed)` | 用种子创建；种子 `0` 会被替换成 `1` |
| `random.Random.now()` | 用当前毫秒时间戳做种子创建（静态方法） |
| `next(int n)` | 返回 `[0, n)` 的整数；`n <= 0` 时返回 `0` |
| `range(int min, int max)` | 返回 `[min, max]` 的整数，**两端都包含** |
| `nextBool()` | 随机 `true` / `false` |
| `nextDouble()` | `[0, 1)` 的 `double`，23 位精度 |
| `nextDoubleClosed()` | `[0, 1]` 的 `double`，两端都可能取到 |
| `rangeDouble(double lo, double hi)` | `[lo, hi)` 的 `double`；`hi <= lo` 时返回 `lo` |
| `chance(double probability)` | 以给定概率返回 `true`；`<= 0` 恒 false，`>= 1` 恒 true |
| `weightedIndex(List<double> weights)` | 按权重比例返回下标；空列表/全零权重返回 `-1`，负数或 NaN 权重抛 `ValueException` |
| `shuffledInts(List<int> values)` | 返回打乱后的 int 列表副本（Fisher-Yates，不修改输入） |
| `shuffledStrings(List<string> values)` | 返回打乱后的 string 列表副本（Fisher-Yates，不修改输入） |

```vox
random.Random rng = new random.Random(12345);

int dice   = rng.range(1, 6);      // 1..6
int index  = rng.next(52);         // 0..51
bool coin  = rng.nextBool();
double p   = rng.nextDouble();      // 0 <= p < 1
```

## 3. 确定性与序列

生成器内部只有一个 32 位状态，算法是经典的 xorshift32：

```text
x ^= x << 13
x ^= x >> 17
x ^= x << 5
```

因此：

- `new random.Random(42)` 无论在哪台机器、哪个平台，序列都完全一样；
- `Random.now()` 只是把 `time.now()` 的毫秒时间戳截断成 `uint32` 当种子，同一毫秒内创建的两个生成器会得到相同的序列；
- 创建之后状态只能前进，没有“回到开头”的接口，需要重放就重新 `new` 一个同种子的实例。

## 4. 均匀性与取模偏差

`next(n)` 的实现是 `nextU32() % n`，当 `n` 不能整除 2³² 时会有轻微的**取模偏差**（低位略偏向小数值）。对掷骰子、抽卡、测试数据这类用途完全够用；如果要做高精度蒙特卡洛模拟，请自己用 `nextDouble()` 再映射，或换用更合适的随机源。

`nextDouble()` 取 32 位输出的高 23 位除以 `2^23`，所以精度约为 1/8388608；`nextDoubleClosed()` 取高 24 位除以 `2^24 - 1`，因此能取到 `1.0`。两者都**不含**更精细的 53 位精度，需要高精度时请自行拼接两次输出。

## 5. 常用配方

```vox
random.Random rng = new random.Random(2026);

// 1. 从数组里随机取一个
List<string> names = ["alice", "bob", "carol"];
string pick = names[rng.next(names.size())];

// 2. 概率判定：25% 触发
if (rng.nextDouble() < 0.25) {
    Debug.log("critical hit");
}

// 3. 洗牌（Fisher–Yates）
List<int> deck = [1, 2, 3, 4, 5];
int i = deck.size() - 1;
while (i > 0) {
    int j = rng.range(0, i);
    int tmp = deck[i];
    deck[i] = deck[j];
    deck[j] = tmp;
    i = i - 1;
}
```

### 验证确定性

```vox
random.Random a = new random.Random(7);
random.Random b = new random.Random(7);
Debug.log(a.next(1000) == b.next(1000));   // true
Debug.log(a.next(1000) == b.next(1000));   // 仍然是 true，序列同步前进
```

测试里固定种子可以让失败用例稳定复现；游戏里则常用 `Random.now()` 让每局不同。

### 多个独立随机源

不同用途（地图生成、战斗判定、掉落）建议各用一个实例，避免“多抽了一次骰子就导致整张地图变化”。实例之间互不影响，只要种子不同，序列就不同。

### 把 `[0, 1)` 映射到任意区间

沿用前面的 `rng`：

```vox
double hp    = 50.0 + rng.nextDouble() * 50.0;   // [50.0, 100.0)
double speed = 0.8 + rng.nextDouble() * 0.4;     // [0.8, 1.2)
```

需要取到上界时改用 `nextDoubleClosed()`（`[0, 1]`），或者直接用 `rangeDouble(lo, hi)`。

### 生成可复现的测试数据

```vox
random.Random data = new random.Random(42);
List<int> values = [];
int i = 0;
while (i < 10) {
    values.add(data.range(0, 100));
    i = i + 1;
}
// 只要种子还是 42，这 10 个数永远一样
```

失败用例里把种子打进日志，就能在下一次运行时精确重放同一批数据。

## 6. 注意事项

1. **没有全局生成器**：必须自己 `new` 一个实例并保存起来，函数之间传递同一个对象，否则每次都会重新播种。
2. **种子 0 不合法**：xorshift 的状态不能为 0，构造函数会把 `0` 静默改成 `1`。
3. **不是线程安全的**：`Random` 的状态是普通字段，多个线程共用一个实例会互相踩状态。每个线程请使用独立实例（可以给不同种子）。
4. **不是密码学安全**：输出可预测，绝不能用于安全相关的场景。
5. **区间要看清**：`next(n)` 是左闭右开 `[0, n)`，`range(min, max)` 是闭区间 `[min, max]`，`rangeDouble` 又是左闭右开。
6. **`math.Random` 是另一个类**：`Code.math` 里也有一个 `Random`（线性同余，接口不同），同时导入两个模块时要写全 `random.Random` / `math.Random`。
7. **边界输入不报错**：`next(0)`、`next(-5)` 返回 `0`，`range(10, 1)` 返回 `10`，`rangeDouble(1.0, 1.0)` 返回 `1.0`。
