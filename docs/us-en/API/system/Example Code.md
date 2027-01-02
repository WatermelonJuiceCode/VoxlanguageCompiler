# system — Example Code

`Code.system` collects common operating-system tasks in one module: running commands, reading and writing environment variables, process and command-line information, machine details, time and sleeping, filesystem operations, and standard I/O. Everything is synchronous; most failures are reported as `false` / `-1` / an empty string or list instead of throwing. This page groups runnable examples by feature; see the [system API reference](system.md) for full signatures and semantics.

## Import

```vox
using Code;
using Code.system;
```

`Debug` comes from `Code`; always call the system APIs through the `system.` prefix (`isFile`, `copyFile`, `getEnv` and similar names clash easily with other modules, so do not drop the prefix). Every snippet below includes its own import and can be copied on its own. File snippets only work inside temporary directories created by the snippet and clean them up afterwards; make sure a same-named path does not contain your own data.

## Minimal Runnable Example

```vox
using Code;
using Code.system;

Debug.log("os:", system.getSystemType());
Debug.log("arch:", system.getArchitecture());
Debug.log("cpus:", string(system.getCpuCount()));
Debug.log("cwd:", system.getCwd());
Debug.log("separator:", system.systemSep);

int64 t0 = system.monotonicMillis();
system.sleepMs(10);
Debug.log("elapsed:", string(system.monotonicMillis() - t0), "ms");

string demoDir = system.joinPath(system.getTempDir(), "vox_system_mini_" + string(system.getPid()));
system.createDirs(demoDir);
Debug.log("dir exists:", string(system.isDirectory(demoDir)));
system.removeAll(demoDir);
```

## 1. Platform Constants

```vox
using Code;
using Code.system;

Debug.log("path separator:", system.systemSep);           // Windows: \ , Unix-like: /
Debug.log("path list separator:", system.systemPathsep);  // Windows: ; , Unix-like: :
Debug.log("line separator:", system.systemLinesep);       // Windows: \r\n , Unix-like: \n
Debug.log("os family:", system.systemName);               // nt or posix
```

These values are evaluated when the module loads and never change afterwards.

## 2. Environment Variables and Working Directory

### 2.1 Reading, Writing, Appending and Expanding

```vox
using Code;
using Code.system;

string key = "VOX_SYS_EXAMPLE";
system.setEnv(key, "first");
system.appendEnv(key, "second");        // defaults to the system PATH list separator; skips duplicates
system.prependEnv(key, "zero");         // inserts at the front; skips duplicates
system.addEnv(key, "third");            // alias of appendEnv
Debug.log("value:", system.getEnv(key));
Debug.log("has:", string(system.hasEnv(key)));
Debug.log("expanded:", system.expandEnv("%VOX_SYS_EXAMPLE%"));

system.removeEnv(key);                  // alias of unsetEnv
system.unsetEnv(key);
Debug.log("has after unset:", string(system.hasEnv(key)));
```

`setEnv` / `unsetEnv` affect the whole process, so only touch names you created. The `sep` parameter of `appendEnv` / `prependEnv` defaults to an empty string, which means the system PATH separator; pass an explicit `sep` to use a different delimiter.

### 2.2 All Environment Variables

`getAllEnv()` returns `Dict<string, string>`. A plain `foreach` yields the keys:

```vox
using Code;
using Code.system;

Dict<string, string> env = system.getAllEnv();
foreach (string name; name in env) {
    if (name == "PATH") {
        Debug.log("PATH length:", string(env[name].size()));
    }
}
Debug.log("environment entries:", string(env.size()));
```

### 2.3 Current Working Directory and Changing It

```vox
using Code;
using Code.system;

string original = system.getCwd();
Debug.log("cwd:", original);

if (system.chdir(system.getTempDir())) {
    Debug.log("after chdir:", system.getCwd());
    system.chdir(original);             // chdir affects the whole process; restore it right away
}
Debug.log("restored:", system.getCwd());
```

`chdir` changes the working directory of the whole process, so `Code.File` CWD-mode paths, `runCommand` and everything else are affected afterwards. Avoid calling it in library code.

## 3. Processes and the Command Line

```vox
using Code;
using Code.system;

Debug.log("pid:", string(system.getPid()), "ppid:", string(system.getParentPid()));
Debug.log("program:", system.getProgramName());     // argv[0], possibly a relative path
Debug.log("argc:", string(system.getArgCount()));   // excludes the program itself
foreach (string arg; arg in system.getArgs()) {
    Debug.log("arg:", arg);
}
```

