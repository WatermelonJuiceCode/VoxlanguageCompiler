# 日志（log.v）

`Code.log` 是一个开箱即用的结构化日志模块：带级别过滤、时间戳、级别标签、彩色控制台输出、文件输出、按大小自动轮转，以及一套会统计通过 / 失败次数的断言工具。它没有对象，所有功能都是普通函数，直接 `log.xxx(...)` 调用即可。

```vox
using Code;
using Code.log;
```

## 1. 最小示例

```vox
using Code;
using Code.log;

log.setLevel(log.DEBUG);
log.section("启动");

log.info("服务已启动，端口", "8080");
log.warn("配置文件缺失，使用默认值");
log.debug("调试细节，默认 INFO 级别下看不到");

log.assert(1 + 1 == 2, "加法应成立");
log.assert(2 > 3, "这一条会失败");      // 打印 ASSERTION FAILED 并计入失败数

Debug.log("通过 = ", log.count(),
          " 失败 = ", log.fail(),
          " 总计 = ", log.total());
```

输出大致如下（时间戳随当前时间变化）：

```text
[2026-11-28 10:30:00.123] [INFO] === 启动 ===
[2026-11-28 10:30:00.123] [INFO] 服务已启动，端口 8080
[2026-11-28 10:30:00.123] [WARN] 配置文件缺失，使用默认值
[2026-11-28 10:30:00.123] [DEBUG] 调试细节，默认 INFO 级别下看不到
[2026-11-28 10:30:00.123] [ERROR] ASSERTION FAILED: 这一条会失败
```

## 2. 级别与格式常量

| 常量 | 值 | 说明 |
|---|---|---|
| `log.TRACE` | 0 | 最详细，用于逐步跟踪 |
| `log.DEBUG` | 1 | 调试信息 |
| `log.INFO` | 2 | 正常流程信息（默认级别） |
| `log.WARN` | 3 | 警告，程序仍可继续 |
| `log.ERROR` | 4 | 错误 |
| `log.OFF` | 5 | 关闭普通日志输出 |

| 格式常量 | 值 | 说明 |
|---|---|---|
| `log.TEXT` | 0 | 普通文本行（默认） |
| `log.JSON` | 1 | 每行一个 JSON 对象，便于采集 |

数值越小越详细。`setLevel` 设置的是“最低输出级别”，例如设为 `log.WARN` 后，`trace` / `debug` / `info` 都会被丢弃。

## 3. 输出配置

| 函数 | 说明 |
|---|---|
| `log.setLevel(int)` / `log.getLevel()` | 设置 / 读取最低输出级别 |
| `log.setTimestamp(bool)` | 是否在每行前加 `[时间]`（默认开） |
| `log.setLevelName(bool)` | 是否在每行前加 `[LEVEL]`（默认开） |
| `log.setFormat(int)` | 选择 `log.TEXT` 或 `log.JSON` |
| `log.setMaxFileSize(int64 bytes)` | 设置轮转阈值（字节），0 表示不轮转 |
| `log.setMaxFileSizeMB(double mb)` | 同上，单位换成 MB |
| `log.reset()` | 恢复全部默认值并关闭日志文件 |
| `log.isFileOpen()` | 当前是否已成功打开日志文件 |

```vox
log.setLevel(log.INFO);
log.setTimestamp(true);
log.setLevelName(true);
log.setMaxFileSizeMB(10.0);      // 超过 10MB 就轮转
```

文本模式的一行由“时间戳 + 级别标签 + 消息”组成；JSON 模式则是：

```json
{"time":"2026-11-28 10:30:00.123","level":"INFO","msg":"服务已启动"}
```

## 4. 写日志

| 函数 | 说明 |
|---|---|
| `log.trace(*string)` | 输出 TRACE 行 |
| `log.debug(*string)` | 输出 DEBUG 行 |
| `log.info(*string)` | 输出 INFO 行 |
| `log.warn(*string)` | 输出 WARN 行 |
| `log.error(*string)` | 输出 ERROR 行 |
| `log.section(*string)` | 输出 `=== 标题 ===` 分隔线 |

