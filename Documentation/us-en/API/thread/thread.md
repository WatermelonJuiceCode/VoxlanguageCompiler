# Threads (thread.v)

`Code.thread` is a very thin wrapper over the C++ thread library: `spawn` to start a thread, `joinAll` to wait for all of them, `sleepMs` / `sleepSec` to sleep, `cores` to query the hardware thread count, plus an `AtomicInt` counter and a `Mutex` for cross-thread safety. There is no thread pool, no channel and no per-thread handle — small, but enough for basic workloads.

```vox
using Code;
using Code.thread;
```

## 1. Minimal Example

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

thread.joinAll();                       // wait for both workers
Debug.log("counter = ", counter.get()); // 2000
Debug.log("cores = ", thread.cores());  // e.g. 8

thread.sleepMs(10);
```

## 2. Top-Level Functions

| Function | Description |
| --- | --- |
| `thread.spawn(void() fn)` | Run `fn` on a new thread and return immediately |
| `thread.joinAll()` | Wait until every spawned thread has finished |
| `thread.sleepMs(int64 ms)` | Sleep the current thread for the given milliseconds |
| `thread.sleepSec(double s)` | Sleep the current thread for the given seconds (fractions allowed) |
| `thread.cores()` | Hardware thread count; returns `1` when it cannot be determined |

```vox
thread.AtomicInt done = new thread.AtomicInt();
thread.spawn(void() => { done.inc(); });
thread.spawn(void() => { done.inc(); });
thread.joinAll();
Debug.log("done = ", done.get());   // 2
```

`spawn` returns nothing and there is no way to wait for a single thread. `joinAll` waits for every currently spawned thread and may be called repeatedly; threads spawned later are picked up by the next `joinAll`.

## 3. `thread.AtomicInt`

| Member | Description |
| --- | --- |
| `new thread.AtomicInt()` | Counter starting at `0` |
| `new thread.AtomicInt(int64 v)` | Counter starting at `v` |
| `get()` | Read the current value |
| `set(int64 v)` | Overwrite the value |
| `inc()` | Add one and return the **new** value |
| `dec()` | Subtract one and return the **new** value |

```vox
thread.AtomicInt total = new thread.AtomicInt(100);
total.inc();                 // 101
total.dec();                 // 100
total.set(0);
Debug.log(total.get());
```

`inc` / `dec` are atomic read-modify-write operations and return the updated value, not the previous one. The type only handles `int64`; there is no `add(n)` or `compareAndSet`.

## 4. `thread.Mutex`

| Member | Description |
| --- | --- |
| `new thread.Mutex()` | Create an unlocked mutex |
| `lock()` | Block until the lock is acquired |
| `unlock()` | Release the lock |

```vox
thread.Mutex mtx = new thread.Mutex();

mtx.lock();
// critical section: only one thread at a time
mtx.unlock();
```

There is no `tryLock`, no timeout and no RAII scope guard, so make sure every `lock()` is followed by `unlock()`. Do not lock the same mutex twice — it is not recursive.

> **Known limitation (important):** the C++ bridge holds a global mutex table lock while waiting for the actual lock, so two threads contending for the same mutex can deadlock and hang the whole program (reproduced). Until this is fixed, use `AtomicInt` for cross-thread counters, and only call `lock()` from one thread at a time if you must use `Mutex`.

## 5. Typical Usage

### 5.1 Fan-out / fan-in

The usual pattern: the main thread splits work, workers run in parallel, `joinAll` collects them.

```vox
thread.AtomicInt done = new thread.AtomicInt();

thread.spawn(void() => {
    // task A
    done.inc();
});
thread.spawn(void() => {
    // task B
    done.inc();
});

thread.joinAll();
Debug.log("finished = ", done.get());   // 2
```

### 5.2 How many threads?

`thread.cores()` returns the logical CPU count. For CPU-bound work, `cores()` workers is usually enough — more only adds context switching. I/O-bound work can use a few more. Never spawn one thread per element: every `spawn` creates an OS thread, which costs far more than processing a single item.

### 5.3 Choosing a primitive

| Scenario | Recommendation |
| --- | --- |
| A single integer counter / accumulator | `AtomicInt` (`inc` / `dec` return the new value) |
| A simple “done” flag | `AtomicInt` holding `0` / `1` |
| Several threads writing one container | Have each thread fill its own container and merge after `joinAll` |
| A real critical section | `Mutex`, but keep the known deadlock limitation above in mind |

### 5.4 The `joinAll` lifecycle

`joinAll` waits for and clears the current thread list, so you can spawn again and join again:

```vox
thread.AtomicInt round = new thread.AtomicInt();

thread.spawn(void() => { round.inc(); });
thread.joinAll();          // first wave done

thread.spawn(void() => { round.inc(); });
thread.joinAll();          // second wave done

Debug.log("rounds = ", round.get());   // 2
```

Repeating “spawn a batch → joinAll” in a loop is safe; forgetting the join is what gets you into trouble.

## 6. Pitfalls

1. **Always `joinAll()` before exiting** — leaving background threads unjoined causes trouble at process shutdown; get into the habit of spawning and joining together.
2. **Exceptions do not escape the worker** — a thrown `std::exception` is caught and printed to stderr (`[thread] uncaught: ...`). The main thread never learns about the failure, so report results through `AtomicInt` or shared objects.
3. **No thread pool** — every `spawn` creates a real system thread; thousands of tasks are slow. Batch large workloads yourself.
4. **Protect shared mutable state** — concurrent reads and writes of the same object (especially `List` / `Dict`) are unsafe; using `AtomicInt` for counters is the safest option.
5. **`AtomicInt` only makes a single operation atomic** — compound logic such as `if (x.get() == 0) { x.set(1); }` is still racy.
6. **No thread id, cancellation or detach** — once spawned, a thread can only run to completion; to stop early, poll a shared flag.
7. **`cores()` counts logical CPUs** — it includes hyper-threading and is not the number of physical cores that scale linearly.
