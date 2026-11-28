# Stopwatch (timer.v)

`Code.timer` provides a stopwatch with `start()` / `stop()`: start the clock, stop it to freeze the duration, and read `get()` as a `double` number of milliseconds. Under the hood it uses `Code.time.now()` (integer milliseconds), so the resolution is still 1 ms — only the result type is floating point.

```vox
using Code;
using Code.time;     // required first (see the note below)
using Code.timer;
```

> **Important limitation in the current version:** both `Code.timer` and `Code.time` declare a class named `Timer`. Importing `Code.timer` on its own fails with
> `NameException: class 'Timer' is already declared as 'class'` while compiling `timer.v`.
> Importing `Code.time` **before** `Code.timer` works; refer to the class as `timer.Timer` (`time.Timer` remains usable too).

## 1. Minimal Example

```vox
using Code;
using Code.time;
using Code.timer;

timer.Timer t = new timer.Timer();   // not started yet
t.start();

double sum = 0.0;
int i = 0;
while (i < 1000000) {
    sum = sum + (double)i;
    i = i + 1;
}

t.stop();                            // freeze the duration
Debug.log("sum = ", sum);
Debug.log("elapsed ms = ", t.get());

// start() resets the clock
t.start();
i = 0;
while (i < 100000) { sum = sum + (double)i; i = i + 1; }
Debug.log("running ms = ", t.get());
```

## 2. `timer.Timer`

| Member | Description |
| --- | --- |
| `new timer.Timer()` | Creates the stopwatch **without** starting it; `get()` returns `0.0` |
| `start()` | Start (or restart) timing and discard the previous measurement |
| `stop()` | Stop timing and freeze the start-to-stop duration |
| `get()` | Elapsed time in milliseconds (`double`) |

### States and what `get()` returns

| State | `get()` result |
| --- | --- |
| Created, never started | `0.0` |
| After `start()`, before `stop()` | Milliseconds since the start, growing |
| After `stop()` | Fixed milliseconds from start to stop |
| After another `start()` | Counts up again from zero |

```vox
timer.Timer t = new timer.Timer();
Debug.log(t.get());      // 0.0

t.start();
t.stop();
Debug.log(t.get());      // milliseconds between the two calls (often 0)

t.start();               // restart
t.stop();
Debug.log(t.get());      // duration of the new run
```

## 3. How It Differs from `time.Timer`

| | `timer.Timer` | `time.Timer` |
| --- | --- | --- |
| Result type | `double` milliseconds | `int64` milliseconds |
| Starts automatically | No, call `start()` | Yes, starts on creation |
| Stop / freeze | `stop()` | Not supported |
| Restart | `start()` | `start()` / `reset()` |
| Import requirement | Must import `Code.time` first | Works on its own |

If you only need “how long since some point”, `time.Timer` is simpler and has no name clash. Reach for `timer.Timer` when you need start / stop / freeze semantics.

## 4. Multiple Phases and Repeated Runs

After `stop()`, `get()` stays frozen, so you can start / stop several phases and add the results:

```vox
timer.Timer t = new timer.Timer();
double total = 0.0;

t.start();
// phase 1: prepare data
t.stop();
total = total + t.get();

t.start();
// phase 2: compute
t.stop();
total = total + t.get();

Debug.log("total ms = ", total);
```

Averaging repeated runs is just as direct:

```vox
double sum = 0.0;
int n = 5;
int k = 0;
while (k < n) {
    timer.Timer t = new timer.Timer();
    t.start();
    // code under test
    t.stop();
    sum = sum + t.get();
    k = k + 1;
}
Debug.log("avg ms = ", sum / (double)n);
```

## 5. Measurement Tips

1. **Measure long enough** — the resolution is 1 ms, so a single call often reads 0; loop the code under test and divide the total by the iteration count.
2. **Warm up first** — the first run may include cache and initialization costs; run once before recording.
3. **Keep `Debug.log` out of the measured region** — console I/O is orders of magnitude slower than computation and skews results.
4. **Repeat and watch the variance** — scheduling and other processes add noise; a median or minimum is usually more informative.
5. **Compare batches** — to compare two implementations, run each N times and compare total time rather than single-shot values.

## 6. Pitfalls

1. **`Code.time` must be imported first** — this is a current implementation constraint of `timer.v`, not a design goal; importing `Code.timer` alone does not compile.
2. **`stop()` requires a preceding `start()`** — before starting, `startTime` is 0, so `stop()` records the current timestamp as `endTime` and `get()` returns a huge value close to the current Unix time in milliseconds.
3. **Do not call `stop()` twice** — the second call moves `endTime` to “now”, so the frozen duration keeps growing.
4. **Resolution is 1 ms** — the result is a `double`, but `time.now()` only provides milliseconds, so you cannot measure 0.1 ms differences; very short sections usually read 0 or 1.
5. **Not a monotonic clock** — it is based on system time, so clock adjustments make measurements jump; average several runs when precision matters.
6. **`Timer` name clash** — always write `timer.Timer` / `time.Timer` when both modules are used; never a bare `Timer`.
7. **No pause / resume** — after `stop()` the only option is `start()` from zero; elapsed time cannot be accumulated across stops.
