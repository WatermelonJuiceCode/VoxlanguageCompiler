# System Interface (system/_init_.v)

`Code.system` collects common operating-system tasks in one module: running commands, reading and writing environment variables, process and command-line information, machine details, time and sleeping, filesystem operations, and standard I/O. Everything is synchronous, and most calls report failure with `false`, `-1` or an empty string rather than throwing.

```vox
using Code;
using Code.system;
```

## 1. Minimal Example

```vox
using Code;
using Code.system;

Debug.log("os:", system.getSystemType());
Debug.log("arch:", system.getArchitecture());
Debug.log("cpus:", string(system.getCpuCount()));
Debug.log("cwd:", system.getCwd());
Debug.log("sep:", system.systemSep);

system.setEnv("VOX_DEMO", "1");
Debug.log("env:", system.getEnv("VOX_DEMO"));
system.unsetEnv("VOX_DEMO");

int64 t0 = system.monotonicMillis();
system.sleepMs(10);
Debug.log("elapsed:", string(system.monotonicMillis() - t0), "ms");

system.createDirs("demo_dir/sub");
Debug.log("is dir:", string(system.isDirectory("demo_dir/sub")));
system.removeAll("demo_dir");
```

## 2. Platform Constants

| Constant | Type | Description |
|---|---|---|
| `system.systemSep` | `string` | Path separator: `\` or `/` |
| `system.systemPathsep` | `string` | Separator in environment lists such as `PATH`: `;` or `:` |
| `system.systemLinesep` | `string` | Platform line ending: `\n` or `\r\n` |
| `system.systemName` | `string` | OS family: `posix` or `nt` |

These values are computed when the module is loaded and do not change afterwards.

## 3. Environment and Working Directory

| Function | Returns | Description |
|---|---|---|
| `getEnv(string key)` | `string` | Reads a variable; `""` when unset |
| `setEnv(string key, string value)` | `void` | Sets a variable |
| `hasEnv(string key)` | `bool` | Whether a variable exists |
| `unsetEnv(string key)` | `void` | Removes a variable |
| `appendEnv(string name, string value, string sep = "")` | `void` | Appends to a variable; skips duplicates; defaults to the system PATH separator |
| `prependEnv(string name, string value, string sep = "")` | `void` | Prepends; skips duplicates |
| `addEnv(string name, string value, string sep = "")` | `void` | Alias of `appendEnv` |
| `removeEnv(string name)` | `void` | Alias of `unsetEnv` |
| `expandEnv(string text)` | `string` | Expands `%VAR%`, `$VAR` and `${VAR}` placeholders |
| `getAllEnv()` | `Dict<string, string>` | Every environment variable |
| `getCwd()` | `string` | Current working directory as an absolute path |
| `chdir(string path)` | `bool` | Changes the working directory; `true` on success |

```vox
string home = system.getEnv("HOME");
if (home == "") {
    home = system.getHomeDir();
}
Debug.log("home:", home);
Debug.log("expanded:", system.expandEnv("%APPDATA%/MyApp"));   // Windows example
```

`setEnv` / `unsetEnv` / `chdir` affect the **whole process**: afterwards every relative path resolves against the new working directory.

## 4. Processes and the Command Line

| Function | Returns | Description |
|---|---|---|
| `runCommand(string command)` | `string` | Runs a shell command and returns what it wrote to stdout |
| `runCommandExitCode(string command)` | `int` | Runs a command, discards output and returns the exit code (0 usually means success) |
| `getPid()` | `int` | Current process ID |
| `getParentPid()` | `int` | Parent process ID |
| `getArgs()` | `FinalList<string>` | Command-line arguments, excluding the program path |
| `getArgCount()` | `int` | Number of arguments, excluding the program itself |
| `getProgramName()` | `string` | `argv[0]` as launched; may be relative |
| `exit(int code)` | `void` | Terminates the process immediately; `0` usually means success |

```vox
int code = system.runCommandExitCode("git --version");
if (code != 0) {
    Debug.log("git is not available");
}

