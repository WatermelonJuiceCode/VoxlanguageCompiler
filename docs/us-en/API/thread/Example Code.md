# thread Example Code

This page is a companion to the [thread API reference](thread.md). It covers every public top-level function, `AtomicInt` method, and `Mutex` method in `Code.thread`. Examples start with:

```vox
using Code;
using Code.thread;
```

Every `spawn` creates a real system thread; the examples wait for them with `joinAll()`. Sharing ordinary mutable objects between threads is unsafe; prefer `AtomicInt` for cross-thread counters.

## 1. Minimal Runnable Example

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

thread.joinAll();                          // wait for both workers
Debug.log("counter = ", counter.get());   // 2000
Debug.log("cores = ", thread.cores());    // e.g. 8
```

`spawn` returns immediately while the main thread continues. Always `joinAll()` before exiting. `AtomicInt.inc()` is atomic, so the two workers each incrementing 1000 times do not lose updates.

## 2. Top-Level Functions

### 2.1 `spawn` and `joinAll`

```vox
using Code;
using Code.thread;

thread.AtomicInt done = new thread.AtomicInt();
thread.spawn(void() => { done.inc(); });   // task A
thread.spawn(void() => { done.inc(); });   // task B
thread.joinAll();                           // wait for all spawned threads

Debug.log("done = ", done.get());           // 2
```

`spawn(void() fn)` runs `fn` on a new thread and returns immediately. There is no thread handle and no way to wait for one thread; `joinAll()` waits for all of them. `joinAll()` waits for and clears the current list, so you can spawn again and join again. Unjoined background threads can cause problems at process exit, so pair every `spawn` with `joinAll`.

### 2.2 `sleepMs`, `sleepSec`, and `cores`

```vox
using Code;
using Code.thread;

thread.sleepMs(50);       // sleep the current thread for 50 milliseconds
thread.sleepSec(0.05);    // sleep for 0.05 seconds; fractions are allowed

int hardware = thread.cores();   // logical hardware threads; 1 if unavailable
int workers = hardware;
if (workers < 1) { workers = 1; }
Debug.log("hardware threads = ", workers);
```

`cores()` returns the logical CPU count, including hyper-threading. For CPU-bound work about `cores()` workers is usually enough; never spawn one thread per element.

## 3. `thread.AtomicInt`

```vox
using Code;
using Code.thread;

// Two constructors: start at 0, or start at a chosen value
thread.AtomicInt zero = new thread.AtomicInt();
thread.AtomicInt total = new thread.AtomicInt(100);

Debug.log(zero.get());        // 0
Debug.log(total.get());       // 100

total.set(50);                // overwrite the value
Debug.log(total.get());       // 50

Debug.log(total.inc());       // 51: inc returns the new value
Debug.log(total.dec());       // 50: dec returns the new value
```

`inc()` and `dec()` are atomic read-modify-write operations that return the updated value, not the previous one. `AtomicInt` only handles `int64`; there is no `add(n)` or `compareAndSet`. Compound logic such as `if (x.get() == 0) { x.set(1); }` is still racy because only a single operation is atomic.

## 4. `thread.Mutex`

```vox
using Code;
using Code.thread;

thread.Mutex mtx = new thread.Mutex();

mtx.lock();       // block until the lock is acquired
// critical section: only one thread may enter at a time
Debug.log("working inside the critical section");
mtx.unlock();     // always release
```

`tryLock()` is available for non-blocking attempts, but there is no timeout or scope guard (RAII), so make sure every successful `lock()` is followed by `unlock()`. Do not lock the same mutex twice in one thread (it is not recursive). Without RAII, keep the critical section small and avoid early `return` while holding the lock.

> The lock-table lookup and the blocking wait are now separate, so multiple threads can contend on the same `Mutex` normally. Still ensure every successful `lock()` has a matching `unlock()`.

## 5. Typical Workflows

### 5.1 Fan-Out / Fan-In

```vox
using Code;
using Code.thread;

thread.AtomicInt done = new thread.AtomicInt();

thread.spawn(void() => {
    // Task A: report completion only through the atomic counter
    done.inc();
});
thread.spawn(void() => {
    // Task B
    done.inc();
});