`getArgs()` / `getArgCount()` do not include the program's own path. `getProgramName()` returns the `argv[0]` used at launch and is not guaranteed to be absolute; use `Code.exePath()` / `Code.exeDir()` when you need the program's own location.

### 3.1 Running Commands

```vox
using Code;
using Code.system;

// Runs through the system shell: cmd on Windows, /bin/sh on Unix-like systems; only simple commands here
string output = system.runCommand("echo vox");    // captures stdout only
Debug.log("output:", output);

string ignored = system.runCommand("echo hello"); // the return value of runCommand can be used as needed
int code = system.runCommandExitCode("echo done"); // output is discarded, only the exit code remains
Debug.log("exit code:", string(code), string(ignored.size()));
```

- `runCommand` returns **stdout only**; stderr is not included. Add `2>&1` to the command yourself if you need both.
- Commands run through the system shell, so quoting, wildcards, line endings and available tools vary by platform.
- Never splice untrusted input into a command string without escaping; that is a command-injection risk.
- `runCommandExitCode` returns the exit code (`0` usually means success) and provides no output.

### 3.2 Terminating the Process

`exit(int code)` terminates the whole process immediately and does not wait for pending work. Only call it when exiting is explicitly requested:

```vox
using Code;
using Code.system;

// Only exits when the command line explicitly contains --exit-now
if ("--exit-now" in system.getArgs()) {
    Debug.log("exiting by request");
    system.exit(0);
} else {
    Debug.log("not exiting (pass --exit-now to try it)");
}
```

Save your data before calling `exit`.

## 4. System Information

```vox
using Code;
using Code.system;

Debug.log("os:", system.getSystemType());       // windows / linux / macos / android / ios / unknown
Debug.log("arch:", system.getArchitecture());   // x86_64 / x86 / arm64 / arm / unknown
Debug.log("64-bit:", string(system.is64Bit()));

Debug.log("cpu:", string(system.getCpuCount()), "page size:", string(system.getPageSize()));
Debug.log("total memory:", string(system.getTotalMemory()));
Debug.log("available memory:", string(system.getAvailableMemory()));
Debug.log("used memory:", string(system.getUsedMemory()));

Debug.log("uptime ms:", string(system.getUptimeMs()));
Debug.log("boot time ms:", string(system.getBootTimeMs()));

Debug.log("host:", system.getHostName());
Debug.log("user:", system.getUserName());
Debug.log("home:", system.getHomeDir());
Debug.log("config dir:", system.getConfigDir());
Debug.log("temp dir:", system.getTempDir());
```

`getBootTimeMs()` and `getUsedMemory()` return `0` when the platform cannot provide the information. `getHomeDir()` / `getConfigDir()` / `getTempDir()` are handy for building user-level directory paths.

### 4.1 Display Information

```vox
using Code;
using Code.system;

Debug.log("primary:", string(system.getScreenWidth()), "x", string(system.getScreenHeight()));
Debug.log("work area:", string(system.getScreenWorkWidth()), "x", string(system.getScreenWorkHeight()));
Debug.log("screen count:", string(system.getScreenCount()));
Debug.log("scale:", string(system.getScreenScale()));    // 1.0 = 96 DPI
```

Without a graphical session or in a remote environment, the screen APIs may return `0` or default values.

### 4.2 Secure Random Bytes

```vox
using Code;
using Code.system;

int[] randomBytes = system.urandom(16);
string joined = "";
foreach (int b; b in randomBytes) {
    joined = joined + string(b) + " ";
}
Debug.log("random bytes:", joined);
```

`urandom(size)` returns `int[]` with one byte per entry. When storing them, use `File.writeBytes()` or a binary format; do not write these integers as text with `write()`.

## 5. Time and Sleeping

```vox
using Code;
using Code.system;

Debug.log("now ms:", string(system.nowMillis()));
Debug.log("now us:", string(system.nowMicros()));
Debug.log("now ns:", string(system.nowNanos()));

int64 startMs = system.monotonicMillis();
int64 startNs = system.monotonicNanos();
system.sleepMs(5);
system.sleepMicros(500);
Debug.log("elapsed ms:", string(system.monotonicMillis() - startMs));
Debug.log("elapsed ns:", string(system.monotonicNanos() - startNs));
```

`nowMillis` / `nowMicros` / `nowNanos` are wall-clock values and may jump when the system clock is adjusted. For elapsed time use the monotonic `monotonicMillis` / `monotonicNanos`. `sleepMs` / `sleepMicros` block the current thread and do not yield to other Vox work.

