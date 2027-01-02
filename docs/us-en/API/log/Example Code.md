# log Example Code

[`Code.log`](log.md) is a structured logging module: level filtering, timestamps, level labels, colored console output, file output with size-based rotation, and assertion helpers with pass / fail counters. There are no classes; everything is a top-level function or constant called as `log.xxx(...)`.

## Import

```vox
using Code;
using Code.log;

log.info("hello from log");
```

The module itself uses `Code.edit` for the compile-time literal check on `toFile`'s mode. Callers only need `using Code.log;` to use the whole interface.

## Minimal Runnable Example

```vox
using Code;
using Code.log;

log.setLevel(log.DEBUG);
log.section("Startup");

log.info("server started on port", "8080");
log.warn("config file missing, using defaults");
log.debug("debug detail");

log.assert(1 + 1 == 2, "one plus one");

Debug.log("pass = ", log.count(),
          " fail = ", log.fail(),
          " total = ", log.total());
```

Save the code as a `.v` file and run it with `vox run <file name>`. The timestamp in console output follows the current time.

## Constants: Levels and Formats

```vox
using Code;
using Code.log;

Debug.log("levels = ", log.TRACE, log.DEBUG, log.INFO, log.WARN, log.ERROR, log.OFF);
Debug.log("formats = ", log.TEXT, log.JSON);
```

| Level constant | Value | Meaning |
|---|---|---|
| `log.TRACE` | 0 | Most verbose, step-by-step tracing |
| `log.DEBUG` | 1 | Debug information |
| `log.INFO` | 2 | Normal progress messages (default level) |
| `log.WARN` | 3 | Warning; execution can continue |
| `log.ERROR` | 4 | Error |
| `log.OFF` | 5 | Disable regular logging |

| Format constant | Value | Meaning |
|---|---|---|
| `log.TEXT` | 0 | Plain text lines (default) |
| `log.JSON` | 1 | One JSON object per line |

Lower values are more verbose; `setLevel` sets the **minimum** level that is printed.

## Configuration: Level, Timestamp, Label and Format

```vox
using Code;
using Code.log;

log.setLevel(log.DEBUG);
Debug.log("current level = ", log.getLevel()); // 1

log.setTimestamp(false);          // omit [time] in text mode
log.setLevelName(false);          // omit [LEVEL] in text mode
log.setFormat(log.TEXT);
log.info("plain text line");

log.setFormat(log.JSON);          // one JSON object per line
log.info("json line");

log.setFormat(log.TEXT);
log.setTimestamp(true);
log.setLevelName(true);
log.setLevel(log.INFO);
```

A text line is `[timestamp] [LEVEL] message`, and the two switches only affect text mode; JSON mode always emits `time`, `level` and `msg` fields. For example:

```text
[2026-11-28 10:30:00.123] [INFO] server started
{"time":"2026-11-28 10:30:00.123","level":"INFO","msg":"server started"}
```

## Writing Lines: trace / debug / info / warn / error / section

```vox
using Code;
using Code.log;

log.setLevel(log.TRACE);

log.trace("trace detail");
log.debug("debug detail");
log.info("user ", "alice", " logged in");   // several arguments are joined by one space
log.warn("warn detail");
log.error("error detail");
log.section("Section", "1");                // === Section 1 ===

// Level filtering: regular lines below the current level are dropped
log.setLevel(log.WARN);
log.info("this info line is filtered out");
log.warn("this warn line is printed");
log.setLevel(log.OFF);
log.error("this error line is filtered out");
log.section("section still prints with OFF");
```

`trace` / `debug` / `info` / `warn` / `error` take variadic `*string` arguments joined with **one space**. Console output goes through `Debug` and is colored by level: `ERROR` red, `WARN` yellow, `TRACE` / `DEBUG` use `Debug.trace`. `section()` writes directly and is **not affected by `setLevel`**; it still prints at level `OFF`.

## Assertions and Counters

```vox
using Code;
using Code.log;

log.assert(1 + 1 == 2, "one plus one");       // pass: count +1
log.assert(2 > 3, "this one fails");          // fail: prints ASSERTION FAILED, fail +1, does not throw
log.assertFatal(true, "critical check passes"); // pass: count +1

Debug.log("pass = ", log.count(), " fail = ", log.fail(), " total = ", log.total());

// Critical check: on failure it prints and raises ValueException; later code does not run
// log.assertFatal(false, "cannot continue");

log.resetCount();                              // zero both passed and failed counters
Debug.log(log.count(), log.fail(), log.total()); // 0 0 0
```