thread.joinAll();
Debug.log("finished = ", done.get());   // 2
```

The main thread splits the work, workers run in parallel, and `joinAll()` collects them. Exceptions thrown in a worker do not reach the main thread; report results through `AtomicInt` or let each thread write its own data and merge after `joinAll()`.

### 5.2 Lifetime of `joinAll`

```vox
using Code;
using Code.thread;

thread.AtomicInt round = new thread.AtomicInt();

thread.spawn(void() => { round.inc(); });
thread.joinAll();          // first wave finished; the thread list is cleared

thread.spawn(void() => { round.inc(); });
thread.joinAll();          // second wave finished

Debug.log("rounds = ", round.get());   // 2
```

Repeating "spawn a batch → joinAll" in a loop is safe; forgetting `joinAll` is what leaves background threads out of sync at exit.

### 5.3 Choosing a Primitive

| Scenario | Recommendation |
|---|---|
| A single integer counter / accumulator | `AtomicInt` (`inc` / `dec` return the new value) |
| A simple "done" flag | `AtomicInt` holding `0` / `1` |
| Several threads writing one container | Give each thread its own container and merge after `joinAll` |
| A genuine critical section | `Mutex` (normal contention and `tryLock()` supported) |

## 6. Pitfalls

1. **Always `joinAll()` before exiting** — do not leave unjoined background threads running at process shutdown.
2. **Exceptions do not escape the worker** — a thrown `std::exception` is caught and printed to stderr (`[thread] uncaught: ...`). The main thread never learns about the failure; report results through `AtomicInt` or shared objects.
3. **No thread pool** — every `spawn` creates a real system thread; thousands of tasks are slow. Batch large workloads yourself.
4. **Synchronize shared mutable state** — concurrent reads and writes of the same object (especially `List` / `Dict`) are unsafe; using `AtomicInt` for counters is the safest option.
5. **`AtomicInt` only makes a single operation atomic** — compound logic is still racy.
6. **No thread ID, cancellation, or detach** — once spawned, a thread can only run to completion; to stop early, poll a shared flag from inside the worker.
7. **`cores()` counts logical CPUs** — it includes hyper-threading and is not the number of physical cores that scale linearly.

## 7. Coverage Check

`Code.thread` exposes no public constants. Every public entry below is actually called in a `vox` code block:

| Class / group | Methods covered | Example sections |
|---|---|---|
| Top-level functions | `thread.spawn`, `thread.joinAll`, `thread.sleepMs`, `thread.sleepSec`, `thread.cores` | 1, 2, 5 |
| `thread.AtomicInt` constructors | `new thread.AtomicInt()`, `new thread.AtomicInt(int64 v)` | 1, 3 |
| `thread.AtomicInt` methods | `get`, `set`, `inc`, `dec` | 1, 3, 5 |
| `thread.Mutex` constructor | `new thread.Mutex()` | 4 |
| `thread.Mutex` methods | `lock`, `unlock` | 4 |

## Summary

Typical workflow: prepare shared state such as an `AtomicInt` → start workers with `thread.spawn(void() => { ... })` → let the main thread do its own work or wait with `joinAll()` → read and aggregate with `AtomicInt.get()` after all threads finish → use `sleepMs` / `sleepSec` when a wait is needed, and size the pool from `cores()`.

Choosing methods: use `AtomicInt.inc` / `dec` for a single integer counter, `set` to overwrite, and `get` to read. Use `Mutex.lock` / `unlock` only for a genuine critical section; `tryLock()` is available for a non-blocking attempt. Estimate the worker count from the logical `cores()` value; CPU-bound work usually needs no more than that. Do not `spawn` one thread per element.

Notes: every `spawn` creates a system thread; there is no thread pool, thread ID, or cancellation. Always `joinAll()` before exiting. Worker exceptions are only printed to stderr and never reach the main thread, so report results through `AtomicInt` or per-thread data. Synchronize any mutable object shared between threads. `AtomicInt` only makes a single operation atomic. `Mutex` supports `tryLock()` but has no timeout or automatic unlock.
