# time Example Code

[`Code.time`](time.md) is a wall-clock toolkit: top-level functions take timestamps, extract date fields, format, and sleep, while the class `time.Timer` is a millisecond stopwatch that starts as soon as it is created. Timestamps are ordinary `int64` values; the date functions in this module take **millisecond** timestamps and convert them using the **local time zone**.

## Import

```vox
using Code;
using Code.time;

int64 ts = time.now();
Debug.log(time.format(ts, "%Y-%m-%d %H:%M:%S"));
```

Both `Code.time` and `Code.timer` declare a class named `Timer`. When both modules are imported, always write the qualified `time.Timer` / `timer.Timer`, never bare `Timer`.

## Minimal Runnable Example

```vox
using Code;
using Code.time;

int64 ts = time.now();
Debug.log("ms = ", ts);
Debug.log("sec = ", time.nowSec());
Debug.log("date = ", time.format(ts, "%Y-%m-%d %H:%M:%S"));
Debug.log("ymd = ", time.year(ts), "-", time.month(ts), "-", time.day(ts));
Debug.log("hms = ", time.hour(ts), ":", time.minute(ts), ":", time.second(ts));

time.Timer sw = new time.Timer();   // starts immediately
time.sleep(50);
Debug.log("elapsed = ", sw.get()); // about 50
sw.reset();                        // restart from zero
```

Save the code as a `.v` file and run it with `vox run <file name>`.

## Top-Level Functions: Current Timestamps

```vox
using Code;
using Code.time;

int64 ms = time.now();       // Unix timestamp in milliseconds
int64 sec = time.nowSec();   // Unix timestamp in seconds

Debug.log("milliseconds = ", ms);
Debug.log("seconds = ", sec);
Debug.log("ms / 1000 = ", ms / 1000); // usually equals sec, may differ by 1 at a second boundary
```

`now()` returns a 13-digit millisecond timestamp; `nowSec()` reads seconds directly, without floating point. Use `now()` whenever millisecond precision matters.

## Top-Level Functions: Date Fields

```vox
using Code;
using Code.time;

int64 ts = time.now();

Debug.log("year   = ", time.year(ts));    // e.g. 2026
Debug.log("month  = ", time.month(ts));   // 1..12
Debug.log("day    = ", time.day(ts));     // 1..31
Debug.log("hour   = ", time.hour(ts));    // 0..23
Debug.log("minute = ", time.minute(ts));  // 0..59
Debug.log("second = ", time.second(ts));  // 0..59
```

Every accessor takes a millisecond timestamp and converts it using the local time zone. There is no UTC variant; subtract the time-zone offset yourself if you need UTC.

## Top-Level Functions: Formatting

```vox
using Code;
using Code.time;

int64 ts = time.now();

Debug.log(time.format(ts, "%Y-%m-%d"));            // date
Debug.log(time.format(ts, "%H:%M:%S"));            // time
Debug.log(time.format(ts, "%Y-%m-%d %H:%M:%S"));   // date + time
Debug.log(time.format(ts, "progress: 100%%"));     // %% means a literal %
```

`time.format(int64 ts, string pattern)` formats local time using `strftime`-style patterns. On Windows write out `%Y-%m-%d` and `%H:%M:%S` instead of `%F` / `%T` (those return an empty string in practice).

## Top-Level Functions: Sleeping

```vox
using Code;
using Code.time;

int64 before = time.now();
time.sleep(100);              // block this thread for about 100 milliseconds
int64 waited = time.now() - before;
Debug.log("waited = ", waited); // about 100, possibly longer due to scheduling
```

`time.sleep(int ms)` has no return value. Code after it in the same thread does not run while sleeping.

## Class time.Timer: Millisecond Stopwatch

```vox
using Code;
using Code.time;

time.Timer sw = new time.Timer();   // created and started immediately
time.sleep(30);
int64 first = sw.get();             // about 30
Debug.log("first = ", first);

sw.start();                         // restart from zero
time.sleep(30);
Debug.log("after start = ", sw.get()); // about 30

sw.reset();                         // same as start(), restart
Debug.log("after reset = ", sw.get()); // 0 or a very small value
```

The public members of `time.Timer` are the constructor `new time.Timer()`, `start()`, `get()` and `reset()`; `get()` returns `int64` milliseconds. It only offers start / read / restart — there is **no `stop()` or pause**. For a frozen duration use `Code.timer`'s `Timer`, or record the `now()` difference yourself. It is based on wall-clock time, so adjusting the system clock makes the result jump.

## Common Calculations: Cost, Deadline and Unit Conversion

```vox
using Code;
using Code.time;

// Time a block of code
int64 t0 = time.now();
time.sleep(50);
int64 cost = time.now() - t0;
Debug.log("cost = ", cost, " ms");

// Deadline / timeout
int64 deadline = time.now() + 100;   // 100 milliseconds from now
while (time.now() < deadline) {
    // poll or do a little work here
}
Debug.log("timeout");

// Milliseconds to seconds (integer division truncates)
int64 ms = time.now();
int64 sec = ms / 1000;
int64 back = sec * 1000;             // usually 0..999 ms less than the original ms
Debug.log(sec, back);
```

The module now provides `time.parse(string)` for ISO-like dates/datetimes and `time.fromDateTime(...)` to build a local timestamp from calendar fields; invalid syntax or fields raise `ValueException`.

## Summary

### Typical Workflow

1. Add `using Code; using Code.time;`.
2. Take a millisecond timestamp with `time.now()`, or a seconds timestamp with `time.nowSec()`.
3. Read local fields with `time.year` / `month` / `day` / `hour` / `minute` / `second`, or format everything at once with `time.format(ts, pattern)`.
4. Wait with `time.sleep(ms)`; to measure “how long since some point”, use `time.Timer` (starts on creation, read with `get()`, restart with `start()` / `reset()`).

### Choosing What to Use

- For milliseconds use `now()`; for integer seconds use `nowSec()` or `now() / 1000`.
- For date text use `format(ts, "%Y-%m-%d")`; for time text use `format(ts, "%H:%M:%S")`; for individual numeric fields use `year` / `month` / `day` / `hour` / `minute` / `second`.
- For simple elapsed-time measurement use `time.Timer`; if you need `stop()` to freeze the duration, use `Code.timer.Timer`.
- When both `Code.time` and `Code.timer` are imported, qualify `time.Timer` / `timer.Timer`.

### Cautions

- **Milliseconds, not seconds**: `now()` returns a 13-digit millisecond timestamp, and all date-extraction functions expect milliseconds.
- **Local time zone**: `year` / `month` / `day` / `hour` / `minute` / `second` / `format` all convert with the local time zone; the same timestamp can be a different calendar day elsewhere.
- **The format buffer is limited**: it uses a 128-byte buffer internally; an overly long pattern or expansion may produce an empty string.
- **`%F` / `%T` do not work on Windows**: they return an empty string in practice; spell out `%Y-%m-%d` and `%H:%M:%S`.
- **`Timer` name clash**: both `Code.time` and `Code.timer` declare `Timer`; do not use an unqualified `Timer`.
- **`time.Timer` cannot pause**: there is no `stop()`; use `Code.timer` for a frozen duration or compute a `now()` difference yourself.
- **Not a monotonic clock**: `now()` follows system time, so NTP adjustments or manual clock changes make it jump; for very short intervals take several samples or use the `timer` module.
