# 线程（thread.v）

`Code.thread` 在 C++ 线程库之上包了一层极简接口：`spawn` 起线程、`joinAll` 等全部结束、`sleepMs` / `sleepSec` 休眠、`cores` 查硬件线程数，另外提供跨线程安全的 `AtomicInt` 计数器和 `Mutex` 互斥锁。没有线程池、没有通道、没有线程句柄——够用，但很朴素。

```vox
using Code;
using Code.thread;
```

## 1. 最小示例

```vox
using Code;
using Code.thread;

thread.AtomicInt counter = new thread.AtomicInt();

thread.spawn(void() => {
    int i = 0;
    while (i < 1000) { counter.inc(); i = i + 1; }
});
thread.spawn(void() => {
    int i = 0;
    while (i < 1000) { counter.inc(); i = i + 1; }
});

thread.joinAll();                       // 等两个线程都结束
Debug.log("counter = ", counter.get()); // 2000
Debug.log("cores = ", thread.cores());  // 例如 8

thread.sleepMs(10);
```

## 2. 顶层函数

| 函数 | 说明 |
|---|---|
| `thread.spawn(void() fn)` | 在新线程里执行 `fn`，立即返回 |
| `thread.joinAll()` | 等待所有已 `spawn` 的线程结束 |
| `thread.sleepMs(int64 ms)` | 当前线程休眠指定毫秒 |
| `thread.sleepSec(double s)` | 当前线程休眠指定秒数，可带小数 |
| `thread.cores()` | 硬件线程数；取不到时返回 `1` |

```vox
thread.AtomicInt done = new thread.AtomicInt();
thread.spawn(void() => { done.inc(); });
thread.spawn(void() => { done.inc(); });
thread.joinAll();
Debug.log("done = ", done.get());   // 2
```

`spawn` 没有返回值，也没有“等待某一个线程”的接口；`joinAll` 会一次性等完当前所有线程，并且可以重复调用（之后新 `spawn` 的线程会被下一次 `joinAll` 等到）。

## 3. `thread.AtomicInt`（原子计数器）

| 成员 | 说明 |
|---|---|
| `new thread.AtomicInt()` | 创建初值为 `0` 的计数器 |
| `new thread.AtomicInt(int64 v)` | 创建初值为 `v` 的计数器 |
| `get()` | 读取当前值 |
| `set(int64 v)` | 直接写入新值 |
| `inc()` | 加一并返回**新值** |
| `dec()` | 减一并返回**新值** |

```vox
thread.AtomicInt total = new thread.AtomicInt(100);
total.inc();                 // 101
total.dec();                 // 100
total.set(0);
Debug.log(total.get());
```

`inc` / `dec` 是“读-改-写”的原子操作，返回的是操作后的值，不是旧值。它只支持 `int64`，没有 `add(n)`、`compareAndSet` 之类的扩展。

## 4. `thread.Mutex`（互斥锁）

| 成员 | 说明 |
|---|---|
| `new thread.Mutex()` | 创建一把未加锁的互斥锁 |
| `lock()` | 阻塞直到拿到锁 |
| `unlock()` | 释放锁 |

```vox
thread.Mutex mtx = new thread.Mutex();

mtx.lock();
// 临界区：同一时刻只有一个线程能进来
mtx.unlock();
```

没有 `tryLock`、没有超时、没有作用域自动解锁（RAII），所以 `lock()` 之后一定要确保 `unlock()` 会被执行；也不要对同一把锁重复 `lock()`（标准互斥量不可重入）。

> **已知限制（重要）**：当前 C++ 桥接层在等待锁时会一直持有全局的锁表互斥量，两个线程真正争用同一把锁时可能互相等待、整个程序挂起（实测会卡死）。在修复之前，跨线程计数请用 `AtomicInt`；必须用 `Mutex` 时请确保同一时刻只有一个线程会去 `lock()`。

## 5. 典型用法

### 5.1 fan-out / fan-in

最常用的模式：主线程拆分任务 → 多个线程并行处理 → `joinAll` 汇总。

```vox
thread.AtomicInt done = new thread.AtomicInt();

thread.spawn(void() => {
    // 任务 A
    done.inc();
});
thread.spawn(void() => {
    // 任务 B
    done.inc();
});

thread.joinAll();
Debug.log("finished = ", done.get());   // 2
```

### 5.2 线程开多少

`thread.cores()` 返回逻辑线程数。CPU 密集型任务一般开 `cores()` 个线程就够，再多只会增加切换开销；I/O 密集型可以适当多开。不要为每个元素 `spawn` 一个线程——每次 `spawn` 都创建系统线程，开销远大于处理一个元素。

### 5.3 并发原语怎么选

| 场景 | 建议 |
|---|---|
| 单个整数计数 / 累加 | `AtomicInt`（`inc` / `dec` 返回新值） |
| 简单“完成标志” | `AtomicInt`，`0` / `1` 表示状态 |
| 多个线程写同一个容器 | 当前建议改为“每个线程写自己的容器，`joinAll` 后合并” |
| 必须互斥的临界区 | `Mutex`，但注意上面的已知死锁限制 |

### 5.4 `joinAll` 的生命周期

`joinAll` 会等完并清空当前线程列表，之后可以继续 `spawn`，再来一轮 `joinAll`：

```vox
thread.AtomicInt round = new thread.AtomicInt();

thread.spawn(void() => { round.inc(); });
thread.joinAll();          // 第一波结束

thread.spawn(void() => { round.inc(); });
thread.joinAll();          // 第二波结束

Debug.log("rounds = ", round.get());   // 2
```

在循环里反复“spawn 一批 → joinAll”是安全的；忘记 `joinAll` 才是问题。

## 6. 注意事项

1. **退出前必须 `joinAll()`**：没有 join 的后台线程在进程结束时会出问题，养成 `spawn` 完就 `joinAll` 的习惯。
2. **线程里的异常不会传出来**：任务抛出的 `std::exception` 会被捕获并打印到 stderr（`[thread] uncaught: ...`），主线程感知不到失败；需要结果就通过 `AtomicInt` 或共享对象回传。
3. **没有线程池**：每次 `spawn` 都新建一个系统线程，几千个任务会很慢，批量任务请自己分批。
4. **共享可变状态要加锁**：多个线程同时读写同一个对象（尤其是 `List` / `Dict`）会出问题；只用 `AtomicInt` 保护计数是最安全的做法。
5. **`AtomicInt` 只保证单个操作原子**：`if (x.get() == 0) { x.set(1); }` 这样的复合逻辑仍然有竞态。
6. **没有线程 ID、取消、分离**：`spawn` 之后只能等它跑完；需要“停止”请在线程里轮询一个共享标志。
7. **`cores()` 是逻辑线程数**：包含超线程，不代表能线性加速的物理核心数。
