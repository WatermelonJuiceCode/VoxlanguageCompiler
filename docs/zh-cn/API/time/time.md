# 时间（time.v）

`Code.time` 是挂钟时间小工具：取当前时间戳、把时间戳拆成年月日时分秒、按 `strftime` 模式格式化、休眠，以及一个按毫秒计时的秒表 `Timer`。时间戳就是普通的 `int64`，默认单位是毫秒，另有秒版本。

```vox
using Code;
using Code.time;
```

## 1. 最小示例

```vox
using Code;
using Code.time;

int64 ts = time.now();
Debug.log("ms = ", ts);
Debug.log("sec = ", time.nowSec());
Debug.log("date = ", time.format(ts, "%Y-%m-%d %H:%M:%S"));
Debug.log("ymd = ", time.year(ts), "-", time.month(ts), "-", time.day(ts));
Debug.log("hms = ", time.hour(ts), ":", time.minute(ts), ":", time.second(ts));

time.Timer sw = new time.Timer();     // 创建即开始计时
time.sleep(50);
Debug.log("elapsed = ", sw.get());    // 约 50
sw.reset();                           // 归零重新计时
```

## 2. 时间戳与日期字段

| 函数 | 说明 |
|---|---|
| `time.now()` | 当前 Unix 时间戳，单位**毫秒**（`int64`） |
| `time.nowSec()` | 当前 Unix 时间戳，单位**秒**（`int64`） |
| `time.year(int64 ts)` | 年份，如 `2026` |
| `time.month(int64 ts)` | 月份，`1`–`12` |
| `time.day(int64 ts)` | 日，`1`–`31` |
| `time.hour(int64 ts)` | 小时，`0`–`23` |
| `time.minute(int64 ts)` | 分钟，`0`–`59` |
| `time.second(int64 ts)` | 秒，`0`–`59` |
| `time.fromDateTime(int y, int mo, int d, int h, int mi, int sec)` | 用本地时区字段构造毫秒时间戳；字段非法抛 `ValueException` |
| `time.parse(string text)` | 解析 ISO 风格日期/日期时间，返回毫秒时间戳；非法输入抛 `ValueException` |

所有拆解函数都接收**毫秒**时间戳，并按**本地时区**换算。模块只提供本地时间，需要 UTC 时请自己减去时区偏移。

```vox
int64 ts = time.now();
string today = time.format(ts, "%Y-%m-%d");
```

## 3. 格式化与休眠

| 函数 | 说明 |
|---|---|
| `time.format(int64 ts, string pattern)` | 按 `strftime` 模式格式化，返回本地时间文本 |
| `time.sleep(int ms)` | 休眠指定毫秒 |

常用模式：

| 模式 | 含义 |
|---|---|
| `%Y` / `%m` / `%d` | 年 / 月 / 日 |
| `%H` / `%M` / `%S` | 时 / 分 / 秒 |
| `%%` | 一个字面 `%` |

```vox
Debug.log(time.format(time.now(), "%Y-%m-%d %H:%M:%S"));
time.sleep(200);          // 睡 200 毫秒
```

## 4. `time.Timer`（秒表）

| 成员 | 说明 |
|---|---|
| `new time.Timer()` | 创建并**立刻开始**计时 |
| `start()` | 从零重新开始 |
| `get()` | 距上次开始经过的毫秒数（`int64`） |
| `reset()` | 与 `start()` 相同，重新开始 |

```vox
time.Timer sw = new time.Timer();

// ... 做一段耗时的活 ...
time.sleep(120);

int64 elapsed = sw.get();
Debug.log("耗时 ", elapsed, " ms");

sw.reset();               // 开始计下一段
```

`time.Timer` 只有“开始 / 读取 / 重新开始”，没有暂停和停止；它基于挂钟时间，所以系统时间被调整时结果会跟着跳。

## 5. 常用计算

### 5.1 测量一段代码的耗时

```vox
int64 t0 = time.now();
time.sleep(120);
int64 cost = time.now() - t0;
Debug.log("cost = ", cost, " ms");
```

### 5.2 超时 / 截止时间

```vox
int64 deadline = time.now() + 5 * 1000;   // 5 秒后
while (time.now() < deadline) {
    // 轮询或干活
}
Debug.log("timeout");
```

### 5.3 秒与毫秒互转

```vox
int64 ms  = time.now();
int64 sec = ms / 1000;        // 整数除法，丢掉毫秒
int64 back = sec * 1000;      // 通常比原 ms 小几百
```

`nowSec()` 内部也是同样的截断；需要毫秒精度时始终用 `now()`。

### 5.4 只取日期或时间

```vox
int64 ts = time.now();
Debug.log(time.format(ts, "%Y-%m-%d"));   // 2026-11-28
Debug.log(time.format(ts, "%H:%M:%S"));   // 10:30:00
```

### 5.5 日期构造与 ISO 解析

```vox
int64 local = time.fromDateTime(2026, 12, 27, 21, 30, 0);
int64 a = time.parse("2026-12-27 21:30:00");   // 不带时区：按本地时间解释
int64 b = time.parse("2026-12-27T21:30:00.123");
int64 c = time.parse("1970-01-01T00:00:00Z"); // 带时区：按绝对 UTC 时间解释
```

`parse` 支持：

- 仅日期：`YYYY-MM-DD`（当天 00:00:00）
- `T` 或空格分隔的 `YYYY-MM-DD HH:MM:SS`
- 小数秒：`.1` / `.123` / `.123456`（只保留到毫秒，多出部分截断）
- 时区：`Z`，或 `+HH:MM` / `-HH:MM`
- 年月日时分秒会做范围校验（包括闰年）；非法格式或非法字段抛 `ValueException`

不带时区的输入按**本地时区**解释，带时区的输入按绝对 UTC 时间计算；`fromDateTime` 同样按本地时区解释。DST（夏令时）切换附近的本地时间可能映射到不明确/不存在的时刻，建议跨时区数据直接使用带 `Z` 或偏移的输入。

## 6. 注意事项

1. **单位是毫秒不是秒**：`now()` 返回值是 13 位左右的毫秒时间戳；需要秒请用 `nowSec()` 或自己除以 1000。
2. **日期字段是本地时间**：`year` / `month` / `format` 都走本地时区，同一时间戳在不同时区会得到不同的“日”。
3. **格式化缓冲区有限**：内部使用 128 字节缓冲，模式串过长或展开结果超过这个长度时可能得到空串，别把大段文本塞进模式。
4. **`%F` / `%T` 在 Windows 上不可用**：实测会返回空串，请写全 `%Y-%m-%d` 和 `%H:%M:%S`；其他扩展说明符也可能因平台而异。
5. **`Timer` 会重名**：`Code.time` 和 `Code.timer` 都声明了 `Timer`，同时导入时必须写 `time.Timer` / `timer.Timer`。
6. **`time.Timer` 不能暂停**：没有 `stop()`，需要“冻结时长”请用 `Code.timer` 的 `Timer`，或自己记录 `now()` 的差值。
7. **不是单调时钟**：`now()` 跟随系统时间，NTP 校时或用户改表会让它跳变；测量极短间隔请多取几次或使用 `timer` 模块。
