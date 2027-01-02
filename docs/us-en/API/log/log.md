# Logging (log.v)

`Code.log` is a small structured logging module with level filtering, timestamps, level labels, colored console output, file output with size-based rotation, and assertion helpers that keep pass / fail counters. There are no objects involved — everything is a plain function, so you just call `log.info(...)` and friends.

```vox
using Code;
using Code.log;
```

## 1. Minimal Example

```vox
using Code;
using Code.log;

log.setLevel(log.DEBUG);
log.section("Startup");

log.info("server started on port", "8080");
log.warn("config file missing, using defaults");
log.debug("debug detail, hidden at the default INFO level");

log.assert(1 + 1 == 2, "one plus one");
log.assert(2 > 3, "this one fails");      // prints ASSERTION FAILED and counts as a failure

Debug.log("pass = ", log.count(),
          " fail = ", log.fail(),
          " total = ", log.total());
```

Typical output (the timestamp follows the clock):

```text
[2026-11-28 10:30:00.123] [INFO] === Startup ===
[2026-11-28 10:30:00.123] [INFO] server started on port 8080
[2026-11-28 10:30:00.123] [WARN] config file missing, using defaults
[2026-11-28 10:30:00.123] [DEBUG] debug detail, hidden at the default INFO level
[2026-11-28 10:30:00.123] [ERROR] ASSERTION FAILED: this one fails
```

## 2. Levels and Format Constants

| Constant | Value | Meaning |
| --- | --- | --- |
| `log.TRACE` | 0 | Most verbose, step-by-step tracing |
| `log.DEBUG` | 1 | Debug information |
| `log.INFO` | 2 | Normal progress messages (default level) |
| `log.WARN` | 3 | Warning; execution can continue |
| `log.ERROR` | 4 | Error |
| `log.OFF` | 5 | Disable regular logging |

| Format constant | Value | Meaning |
| --- | --- | --- |
| `log.TEXT` | 0 | Plain text lines (default) |
| `log.JSON` | 1 | One JSON object per line |

Lower values are more verbose. `setLevel` sets the **minimum** level that is printed: with `log.WARN`, calls to `trace` / `debug` / `info` are dropped.

## 3. Output Configuration

| Function | Description |
| --- | --- |
| `log.setLevel(int)` / `log.getLevel()` | Set / read the minimum level |
| `log.setTimestamp(bool)` | Toggle the `[time]` prefix (on by default) |
| `log.setLevelName(bool)` | Toggle the `[LEVEL]` prefix (on by default) |
| `log.setFormat(int)` | Choose `log.TEXT` or `log.JSON` |
| `log.setMaxFileSize(int64 bytes)` | Rotation threshold in bytes; `0` disables rotation |
| `log.setMaxFileSizeMB(double mb)` | Same, expressed in megabytes |
| `log.reset()` | Restore all defaults and close the log file |
| `log.isFileOpen()` | Whether a log file is currently open successfully |

```vox
log.setLevel(log.INFO);
log.setTimestamp(true);
log.setLevelName(true);
log.setMaxFileSizeMB(10.0);      // rotate once the file passes 10 MB
```

A text line is `[timestamp] [LEVEL] message`. JSON mode emits:

```json
{"time":"2026-11-28 10:30:00.123","level":"INFO","msg":"server started"}
```

## 4. Writing Log Lines

| Function | Description |
| --- | --- |
| `log.trace(*string)` | Emit a TRACE line |
| `log.debug(*string)` | Emit a DEBUG line |
| `log.info(*string)` | Emit an INFO line |
| `log.warn(*string)` | Emit a WARN line |
| `log.error(*string)` | Emit an ERROR line |
| `log.section(*string)` | Emit a `=== title ===` separator |

All of them are variadic; arguments are joined with a **single space**:

```vox
log.info("user ", "alice", " logged in");
// → [INFO] user alice logged in
```

Console output goes through `Debug` and is colored by level: `ERROR` red, `WARN` yellow, while `TRACE` / `DEBUG` use `Debug.trace` (dimmed).

> `section()` writes directly and is **not affected by `setLevel`** — the separator still appears when the level is `OFF`.

## 5. Assertions and Counters

| Function | Description |
| --- | --- |
| `log.assert(bool cond, *string parts)` | Pass +1 when true; fail +1 and print `ASSERTION FAILED` when false |
| `log.assertFatal(bool cond, *string parts)` | Same, but a failure also raises `ValueException` and stops execution |
| `log.count()` | Number of passed assertions |
| `log.fail()` | Number of failed assertions |
| `log.total()` | `count() + fail()` |
| `log.resetCount()` | Zero both counters |

```vox
log.assert(list.size() == 3, "list should hold 3 items");

// Critical check: throws instead of continuing
log.assertFatal(db.isOpen(), "database is not connected");
```

`assert` never interrupts a test run, so you can execute a whole suite and inspect the counters afterwards. `assertFatal` is for conditions where continuing makes no sense.

> Like `section()`, assertion failures bypass the level filter.

## 6. File Output and Rotation

| Function | Description |
| --- | --- |
| `log.toFile(File file, string mode)` | Send subsequent lines to a file; `mode` must be `"append"` or `"write"` |
| `log.toConsole()` | Switch back to the console and close the file |
| `log.flush()` | Force buffered lines to disk (rarely needed) |

```vox
log.toFile(new File("./app.log"), "append");
log.info("this line goes to the file");

log.toFile(new File("./app.log"), "write");   // truncate first
log.warn("a fresh log file");

log.toConsole();                              // back to the console
```

Notes:

- `"write"` truncates the file; `"append"` creates it when missing.
- `mode` is checked at compile time by a literal constraint, so any other string is a compile error.
- While file output is active, **nothing is written to the console**; call `toConsole()` to restore it.
- Writing happens on a background thread that flushes roughly every 100 ms; the file is also flushed and closed on normal shutdown.

With rotation enabled, the size is checked before each write. When the file has reached the threshold, buffered data is flushed, the file is closed, renamed to

```text
app.log.2026-11-28_10_30_00_123.bak
```

(characters such as `:`, spaces and `.` in the timestamp become `_`), and the original path is reopened in append mode. So `app.log` is always the current file and older chunks keep a timestamp suffix.

```vox
log.setMaxFileSizeMB(10.0);
log.toFile(new File("./app.log"), "append");
```

## 7. Pitfalls

1. **The default level is `INFO`** — `trace` / `debug` produce no output until you call `log.setLevel(log.DEBUG)` or `log.TRACE`.
2. **Level filtering only applies to regular lines** — `section()` and assertion failures always print.
3. **File mode silences the console** — this is the most common surprise; remember `toConsole()`.
4. **`toFile` mode is a compile-time literal** — `"append"` and `"write"` only; you cannot pass a computed string.
5. **Rotation checks the size before writing** — a single very long line can still push a file slightly past the threshold.
6. **`reset()` closes the file** — it also restores the level, format, timestamp flags and counters.
7. **Concurrent logging and counting are safe** — writes are serialized by the background thread, and the pass / fail counters are updated atomically, so concurrent `assert` calls do not lose counts.
8. **A failed file open now raises** — if `toFile` cannot open the target (missing directory, no permission, etc.) it throws `IOException`, leaves the module in console mode, and `isFileOpen()` returns false instead of silently dropping logs.
