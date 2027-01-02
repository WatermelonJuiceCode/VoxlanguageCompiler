# Time (time.v)

`Code.time` provides wall-clock helpers: current timestamps, date-field extraction, `strftime` formatting, sleeping, date construction/parsing via `fromDateTime` / `parse`, and a millisecond stopwatch class named `Timer`. Timestamps are plain `int64` values — milliseconds by default, with a seconds variant as well.

```vox
using Code;
using Code.time;
```

## 1. Minimal Example

```vox
using Code;
using Code.time;

int64 ts = time.now();
Debug.log("ms = ", ts);
Debug.log("sec = ", time.nowSec());
Debug.log("date = ", time.format(ts, "%Y-%m-%d %H:%M:%S"));
Debug.log("ymd = ", time.year(ts), "-", time.month(ts), "-", time.day(ts));
Debug.log("hms = ", time.hour(ts), ":", time.minute(ts), ":", time.second(ts));

time.Timer sw = new time.Timer();     // starts immediately
time.sleep(50);
Debug.log("elapsed = ", sw.get());    // roughly 50
sw.reset();                           // back to zero and keep counting
```

## 2. Timestamps and Date Fields

| Function | Description |
| --- | --- |
| `time.now()` | Current Unix timestamp in **milliseconds** (`int64`) |
| `time.nowSec()` | Current Unix timestamp in **seconds** (`int64`) |
| `time.year(int64 ts)` | Year, e.g. `2026` |
| `time.month(int64 ts)` | Month, `1`–`12` |
| `time.day(int64 ts)` | Day of month, `1`–`31` |
| `time.hour(int64 ts)` | Hour, `0`–`23` |
| `time.minute(int64 ts)` | Minute, `0`–`59` |
| `time.second(int64 ts)` | Second, `0`–`59` |
| `time.fromDateTime(int y, int mo, int d, int h, int mi, int sec)` | Build a local-time millisecond timestamp; invalid fields raise `ValueException` |
| `time.parse(string text)` | Parse an ISO-like date/datetime and return a millisecond timestamp; invalid input raises `ValueException` |

All accessors take a **millisecond** timestamp and convert it using the **local time zone**. The module only exposes local time; for UTC, subtract the time-zone offset yourself.

```vox
int64 ts = time.now();
string today = time.format(ts, "%Y-%m-%d");
```

## 3. Formatting and Sleeping

| Function | Description |
| --- | --- |
| `time.format(int64 ts, string pattern)` | Format with an `strftime` pattern; local time |
| `time.sleep(int ms)` | Sleep for the given number of milliseconds |

Common patterns:

| Pattern | Meaning |
| --- | --- |
| `%Y` / `%m` / `%d` | Year / month / day |
| `%H` / `%M` / `%S` | Hour / minute / second |
| `%%` | A literal `%` |

```vox
Debug.log(time.format(time.now(), "%Y-%m-%d %H:%M:%S"));
time.sleep(200);          // sleep 200 ms
```

## 4. `time.Timer` (stopwatch)

| Member | Description |
| --- | --- |
| `new time.Timer()` | Create a stopwatch and start it **immediately** |
| `start()` | Restart from zero |
| `get()` | Milliseconds since the last start (`int64`) |
| `reset()` | Same as `start()` |

```vox
time.Timer sw = new time.Timer();

// ... do some work ...
time.sleep(120);

int64 elapsed = sw.get();
Debug.log("took ", elapsed, " ms");

sw.reset();               // time the next phase
```

`time.Timer` only offers start / read / restart — there is no pause or stop. It measures wall-clock time, so changing the system clock also changes the result.

## 5. Common Calculations

### 5.1 Timing a block of code

```vox
int64 t0 = time.now();
time.sleep(120);
int64 cost = time.now() - t0;
Debug.log("cost = ", cost, " ms");
```

### 5.2 Deadlines and timeouts

```vox
int64 deadline = time.now() + 5 * 1000;   // five seconds from now
while (time.now() < deadline) {
    // poll or do work
}
Debug.log("timeout");
```

### 5.3 Seconds ↔ milliseconds

```vox
int64 ms   = time.now();
int64 sec  = ms / 1000;       // integer division drops the milliseconds
int64 back = sec * 1000;      // usually a few hundred ms less than ms
```

`nowSec()` performs the same truncation; use `now()` whenever you need millisecond precision.

### 5.4 Date or time only

```vox
int64 ts = time.now();
Debug.log(time.format(ts, "%Y-%m-%d"));   // 2026-11-28
Debug.log(time.format(ts, "%H:%M:%S"));   // 10:30:00
```

### 5.5 Date construction and ISO parsing

```vox
int64 local = time.fromDateTime(2026, 12, 27, 21, 30, 0);
int64 a = time.parse("2026-12-27 21:30:00");   // no zone: interpreted as local time
int64 b = time.parse("2026-12-27T21:30:00.123");
int64 c = time.parse("1970-01-01T00:00:00Z"); // zone present: absolute UTC time
```

`parse` accepts:

- Date only: `YYYY-MM-DD` (midnight)
- `YYYY-MM-DD HH:MM:SS` or `YYYY-MM-DDTHH:MM:SS`
- Fractional seconds: `.1` / `.123` / `.123456` (kept to millisecond precision; extra digits truncated)
- Time zone: `Z`, or `+HH:MM` / `-HH:MM`
- Field validation including leap years; invalid syntax or fields raise `ValueException`

Inputs without a zone are interpreted in the **local time zone**; inputs with a zone use absolute UTC time. `fromDateTime` also uses local time. Local times near DST transitions may be ambiguous or nonexistent; prefer explicit `Z` or offsets for cross-zone data.

## 6. Pitfalls

1. **Milliseconds, not seconds** — `now()` returns a 13-digit millisecond timestamp; use `nowSec()` or divide by 1000 when you need seconds.
2. **Date fields use local time** — `year`, `month` and `format` are time-zone dependent; the same timestamp can be a different calendar day elsewhere.
3. **The format buffer is limited** — formatting uses a 128-byte buffer internally, so an overly long pattern or expansion may come back empty.
4. **`%F` / `%T` do not work on Windows** — they return an empty string in practice; spell out `%Y-%m-%d` and `%H:%M:%S`. Other extended specifiers may also differ by platform.
5. **`Timer` name clashes** — both `Code.time` and `Code.timer` declare `Timer`. When both are imported, write `time.Timer` / `timer.Timer`.
6. **`time.Timer` cannot pause** — there is no `stop()`; for a frozen duration use `Code.timer`'s `Timer`, or record the `now()` difference yourself.
7. **Not a monotonic clock** — `now()` follows system time, so NTP adjustments or manual clock changes make it jump; for very short intervals take several samples or use the `timer` module.
