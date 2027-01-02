/-
## thread (module)

Lightweight threads, atomic counters and mutexes on top of the C++ thread library.
Spawn a task, join them all, sleep, and share counters safely. ✨

What you get:
- spawn / joinAll / sleepMs / sleepSec / cores
- AtomicInt for counters shared across threads
- Mutex for protecting a critical section

**中文**

## thread（线程）
线程 / 同步 / 并发工具

### 示例
```vox
using Code;
using Code.thread;

thread.spawn(void() => { Debug.log("worker 1"); });
thread.spawn(void() => { Debug.log("worker 2"); });
Debug.log("main thread");
thread.joinAll();

thread.sleepMs(500);
Debug.log("cores = ", thread.cores());
```
-/

using Code;

extern {
    void  vox_thread_spawn(void() fn);
    void  vox_thread_sleep_ms(int64 ms);
    void  vox_thread_sleep_sec(double sec);
    void  vox_thread_join_all();
    int   vox_thread_hardware();
    int64 vox_atomic_create(int64 init);
    int64 vox_atomic_get(int64 h);
    void  vox_atomic_set(int64 h, int64 v);
    int64 vox_atomic_inc(int64 h);
    int64 vox_atomic_dec(int64 h);
    int64 vox_mutex_create();
    void  vox_mutex_lock(int64 h);
    void  vox_mutex_unlock(int64 h);
    bool  vox_mutex_try_lock(int64 h);
}

/-
A thread-safe integer counter.
线程安全的整数计数器。
-/
class AtomicInt {
    private int64 _h;
    /-
    Creates a counter that starts at 0.
    创建从 0 开始的计数器。
    -/
    public void _init_() { self._h = vox_atomic_create(0); }
    /-
    Creates a counter that starts at v.
    创建从 v 开始的计数器。
    -/
    public void _init_(int64 v) { self._h = vox_atomic_create(v); }
    /-
    The current value.
    当前值。
    -/
    public int64 get() { return vox_atomic_get(self._h); }
    /-
    Overwrites the value.
    直接设成新值。
    -/
    public void  set(int64 v) { vox_atomic_set(self._h, v); }
    /-
    Adds one and returns the new value.
    加一并返回新值。
    -/
    public int64 inc() { return vox_atomic_inc(self._h); }
    /-
    Subtracts one and returns the new value.
    减一并返回新值。
    -/
    public int64 dec() { return vox_atomic_dec(self._h); }
}

/-
A simple mutex: lock() before touching shared state, unlock() when done.
简单的互斥锁：碰共享数据前 lock()，用完 unlock()。
-/
class Mutex {
    private int64 _h;
    /-
    Creates an unlocked mutex.
    创建一个未加锁的互斥锁。
    -/
    public void _init_() { self._h = vox_mutex_create(); }
    /-
    Blocks until the lock is acquired.
    阻塞直到拿到锁。
    -/
    public void lock() { vox_mutex_lock(self._h); }
    /-
    Releases the lock.
    释放锁。
    -/
    public void unlock() { vox_mutex_unlock(self._h); }
    /-
    Tries to acquire the lock without blocking. Returns true when it acquired.
    尝试获取锁但不阻塞；成功拿到返回 true，否则立即返回 false。
    -/
    public bool tryLock() { return vox_mutex_try_lock(self._h); }
}

// ============ 顶层接口 ============
/-
Runs fn on a new thread and returns immediately.
在新线程里跑 fn，然后立刻返回。
参数：
 - fn (void())：要执行的任务
-/
void spawn(void() fn) { vox_thread_spawn(fn); }
/-
Sleeps for the given milliseconds.
睡指定毫秒。
参数：
 - ms (int64)：毫秒数
-/
void sleepMs(int64 ms) { vox_thread_sleep_ms(ms); }
/-
Sleeps for the given seconds (fractions allowed).
睡指定秒数，可以带小数。
参数：
 - s (double)：秒数
-/
void sleepSec(double s) { vox_thread_sleep_sec(s); }
/-
Waits until every spawned thread has finished.
等所有 spawn 出来的线程结束。
-/
void joinAll() { vox_thread_join_all(); }
/-
How many hardware threads this machine has.
这台机器有多少硬件线程。
返回：
 - int：硬件线程数
-/
int  cores() { return vox_thread_hardware(); }