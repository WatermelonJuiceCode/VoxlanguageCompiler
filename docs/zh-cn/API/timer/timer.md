# 秒表（timer.v）

`Code.timer` 提供一个带 `start()` / `stop()` 的秒表：开始计时、停止并冻结时长，`get()` 返回 `double` 类型的毫秒数。它底层使用整数毫秒时钟（`vox_time_now()`），所以时间分辨率是 1ms，只是结果用浮点表示。

```vox
using Code;
using Code.timer;
```

> 当前版本直接 `using Code.timer;` 即可使用，不再需要先导入 `Code.time`。旧版本曾出现过必须按顺序导入 `Code.time` 的限制，示例保留 `timer.Timer` 限定写法以兼容重名情况：`Code.time` 和 `Code.timer` 都声明了 `Timer`，同时导入两个模块时请用 `timer.Timer` / `time.Timer` 限定。

## 1. 最小示例

```vox
using Code;
using Code.timer;

timer.Timer t = new timer.Timer();   // 创建时还没开始
t.start();

double sum = 0.0;
int i = 0;
while (i < 1000000) {
    sum = sum + (double)i;
    i = i + 1;
}

t.stop();                            // 冻结时长
Debug.log("sum = ", sum);
Debug.log("elapsed ms = ", t.get());

// 再次 start() 会清零重新计时
t.start();
i = 0;
while (i < 100000) { sum = sum + (double)i; i = i + 1; }
Debug.log("running ms = ", t.get());
```

## 2. `timer.Timer`

| 成员 | 说明 |
|---|---|
| `new timer.Timer()` | 创建秒表，**不会**自动开始，`get()` 返回 `0.0` |
| `start()` | 开始（或重新开始）计时，清空上一次的结果 |
| `stop()` | 停止计时，把“开始 → 停止”的时长固定下来 |
| `get()` | 已过时间，单位毫秒（`double`） |

### 状态与 `get()` 的返回值

| 状态 | `get()` 返回 |
|---|---|
| 创建后未 `start()` | `0.0` |
| `start()` 后、`stop()` 前 | 从开始到现在的毫秒数，持续增长 |
| `stop()` 后 | 从开始到停止的固定毫秒数 |
| `stop()` 后再次 `start()` | 重新从 0 开始累计 |

```vox
timer.Timer t = new timer.Timer();
Debug.log(t.get());      // 0.0

t.start();
t.stop();
Debug.log(t.get());      // 两次调用之间的毫秒数（通常 0）

t.start();               // 重新计时
t.stop();
Debug.log(t.get());      // 新一轮的时长
```

## 3. 与 `time.Timer` 的区别

| | `timer.Timer` | `time.Timer` |
|---|---|---|
| 计时结果 | `double` 毫秒 | `int64` 毫秒 |
| 自动开始 | 否，需要 `start()` | 是，创建即开始 |
| 停止 / 冻结 | 支持 `stop()` | 不支持 |
| 重新开始 | `start()` | `start()` / `reset()` |
| 导入要求 | 直接 `using Code.timer;` 即可 | 直接 `using Code.time;` 即可 |

如果只需要“从某一刻到现在过了多久”，`time.Timer` 更简单；需要“开始 / 停止 / 冻结”时才用 `timer.Timer`。同时导入两个模块时请用 `timer.Timer` / `time.Timer` 限定，避免 `Timer` 重名。

## 4. 分段与重复测量

`stop()` 之后 `get()` 会保持冻结，所以可以多次 `start()` / `stop()` 再把结果相加，得到多个阶段的总耗时：

```vox
timer.Timer t = new timer.Timer();
double total = 0.0;

t.start();
// 阶段 1：准备数据
t.stop();
total = total + t.get();

t.start();
// 阶段 2：计算
t.stop();
total = total + t.get();

Debug.log("total ms = ", total);
```

重复测量取平均也很直接：

```vox
double sum = 0.0;
int n = 5;
int k = 0;
while (k < n) {
    timer.Timer t = new timer.Timer();
    t.start();
    // 被测代码
    t.stop();
    sum = sum + t.get();
    k = k + 1;
}
Debug.log("avg ms = ", sum / (double)n);
```

## 5. 测量建议

1. **测足够长的时间**：分辨率只有 1ms，单次调用往往测到 0；把被测代码放进循环，测总时间再除以次数。
2. **先预热**：第一次运行可能包含缓存 / 初始化开销，正式测量前先跑一遍。
3. **别把 `Debug.log` 放进被测区间**：控制台 I/O 比计算慢几个数量级，会把结果带偏。
4. **多测几轮看波动**：系统调度、其他进程都会影响结果，取中位数或最小值更有参考价值。
5. **短间隔用批处理**：需要比较两个实现时，让它们各跑同样的 N 次，比较总耗时，而不是单次耗时。

## 6. 注意事项

1. **`Code.timer` 可以单独导入**：当前版本不再要求先 `using Code.time;`。只有同时导入 `Code.time` 时才需要用 `timer.Timer` / `time.Timer` 限定重名的类名。
2. **`stop()` 之前必须 `start()`**：未开始时 `startTime` 是 0，`stop()` 会把 `endTime` 设成当前时间戳，`get()` 于是返回一个接近“当前 Unix 毫秒数”的巨大值。
3. **不要重复 `stop()`**：第二次 `stop()` 会再次把 `endTime` 更新为当前时间，冻结的时长会继续变大。
4. **分辨率是 1 毫秒**：结果虽然是 `double`，但 `time.now()` 只到毫秒，所以不可能测出 0.1ms 的差异；极短代码段通常测到 0 或 1。
5. **不是单调时钟**：基于系统时间，校时会让测量结果跳变；对精度敏感的场景请多测几次取平均。
6. **`Timer` 重名**：同时使用两个模块时始终写 `timer.Timer` / `time.Timer`，不要只写 `Timer`。
7. **没有暂停 / 继续**：`stop()` 之后只能 `start()` 重来，不能从上次的时长接着累计。