## 6. Filesystem

Every function reports success through its return value and never throws: failures return `false`, `-1` (for `fileSize`), or an empty list. Check the result for operations that matter.

### 6.1 Creating Directories, Writing Data, Querying and Listing

```vox
using Code;
using Code.system;

// Use only a brand-new directory under the system temp directory, named with the pid and a timestamp
string base = system.joinPath(
    system.getTempDir(),
    "vox_system_example_" + string(system.getPid()) + "_" + string(system.nowMillis())
);
system.createDirs(base);                 // recursively creates base and any missing parents
string dataDir = system.joinPath(base, "data");            // joinPath with two arguments
system.createDir(dataDir);               // single-level directory: base already exists

string nested = system.joinPath(base, "data", "nested");   // joinPath with three arguments
system.createDirs(nested);

string dataFile = system.joinPath(base, "data", "nested", "data.txt");  // joinPath with four arguments
File data = new File(dataFile);
data.write("alpha\nbeta\n");

Debug.log("path exists:", string(system.pathExists(dataFile)));
Debug.log("is file:", string(system.isFile(dataFile)));
Debug.log("is dir:", string(system.isDirectory(nested)));
Debug.log("size:", string(system.fileSize(dataFile)));

foreach (string entry; entry in system.listDir(dataDir)) {
    Debug.log("entry:", entry);
}
foreach (string entry; entry in system.listDirRecursive(dataDir)) {
    Debug.log("recursive:", entry);
}
```

`createDir` creates one level (the parent must exist); `createDirs` works like `mkdir -p`. `listDir` lists direct children, `listDirRecursive` lists every entry recursively, and both return full paths. `fileSize` returns `int64` and `-1` on failure.

### 6.2 Path Extraction and Normalization

```vox
using Code;
using Code.system;

string base = system.joinPath(system.getTempDir(), "vox_system_paths_" + string(system.getPid()));
system.createDirs(system.joinPath(base, "data"));
string file = system.joinPath(base, "data", "report.tar.gz");
File f = new File(file);
f.write("demo");

Debug.log("absolute:", system.absolutePath(file));
Debug.log("canonical:", system.canonicalPath(file));
Debug.log("parent:", system.parentPath(file));
Debug.log("fileName:", system.fileName(file));             // report.tar.gz
Debug.log("extension:", system.fileExtension(file));       // .gz
Debug.log("stem:", system.fileStem(file));                 // report.tar

system.removeAll(base);
```

`absolutePath` only turns a relative path into an absolute one and does not resolve symlinks; `canonicalPath` resolves symlinks and removes `.` / `..`. The file used here was created by the example itself.

### 6.3 Copying, Renaming and Deleting

```vox
using Code;
using Code.system;

string base = system.joinPath(system.getTempDir(), "vox_system_ops_" + string(system.getPid()));
system.createDirs(system.joinPath(base, "src"));
string original = system.joinPath(base, "src", "a.txt");
File f = new File(original);
f.write("one");

string copy1 = system.joinPath(base, "copy1.txt");
Debug.log("copy:", string(system.copyFile(original, copy1)));           // overwrite defaults to true
string copy2 = system.joinPath(base, "copy2.txt");
Debug.log("copy without overwrite:", string(system.copyFile(copy1, copy2, false)));
string renamed = system.joinPath(base, "renamed.txt");
Debug.log("rename:", string(system.renamePath(copy1, renamed)));

string srcDir = system.joinPath(base, "src");
string destDir = system.joinPath(base, "src_copy");
Debug.log("copy dir:", string(system.copyDir(srcDir, destDir)));

string emptyDir = system.joinPath(base, "empty");
system.createDir(emptyDir);
Debug.log("remove empty dir:", string(system.removeDir(emptyDir)));    // only removes an empty directory
Debug.log("remove file:", string(system.removeFile(renamed)));

// Recursively delete the whole directory created by this example under the temp directory; verify the path first
system.removeAll(base);
```

- `removeFile` deletes a regular file; `removeDir` only deletes an **empty** directory; `removeAll` deletes a file or directory recursively.
- `copyFile(src, to, overwrite = true)` fails when `overwrite = false` and the destination exists.
- `removeAll` is dangerous: a wrong path can delete a whole tree. Only hand it a directory like the one in this example, named with a pid and timestamp.
- Prefer `Code.File` for everyday text I/O; the `system` filesystem functions are lower-level operations that report success with a `bool`.

