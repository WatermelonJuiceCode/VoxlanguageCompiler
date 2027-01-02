# timer Example Code

[`Code.timer`](timer.md) provides a stopwatch class `timer.Timer` with `start()` / `stop()`: `start()` begins timing, `stop()` stops and freezes the duration, and `get()` returns the elapsed time as a `double` number of milliseconds. It uses the integer-millisecond wall clock (the same clock as `Code.time.now()`), so the resolution is still 1 ms even though the result is a `double`.

## Import and Version Note

```vox
using Code;
using Code.timer;

timer.Timer t = new timer.Timer();
Debug.log(t.get());   // 0
```

The current `timer.v` only does `using voxTimeFor;`, so **`using Code.timer;` alone works**.

Older versions of `timer.v` also imported `Code.time`, and `Code.time` also declares `Timer`, producing
`NameException: class 'Timer' is already declared as 'class'`. If your version still has that restriction, import `Code.time` before `Code.timer` and always use the qualified name:

```vox
using Code;
using Code.time;     // only needed on older versions
using Code.timer;

time.Timer legacyClock = new time.Timer();   // time.Timer is still available
timer.Timer t = new timer.Timer();           // always qualify to avoid the clash
Debug.log(legacyClock.get(), t.get());
```

## Minimal Runnable Example

```vox
using Code;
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

// Calling start() again resets to zero and restarts timing
t.start();
i = 0;
while (i < 100000) { sum = sum + (double)i; i = i + 1; }
Debug.log("running ms = ", t.get());
```

Save the code as a `.v` file and run it with `vox run <file name>`. The actual milliseconds depend on the machine and load.

## Class timer.Timer: Construction and States

```vox
using Code;
using Code.timer;

timer.Timer t = new timer.Timer();
Debug.log(t.get());      // 0.0, created but never started

t.start();
t.stop();
Debug.log(t.get());      // milliseconds between those calls, often 0

t.start();               // restart, discarding the previous result
t.stop();
Debug.log(t.get());      // duration of the new run
```

| State | `get()` result |
|---|---|
| Created, never started | `0.0` |
| After `start()`, before `stop()` | Milliseconds since the start, growing |
| After `stop()` | Fixed milliseconds from start to stop |
| After another `start()` | Counts up again from zero |

## Class timer.Timer: All Public Members

```vox
using Code;
using Code.timer;

timer.Timer t = new timer.Timer();

t.start();               // start (or restart), discarding the old result
int i = 0;
while (i < 200000) { i = i + 1; }

t.stop();                // stop and freeze
double a = t.get();      // fixed start -> stop duration
double b = t.get();      // a second get() still returns the frozen value
Debug.log(a, b);

t.start();               // only after stop(), a new start() counts from zero again
Debug.log(t.get());      // tiny or 0
```

- `new timer.Timer()`: creates the stopwatch; it does **not** start automatically.
- `start()`: records the start instant and clears the previous stop state and result.
- `stop()`: records the stop instant and freezes the start-to-stop duration.
- `get()`: returns elapsed milliseconds (`double`); `0.0` before starting, frozen after stopping.

## Multiple Phases and Repeated Runs

```vox
using Code;
using Code.timer;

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

double sum = 0.0;
int n = 5;
int k = 0;
while (k < n) {
    t.start();
    // code under test
    t.stop();
    sum = sum + t.get();
    k = k + 1;
}
Debug.log("avg ms = ", sum / (double)n);
```

After `stop()`, `get()` stays frozen, so several phases can be added together. Call `start()` again for each new phase.

## How It Differs from time.Timer

| | `timer.Timer` | `time.Timer` |
|---|---|---|
| Result | `double` milliseconds | `int64` milliseconds |
| Starts automatically | No, call `start()` | Yes, starts on creation |
| Stop / freeze | `stop()` supported | Not supported |
| Restart | `start()` | `start()` / `reset()` |
| Import requirement | Works alone on current source; older versions need `Code.time` first | Works on its own |

If you only need “how long since some point”, `time.Timer` is simpler; reach for `timer.Timer` when you need start / stop / freeze semantics.

## Measurement Tips

1. **Measure long enough**: the resolution is only 1 ms, so a single call often reads 0; loop the code under test and divide the total by the iteration count.
2. **Warm up first**: the first run may include cache and initialization costs.
3. **Keep `Debug.log` out of the measured region**: console I/O is orders of magnitude slower than computation.
4. **Repeat and watch the variance**: a median or minimum is usually more informative.
5. **Compare batches**: to compare two implementations, run each N times and compare total time.

## Summary

### Typical Workflow

1. Add `using Code; using Code.timer;`, then create `timer.Timer t = new timer.Timer();` (not started yet).
2. Call `t.start()`, run the code to measure, then call `t.stop()` to freeze the result.
3. Read the `double` milliseconds with `t.get()`; for the next phase call `t.start()` again (counts from zero).
4. When `Code.time` is also imported, always write `time.Timer` / `timer.Timer`.

### Choosing What to Use

- Need start / stop / freeze → `timer.Timer`; only need “elapsed since creation” → `time.Timer`.
- Need floating-point milliseconds → `timer.Timer`; need `int64` milliseconds → `time.Timer`.
- After `stop()`, repeated `get()` calls return the frozen value; another `start()` discards the old result and begins at 0.
- For a total over several phases, call `start()` / `stop()` / `get()` and add the results; there is no pause / resume.

### Cautions

- **Call `start()` before `stop()`**: `startTime` starts at 0 in the source, so a `stop()` with no start sets `endTime` to the current millisecond timestamp and `get()` returns a huge value close to the current Unix time in milliseconds.
- **Do not call `stop()` twice**: the second call updates `endTime` to the current time, so the “frozen” duration keeps growing.
- **Resolution is 1 millisecond**: the result is a `double` but the underlying clock only ticks in milliseconds, so 0.1 ms differences cannot be measured; very short sections usually read 0 or 1.
- **Not a monotonic clock**: it is based on wall-clock time, so clock adjustments make measurements jump.
- **No pause / resume**: after `stop()` the only option is `start()` from zero; elapsed time cannot be accumulated across stops.
- **`Timer` name clash**: both `Code.time` and `Code.timer` declare `Timer`; when both are imported write `timer.Timer` / `time.Timer`.
- **Import order on older versions**: older `timer.v` fails to import alone because of that clash; the current source no longer has this restriction. For compatibility import `using Code.time;` before `using Code.timer;`.