`assert(bool cond, *string parts)` only prints on failure and never throws, so it suits running a whole test suite and checking the counters afterwards. `assertFatal(bool cond, *string parts)` increments `fail`, prints the failure, then raises `ValueException("assertion failed: ...")` and stops execution immediately. Assertion failures bypass the level filter.

## File Output and Automatic Rotation

```vox
using Code;
using Code.log;

// Rotate once the file passes 1 MB; pass 0 to disable rotation
log.setMaxFileSize(1024 * 1024);

log.toFile(new File("./vox_log_example.log"), "append");  // append
log.info("this goes to the log file");
log.flush();                                             // manual flush, usually unnecessary

log.toFile(new File("./vox_log_example.log"), "write");   // truncate first, then write
log.warn("a fresh log file");

log.toConsole();                                          // back to the console, closing the file
log.info("back on the console");

log.setMaxFileSizeMB(10.0);                               // same threshold expressed in MB
log.setMaxFileSize(0);                                    // 0: turn rotation off
```

- `toFile(File file, string mode)` accepts only `"append"` or `"write"`; the `mode` is checked at compile time by `edit.Literal` / `edit.Equal`, so a string computed in a variable is rejected.
- `"write"` truncates the file first; `"append"` creates it when missing.
- While file output is active **nothing is written to the console**; call `toConsole()` to restore console output.
- File writing runs on a background thread that flushes roughly every 100 ms; normal shutdown also flushes and closes. `flush()` forces an immediate flush.
- With rotation enabled, the size is checked before each write. Once the file has reached the threshold it is flushed, closed, renamed to `original.<timestamp>.bak` (with `:`, spaces, `.`, `/` and `\` in the timestamp replaced by `_`), and the original path is reopened in append mode:

```text
app.log.2026-11-28_10_30_00_123.bak
```

So `app.log` is always the current file and older chunks keep the timestamp suffix. The threshold is checked before writing, so a single very long line can still push a file slightly past the limit.

## Restoring Defaults

```vox
using Code;
using Code.log;

log.setLevel(log.DEBUG);
log.setFormat(log.JSON);
log.setTimestamp(false);
log.assert(true, "counted");
log.toFile(new File("./vox_log_example.log"), "append");
log.info("written to file");

log.reset();   // restore every default and close the log file

Debug.log(log.getLevel());         // 2 (INFO)
Debug.log(log.count());            // 0
Debug.log(log.fail());             // 0
Debug.log(log.total());            // 0
```

`reset()` restores the level to `INFO`, format to `TEXT`, timestamp and level labels to on, rotation threshold to 0, zeroes both counters, and calls `vox_log_close()` to close the log file.

## Summary

### Typical Workflow

1. Add `using Code; using Code.log;`.
2. For more detail call `log.setLevel(log.DEBUG)` or `log.setLevel(log.TRACE)`; the default level is `INFO`.
3. Write with `log.info` / `warn` / `error` / `debug` / `trace`, and separate sections with `log.section("title")`.
4. In tests or checks use `log.assert` / `log.assertFatal`, then read `log.count()` / `fail()` / `total()`; zero them with `log.resetCount()`.
5. To write to disk, configure rotation with `log.setMaxFileSize` / `setMaxFileSizeMB`, call `log.toFile(new File(...), "append"|"write")`, and finish with `log.toConsole()`.

### Choosing What to Use

- Add `setLevel(int)` / `getLevel()` for level filtering; hide the timestamp or level label with `setTimestamp(bool)` / `setLevelName(bool)`.
- Use `setFormat(log.TEXT)` for people and `setFormat(log.JSON)` for machine collection.
- Use `assert` for ordinary tests (failure does not throw); use `assertFatal` when continuing is pointless (failure raises `ValueException`).
- Use `setMaxFileSize(int64)` for a byte threshold, `setMaxFileSizeMB(double)` for megabytes; `0` disables rotation.
- Return to the console with `toConsole()`; start over with `reset()`.

### Cautions

- **The default level is `INFO`**: `trace` / `debug` produce no output until you lower the level explicitly.
- **Level filtering only applies to regular lines**: `section()` and assertion failures always print.
- **File mode silences the console**: remember `toConsole()` when done debugging.
- **`toFile`'s `mode` is a compile-time literal**: only `"append"` / `"write"`; a computed string is rejected.
- **Rotation checks size before writing**: a single overly long line can still exceed the threshold slightly.
- **`reset()` closes the file**: it also resets the level, format, timestamp switches, rotation threshold and counters.
- **Concurrent logging and counting are safe**: writes are serialized by the background thread, and assertion counters use atomic operations.
- **A failed file open raises**: if the target cannot be opened, `toFile` throws `IOException` and stays in console mode; use `isFileOpen()` to check the state.
- **Timestamp/label switches only affect text mode**: JSON always includes `time` and `level`.