## 7. File Descriptors

```vox
using Code;
using Code.system;

string fdFile = system.joinPath(system.getTempDir(), "vox_system_fd_" + string(system.getPid()) + ".bin");
File f = new File(fdFile);
f.write("hello fd");

int fd = system.openFile(fdFile, 0);     // 0 = read-only, 1 = write, 2 = read/write
if (fd >= 0) {
    Debug.log("first:", system.readFd(fd, 3));   // reads at most 3 bytes
    Debug.log("rest:", system.readFd(fd, 64));
    system.closeFile(fd);                // always close a descriptor you opened
}
f.remove();
```

This is a low-level interface: it only offers reading, with no matching write call. For everyday file access use `Code.File`; use these mostly for special cases.

## 8. Standard I/O

```vox
using Code;
using Code.system;

system.writeStdout("stdout line\n");   // flushes immediately; adds no newline
system.writeStderr("stderr line\n");

// readLine blocks until the user presses Enter (or input ends); only call it with an interactive terminal
string answer = system.readLine("Your name: ");
system.writeStdout("Hello, " + answer + "\n");
```

`writeStdout` / `writeStderr` do not add a newline. `readLine` prints the prompt and then reads one line from standard input; do not call it in a program without an interactive terminal.

## Summary

**Typical workflow**:

- At startup, identify the platform with `getSystemType()` / `getArchitecture()` / `is64Bit()`, and build user-level or temporary paths with `getHomeDir()`, `getConfigDir()`, `getTempDir()` plus `joinPath`.
- Environment variables: read with `hasEnv` / `getEnv`, set with `setEnv`, and restore with `unsetEnv` when done. `chdir` has process-wide side effects, so avoid it unless necessary and restore the original directory afterwards.
- Filesystem tasks: check with `pathExists` / `isFile` / `isDirectory` → create with `createDir` (parent must exist) or `createDirs` → use `Code.File` for ordinary reading/writing → clean up files with `removeFile`, empty directories with `removeDir`, and only a whole temporary tree with `removeAll`.
- Measure with `monotonicMillis` / `monotonicNanos`, record dates with `nowMillis`, and wait with `sleepMs` / `sleepMicros`.
- Run external commands with `runCommand` to get stdout or `runCommandExitCode` to get the exit code; both go through the system shell, so watch out for platform differences and injection risks.

**Choosing the right call**:

- `appendEnv` / `prependEnv` add to an existing variable; `addEnv` is an alias of `appendEnv`, `removeEnv` an alias of `unsetEnv`; `expandEnv` expands `%VAR%`, `$VAR` and `${VAR}` placeholders.
- `createDir` creates one level, `createDirs` is recursive; `removeDir` only deletes empty directories, `removeAll` is recursive.
- `absolutePath` does not resolve symlinks; `canonicalPath` resolves them and folds `.` / `..`.
- `listDir` lists direct children and `listDirRecursive` lists everything recursively; both return full paths.
- `runCommand` gives you output, `runCommandExitCode` only the code; `getArgs` excludes the program itself.
- `openFile` / `readFd` / `closeFile` are low-level read-only calls; use `Code.File` for everyday text and byte access.

**Notes and platform limitations**:

1. Always qualify calls with `system.` to avoid clashes with `isFile`, `copyFile`, `getEnv` and similar names.
2. `setEnv` / `unsetEnv` / `chdir` affect the whole process; library code should not change them casually.
3. Filesystem functions do not throw on failure; they return `false`, `-1` or an empty list. Check the result, and use `pathExists` when diagnosing.
4. `removeAll` is recursive and dangerous; verify the path before calling it and never pass unvalidated user input.
5. `runCommand` runs through `cmd` (Windows) or `/bin/sh` (Unix-like), so syntax, quoting and line endings vary by platform. It captures stdout only; never splice unescaped user input into the command.
6. `sleepMs` / `sleepMicros` block the current thread; consider `Code.asyncio` / `Code.thread` for timers or concurrency.
7. `exit` terminates immediately without waiting for pending work; save your data first.
8. Platform-dependent readings (memory, boot time, display size/count/scale) may be `0` when the capability is unavailable. `getSystemType()` returns `unknown` when unrecognized; `systemName` is `nt` or `posix`.
9. `getArgs` / `getArgCount` exclude the program's own path; use `getProgramName()` or `Code.exePath()` for the program itself.
10. A file descriptor must be closed with `closeFile`; this API group only provides reading, not writing.