foreach (string arg; arg in system.getArgs()) {
    Debug.log("arg:", arg);
}
```

Things to know about `runCommand`:

- It captures **stdout only**; stderr is not included. Add `2>&1` yourself if you need both.
- The command runs through the system shell (`cmd` on Windows, `/bin/sh` on Unix), so quoting, wildcards and line endings are platform-dependent.
- Never splice untrusted input into a command string without escaping; that is a command-injection risk.
- `runCommandExitCode` redirects output to the null device and keeps only the exit code.

## 5. System Information

| Function | Returns | Description |
|---|---|---|
| `getSystemType()` | `string` | `windows` / `linux` / `macos` / `android` / `ios` (`unknown` if unrecognized) |
| `getArchitecture()` | `string` | `x86_64` / `x86` / `arm64` / `arm` / `unknown` |
| `is64Bit()` | `bool` | Whether the current process is 64-bit |
| `getCpuCount()` | `int` | Number of logical CPU cores |
| `getPageSize()` | `int` | Memory page size in bytes |
| `getTotalMemory()` | `int64` | Total physical memory in bytes |
| `getAvailableMemory()` | `int64` | Currently available physical memory in bytes |
| `getUsedMemory()` | `int64` | Total minus available; `0` when it cannot be read |
| `getUptimeMs()` | `int64` | System uptime in milliseconds |
| `getBootTimeMs()` | `int64` | Boot time as a Unix millisecond timestamp; `0` when unavailable |
| `getHostName()` | `string` | Computer host name |
| `getUserName()` | `string` | Current user name |
| `getHomeDir()` | `string` | User home directory |
| `getConfigDir()` | `string` | User config directory: `%APPDATA%` on Windows, `$XDG_CONFIG_HOME` or `~/.config` on Unix |
| `getTempDir()` | `string` | System temporary directory |
| `urandom(int size)` | `int[]` | Cryptographically secure random bytes |
| `getScreenWidth()` | `int` | Primary display width in pixels |
| `getScreenHeight()` | `int` | Primary display height in pixels |
| `getScreenWorkWidth()` | `int` | Usable desktop width (excluding taskbar) |
| `getScreenWorkHeight()` | `int` | Usable desktop height (excluding taskbar) |
| `getScreenCount()` | `int` | Number of connected displays |
| `getScreenScale()` | `double` | Primary display scale factor (1.0 = 96 DPI) |

```vox
int64 total = system.getTotalMemory();
int64 free  = system.getAvailableMemory();
Debug.log("mem:", string(system.getUsedMemory()), "/", string(total), "bytes");
```

## 6. Time and Sleeping

| Function | Returns | Description |
|---|---|---|
| `nowMillis()` | `int64` | Current Unix timestamp in milliseconds |
| `nowMicros()` | `int64` | Current Unix timestamp in microseconds |
| `nowNanos()` | `int64` | Current Unix timestamp in nanoseconds |
| `monotonicMillis()` | `int64` | Monotonic clock in milliseconds |
| `monotonicNanos()` | `int64` | Monotonic clock in nanoseconds |
| `sleepMs(int ms)` | `void` | Sleeps for the given milliseconds |
| `sleepMicros(int us)` | `void` | Sleeps for the given microseconds |

Use `monotonicMillis` / `monotonicNanos` for elapsed-time measurement: they never go backwards and are unaffected by clock adjustments. `nowMillis` and friends are wall-clock values and may jump when the system time changes.

```vox
int64 start = system.monotonicNanos();
// ... work ...
Debug.log("cost:", string((system.monotonicNanos() - start) / 1000000), "ms");
```

`sleepMs` / `sleepMicros` block the current thread and do not yield to other Vox work; long sleeps in UI or async code will stall it.

## 7. Filesystem

| Function | Returns | Description |
|---|---|---|
| `pathExists(string path)` | `bool` | Whether the path exists (file, directory or link) |
| `isFile(string path)` | `bool` | Whether it is a regular file |
| `isDirectory(string path)` | `bool` | Whether it is a directory |
| `createDir(string path)` | `bool` | Creates one directory; the parent must exist |
| `createDirs(string path)` | `bool` | Creates the directory and missing parents, like `mkdir -p` |
| `removeFile(string path)` | `bool` | Deletes a regular file |
| `removeDir(string path)` | `bool` | Deletes an **empty** directory |
| `removeAll(string path)` | `bool` | Recursively deletes a file or directory |
| `renamePath(string from, string to)` | `bool` | Renames or moves an entry |
| `copyFile(string from, string to, bool overwrite = true)` | `bool` | Copies a file; fails on an existing destination when `overwrite=false` |
| `copyDir(string from, string to)` | `bool` | Recursively copies a directory |
| `fileSize(string path)` | `int64` | File size in bytes; `-1` on failure |
| `listDir(string path)` | `List<string>` | Lists a directory as full paths |
| `listDirRecursive(string path)` | `List<string>` | Recursively lists every entry as full paths |
| `absolutePath(string path)` | `string` | Absolute path without resolving symlinks |
| `canonicalPath(string path)` | `string` | Canonical path, resolving symlinks and removing `.` / `..` |
| `joinPath(string a, string b)` | `string` | Joins two path pieces |
| `joinPath(string a, string b, string c)` | `string` | Joins three path pieces |
| `joinPath(string a, string b, string c, string d)` | `string` | Joins four path pieces |
| `parentPath(string path)` | `string` | Parent directory |
| `fileName(string path)` | `string` | File name including the extension |
| `fileExtension(string path)` | `string` | Extension including the dot; `""` when absent |
| `fileStem(string path)` | `string` | File name without the extension |

```vox
foreach (string entry; entry in system.listDir(".")) {
    Debug.log(entry);
}
int64 bytes = system.fileSize("data.bin");
```

These calls return `bool` for success and **do not throw**; on failure they quietly return `false` or `-1`. Check the result for operations that matter. `removeAll` deletes recursively, so verify the path first.

## 8. File Descriptors

| Function | Description |
|---|---|
| `openFile(string path, int flags = 0)` | Opens a file and returns a descriptor; `0` = read, `1` = write, `2` = read/write |
| `readFd(int fd, int size)` | Reads up to `size` bytes and returns them as a string |
| `closeFile(int fd)` | Closes a descriptor |

```vox
int fd = system.openFile("data.bin", 0);
if (fd >= 0) {
    string chunk = system.readFd(fd, 4096);
    Debug.log("read:", string(chunk.size()), "bytes");
    system.closeFile(fd);
}
```

This is a low-level interface: it offers reading but no corresponding write call. Prefer `Code.File` (`readBytes`, `write`, …) for everyday file access. Always call `closeFile` when done.

## 9. Standard I/O

| Function | Description |
|---|---|
| `writeStdout(string text)` | Writes to stdout and flushes immediately |
| `writeStderr(string text)` | Writes to stderr and flushes immediately |
| `readLine(string prompt = "")` | Prints the prompt, then reads one line from stdin |

```vox
string name = system.readLine("Your name: ");
system.writeStdout("Hello, " + name + "\n");
```

`readLine` blocks until the user presses Enter (or input ends); do not call it in a program without an interactive terminal. `writeStdout` / `writeStderr` do not append a newline.

## 10. Pitfalls

1. **Always qualify with `system.`**: names such as `isFile`, `copyFile` and `getEnv` clash easily with other modules.
2. **`chdir` is a process-wide side effect**: relative paths in `Code.File` change meaning after it; avoid it in library code.
3. **Pick the right clock**: use `monotonicMillis` for elapsed time and `nowMillis` for calendar timestamps.
4. **`exit` terminates immediately**: pending work is not finished; save data first.
5. **Filesystem calls swallow errors**: they return `false`, `-1` or an empty list; use `pathExists` when diagnosing.
6. **`removeAll` is dangerous**: a typo in the path can delete an entire tree. Print or assert the target first.
7. **`runCommand` is platform-dependent**: syntax, quoting, line endings and available tools differ by system; test on each platform or use the standard library instead.
8. **Sleep blocks**: for timers or concurrency, use `Code.asyncio` / `Code.thread` instead of sleeping in the main loop.
9. **`getArgs` excludes the program path**: use `Code.exePath()` or `getProgramName()` when you need the program itself.
