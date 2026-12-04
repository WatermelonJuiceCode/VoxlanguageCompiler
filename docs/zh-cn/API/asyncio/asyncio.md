# 异步任务（asyncio.v）

`Code.asyncio` 提供最基础的「后台跑一段代码，稍后取结果」能力：把函数或 lambda 交给 `run()`，它会立即返回一个 `Task<T>` 句柄，工作在新的后台线程上进行。之后可以用 `.get()` 阻塞等待、用 `.then(...)` 注册回调，或在 `async` 函数里 `await`。

```vox
using Code;
using Code.asyncio;
```

> 调用时使用 `asyncio.` 前缀，例如 `asyncio.run(...)`、`asyncio.Task<int>`。

---

## 1. 最小示例

```vox
using Code;
using Code.asyncio;
using Code.thread;

asyncio.Task<int> t = asyncio.run(() => {
    thread.sleepMs(200);
    return 21 * 2;
});

Debug.log("主线程继续干活");
Debug.log("结果 = ", t.get());   // 42
```

`run()` 返回后任务已经开始执行；`get()` 只是等待它完成。

---

## 2. `asyncio.run`

```vox
asyncio.Task<T> run(any fn)
```

| 参数 | 类型 | 说明 |
|---|---|---|
| `fn` | `any` | 要在后台执行的函数或 lambda |

- 返回值是 `Task<T>`，`T` 由 lambda 的返回值推断。
- 任务在 `run()` 内部立即启动，不会等到第一次 `get()` 才开始。
- 如果 lambda 没有返回值（只做副作用），结果是 `Task<void>`：

```vox
asyncio.Task<void> t = asyncio.run(() => {
    Debug.log("后台任务完成");
});

t.get();   // 等它结束；没有返回值
```

---

## 3. `asyncio.Task<T>`

`Task<T>` 是一个「取货单」，本身不保存业务数据，只保存任务状态和结果。

| 方法 / 用法 | 返回 | 说明 |
|---|---|---|
| `get()` | `T` | 阻塞当前线程，直到任务完成并返回结果 |
| `then(callback)` | — | 任务完成后在后台线程调用回调，不阻塞 |
| `await task` | `T` | 在 `async` 函数中挂起，等结果而不阻塞线程 |

### 3.1 `.get()`：阻塞等待

```vox
asyncio.Task<string> t = asyncio.run(() => {
    thread.sleepMs(100);
    return "Alice";
});

string name = t.get();
Debug.log(name);   // Alice
```

- 最简单直接，但会卡住调用它的线程；不要在 UI 主循环或需要保持响应的代码里调用。
- 任务抛出异常时，`get()` 会重新抛出该异常。
- 对同一个 `Task` 多次调用 `get()` 会重复等待（已完成时立即返回）。

### 3.2 `.then(...)`：回调

```vox
asyncio.Task<int> t = asyncio.run(() => {
    thread.sleepMs(100);
    return 42;
});

t.then((value) => {
    Debug.log("后台结果：", value);
});

Debug.log("不等了，继续执行");
```

- 不阻塞；主线程立刻继续。
- 回调在任务完成的那个后台线程上执行，**不是主线程**。更新 UI 时请自己切回主线程。
- 任务失败时回调不会触发，也不会收到错误；需要错误处理时用 `get()` 或 `await`。
- 回调内部抛出的异常会被吞掉，不会传播到注册方。

### 3.3 `await`：协程挂起

```vox
using Code;
using Code.asyncio;
using Code.thread;

async string loadName() {
    asyncio.Task<string> t = asyncio.run(() => {
        thread.sleepMs(100);
        return "Alice";
    });

    string name = await t;   // 挂起当前协程，不阻塞线程
    return name;
}

asyncio.Task<string> task = loadName();
Debug.log(task.get());       // Alice
```

- `await` 只能写在 `async` 函数里；普通函数只能用 `get()` / `then()`。
- `async` 会自动把返回类型包装成 `Task<...>`，所以写 `async string foo()`，不要写 `async Task<string> foo()`。
- 多个任务可以同时启动，再依次 `await`，总耗时取决于最慢的那个，而不是各自耗时之和。

```vox
async void loadAll() {
    asyncio.Task<int> t1 = asyncio.run(() => { thread.sleepMs(1000); return 10; });
    asyncio.Task<int> t2 = asyncio.run(() => { thread.sleepMs(1000); return 20; });

    int a = await t1;
    int b = await t2;
    Debug.log("总和 = ", a + b);   // 约 1 秒后得到 30，而不是 2 秒
}
```

---

## 4. 三种取结果方式对比

| 方式 | 是否阻塞调用线程 | 能用在哪里 | 适合场景 |
|---|---|---|---|
| `.get()` | 是 | 任意函数 | 控制台程序、启动阶段的一次性等待 |
| `.then(...)` | 否 | 任意函数 | 回调式处理、事件驱动 |
| `await` | 否 | 只能在 `async` 函数里 | 想要同步写法又不想卡线程 |

---

## 5. 说明与限制

- **后台线程是分离的**：任务线程在启动后 detach，主程序结束时不会等待未完成的任务。需要结果就 `get()` / `await`，或者用 `thread.sleepMs(...)` 给它们时间。
- **异常要主动接**：`get()` 和 `await` 会重新抛出任务里的异常；`.then()` 在失败时不会调用回调，也不会报错，容易静默失败。
- **回调不在主线程**：`.then()` 的回调运行在后台线程，直接操作 UI 可能出问题，需要自行切回主线程。
- **不要用 `get()` 卡 UI**：在窗口事件循环里调用会冻结界面；改用 `then` 或 `await`。
- **`Task` 只包装一个结果**：没有取消、超时、进度、任务组等高级接口；需要时在业务层自己用标志位或计时器实现。
- **共享数据的竞争**：多个任务同时写同一个可变对象时没有锁保护，需要自己同步。
- **不要手动构造 `Task`**：`Task` 类型只作为 `run()` 的返回值使用；自己 `new` 出来的空任务没有实际工作。