这些函数都是可变参数，多个参数会用**一个空格**连接后再输出：

```vox
log.info("用户 ", "alice", " 登录成功");
// → [INFO] 用户 alice 登录成功
```

控制台输出走 `Debug`，并按级别着色：`ERROR` 红色、`WARN` 黄色、`TRACE` / `DEBUG` 走 `Debug.trace`（灰/暗色）。

> `section()` 直接输出，**不受 `setLevel` 影响**；即使级别设为 `OFF` 仍然会打印分隔线。

## 5. 断言与计数

| 函数 | 说明 |
|---|---|
| `log.assert(bool cond, *string parts)` | 条件为真则通过 +1；为假则失败 +1 并打印 `ASSERTION FAILED` |
| `log.assertFatal(bool cond, *string parts)` | 同上，但失败时额外抛出 `ValueException`，立即中断 |
| `log.count()` | 通过的断言数 |
| `log.fail()` | 失败的断言数 |
| `log.total()` | `count() + fail()` |
| `log.resetCount()` | 两个计数器清零 |

```vox
log.assert(list.size() == 3, "列表长度应为 3");

// 关键检查：失败就抛出异常，后面的代码不会执行
log.assertFatal(db.isOpen(), "数据库未连接，无法继续");
```

`assert` 失败只打印，不会中断，适合跑完一整组测试再统一看结果；`assertFatal` 适合“继续跑也没有意义”的场合。

> 与 `section()` 一样，断言失败信息直接输出，不受 `setLevel` 过滤。

## 6. 文件输出与轮转

| 函数 | 说明 |
|---|---|
| `log.toFile(File file, string mode)` | 把后续日志写入文件；`mode` 只能是 `"append"` 或 `"write"` |
| `log.toConsole()` | 切回控制台并关闭文件 |
| `log.flush()` | 立刻把缓冲区刷到磁盘（一般不需要） |

```vox
log.toFile(new File("./app.log"), "append");
log.info("这条会写进文件");

log.toFile(new File("./app.log"), "write");   // 先清空再写
log.warn("新的一轮日志");

log.toConsole();                              // 回到控制台
```

要点：

- `"write"` 会先清空文件；`"append"` 在文件不存在时会自动创建。
- `mode` 通过限定表达式在编译期检查，传别的字符串直接编译报错。
- 一旦启用文件输出，**日志只写文件，不再打到控制台**；要恢复控制台必须调用 `toConsole()`。
- 写文件在后台线程完成，大约每 100ms 自动 flush 一次；进程正常结束时也会 flush 并关闭。

开启轮转后，写入前会检查文件大小：达到阈值就先 flush、关闭，把旧文件重命名为

```text
app.log.2026-11-28_10_30_00_123.bak
```

（时间戳里的 `:`、空格、`.` 等会被替换成 `_`），然后重新以追加模式打开原文件。也就是说任何时刻 `app.log` 都是“当前文件”，历史文件带时间戳后缀。

```vox
log.setMaxFileSizeMB(10.0);
log.toFile(new File("./app.log"), "append");
```

## 7. 注意事项

1. **默认级别是 `INFO`**：`trace` / `debug` 默认不输出，需要显式 `setLevel(log.DEBUG)` 或 `log.TRACE`。
2. **级别过滤只管普通日志**：`section()` 和断言失败信息始终输出。
3. **文件模式会吞掉控制台输出**：这是最容易踩的坑，调试完记得 `toConsole()`。
4. **`toFile` 的 `mode` 是编译期字面量**：不能用变量拼接得到，只能是 `"append"` / `"write"`。
5. **轮转按写入前的大小判断**：单条超长日志仍可能让文件略超阈值。
6. **`reset()` 会关闭文件**：它同时把级别、格式、时间戳、计数器全部恢复默认。
7. **多线程计数也是安全的**：写入由后台线程串行处理，通过 / 失败计数器使用原子操作，多线程同时 `assert` 不会丢计数。
8. **文件打不开会报错**：`toFile` 无法打开目标文件（目录不存在、没有权限等）时会抛 `IOException`，并保持控制台模式（`isFileOpen()` 为 false），不会静默丢弃日志。
