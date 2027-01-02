# Vox Compiler Environment Variables

This page lists the environment variables read by the Vox **2.5.0** compiler process (`vox.exe` / `vox-linux` / `vox-macos`), plus internal variables that the compiler sets and reads for hot reload, error reporting and the runtime.

`vox.config` is a configuration file, not an environment variable. In a Vox program, `Code.system.getEnv(...)`, `hasEnv(...)` and `expandEnv(...)` can read arbitrary variable names; this page only lists names with a fixed meaning **inside the compiler itself**.

> **Boolean conventions**: unless stated otherwise, an “enabled when present” switch only checks whether the variable exists (`getenv(...) != nullptr`); it does not parse `true` / `false`. Setting it to `0`, an empty string or any text still counts as enabled. Remove the variable to disable it (PowerShell: `Remove-Item Env:Name`; bash: `unset NAME`).
>
> The environment is read from the process that starts the compiler. A running `vox run --hot` watcher will not pick up changes made in another terminal.

## 1. Common Configuration and Diagnostics

| Variable | Value | Effect |
|---|---|---|
| `VOX_CACHE_DIR` | Non-empty path | Override the compiler cache root. Default is `vox_cache` under the system temporary directory (usually `%TEMP%\vox_cache` on Windows). It stores module objects, PCHs, Windows resource cache, split/hot artifacts and the hot runner. An absolute path is recommended. |
| `VOX_SPLIT_DIR` | Non-empty path | Directory for split builds and `--hot` artifacts. `vox run --hot` sets it to `<VOX_CACHE_DIR>/run/_shared` automatically; other split builds fall back to the source file's directory when unset. |
| `VOX_JOBS` | Positive integer | Maximum number of worker threads when compiling module/app units in parallel. An empty, non-positive or unset value falls back to `hardware_concurrency()` clamped to 2..8. |
| `VOX_TIMING` | Non-empty and first character not `0` | Print `[timing]` lines to stderr (lex, parse, type check, codegen, module build, helper compile, link, hot compile, etc.). `0` or an empty value disables it; other values, including `false`, enable it. |
| `VOX_KEEP_TMP` | Present enables | Keep the temporary generated C++ source after compilation for inspection. Other temporary files are still cleaned up. |
| `VOX_NO_PCH` | Present enables | Disable the module PCH used by the normal single-translation-unit path; mainly for diagnosing PCH issues. Hot helpers do not use a prefix PCH by default anymore. |
| `VOX_HOT_USE_PCH` | Present enables | Let hot-reload helper units use/generate the `vox_app_prefix.hpp.gch` prefix PCH. Off by default: on this machine direct compilation is faster than loading a ~200 MB PCH. Only try this for projects with very large module sets. |
| `PATH` | OS path list | When `vox.config` does not specify a compiler, the compiler searches `PATH` for `g++`, `clang++` and `c++`; extension tools such as `curl`/`tar` also use it. On Windows, `vox run` additionally prepends runtime vendor DLL directories to PATH for the launched program. |

### Examples

PowerShell:

```powershell
$env:VOX_CACHE_DIR = "D:\vox_cache"
$env:VOX_JOBS = "8"
$env:VOX_TIMING = "1"
vox run app.v --hot

Remove-Item Env:VOX_TIMING
```

bash:

```bash
VOX_CACHE_DIR="$HOME/.cache/vox" VOX_JOBS=8 VOX_TIMING=1 vox run app.v --hot
```

## 2. Split Build and Hot Reload Tuning

These variables affect the compiler's split/hot paths; ordinary use rarely needs them.

| Variable | Value | Effect |
|---|---|---|
| `VOX_MODULE_OBJECTS` | Present enables | Enable split module-object builds: generate and reuse object caches for `vox_modules.cpp` / `vox_app.cpp` and relatives. `vox run --hot` sets this automatically. |
| `VOX_MODULE_DLL` | Only `"1"` | In split DLL builds, compile modules as a separate DLL + import library to reduce link work when app code changes. Any other value does not enable it; ignored when Lua modules are included. |
| `VOX_DUMP_SPLIT` | Present enables | Debug aid: write generated split sources (`vox_modules.*`, `vox_app.*`, etc.) into the split directory (for hot runs, `VOX_SPLIT_DIR`). |
| `VOX_APP_FULL` | Present enables | Force `vox run --hot` into the fullApp single-translation-unit path and disable statement-level helper splitting. The compiler also sets it automatically when it sees `class`, `struct`, `Exception`, `Dynamic`, `Signal`, `Reactive`, `Task`/coroutines or other constructs that require whole-app compilation. |
| `VOX_NO_FULL_APP` | Present enables | Forbid automatic fullApp and force the split app-unit path (debugging). In the app DLL fullApp decision it takes precedence over `VOX_APP_FULL`; if both are set, statement-level helper splitting is still disabled by `VOX_APP_FULL`. |
| `VOX_NO_APP_UNITY` | Present enables | Disable app-level unity merging (advanced debugging). In small, non-Lua projects with 1..16 app units this routes to the fullApp single-TU path; if `VOX_NO_FULL_APP` is also set, individual app-unit objects are kept. |

### First Compile Time

In older versions, the first `vox run --hot` build generated a ~200 MB prefix PCH. The current version compiles statement helpers directly from the prefix header by default; the prefix PCH is only used with `VOX_HOT_USE_PCH`. Isolated-cache measurements on this machine (small program importing `Code.time` with a `foreach (i in range(1000))` loop):

- Cold first compile: about 14.9 s -> **about 6.1 s**
- Hot rebuild after editing the split loop: about 5.7 s -> **about 2.6 s**

Actual times depend on project size, module count, antivirus/real-time scanning and cache location. Point `VOX_CACHE_DIR` to a faster SSD or RAM disk if needed.

## 3. Internal Variables Set by the Compiler

The compiler or hot-reload host sets these automatically; normally **do not change them by hand**. They are listed so names in logs and generated launch scripts are understandable.

| Variable | Set by / platform | Effect |
|---|---|---|
| `VOX_HOT` | `vox run --hot` sets `"1"` | Marks the build as hot-reload mode. The compiler enables hot paths from it; the hot host checks that its value is `1`. |
| `VOX_RUN_MODE` | Compiler during hot reload, set to `"1"` | Enable split DLL run mode (generates `vox_app_prefix`, app units, `vox_app.manifest`, etc.). |
| `VOX_HOT_CHILD` | Compiler temporarily sets `"1"` during automatic rebuilds | Marks an internal hot-reload rebuild call, so no second watch loop starts and duplicate output is suppressed. |
| `VOX_HOT_HOLD` | Hot host (Windows / Linux / macOS); compiler sets `"1"` (GUI) or `"0"` (console) | Whether the hot host stays alive after main returns to wait for a new shared library: `1` polls the manifest, `0` exits immediately. |
| `VOX_HOT_LOG` | Compiler | Path to the hot host event log (usually `<VOX_SPLIT_DIR>/hot.log`) recording `start`, `load`, `run`, `reload`, `exit`, etc. |
| `VOX_PARENT_PID` | Compiler (Windows and Linux/macOS) | Passed to the hot runner; the Windows host monitors it continuously and the POSIX host checks it while waiting for reload; the host exits when the parent compiler disappears. |
| `VOX_APP_DLL` | Compiler (all hot hosts) | Path of the current app shared library to load in the hot host (`.dll` on Windows, `.so` on Linux, `.dylib` on macOS). |
| `VOX_APP_MANIFEST` | Compiler (all hot hosts) | Manifest recording the current app shared-library path; the hot host watches its modification time to detect a new version. |
| `VOX_APP_DIR` | Windows compiler | Directory passed to `SetDllDirectoryA` by the hot host. |
| `VOX_DLL_PATH` | Windows compiler | DLL search path list passed to the hot runner, which prepends it to PATH. |
| `VOX_GLOBAL_ERROR_LOG` | Windows hot host before loading a DLL | Temporary error log path. Exceptions from global initialization are written to this file and read back by the host if the DLL fails to load. |
| `VOX_POINT_CHECK_REPORT` | Report path set by `vox run --point-check` | When present, the runtime installs native pointer-crash handlers (Windows vectored exception handler, Unix signal handler) and appends `PointCheckException` tracebacks to this file. |
| `VOX_MAIN_SOURCE` | Set by the generated program at startup | Stores the main `.vox` source path for runtime asset resolution and traceback source display. |

## 4. Related Non-Compiler Variables

| Variable | Effect |
|---|---|
| `VOX_AUDIO_DEBUG` | Present enables audio debug output from `Code.window`: frame counts, queue status and asset-resolution paths on stderr. This belongs to the window/audio runtime, not a compiler option. |
| `USERPROFILE` (Windows) / `HOME` (Unix) | Home directory used by `Code.system.homeDir()` and similar APIs; unrelated to compiler cache. |
| `APPDATA` (Windows) / `XDG_CONFIG_HOME` (Unix, fallback `~/.config`) | Config directory used by `Code.system.configDir()` and similar APIs. |
| System temp variables (usually `TEMP` / `TMP` on Windows) | Determine the default compiler cache root when `VOX_CACHE_DIR` is not set. |

> `Code.system.getEnv` / `expandEnv` / `getAllEnv` and similar APIs can read any name from the process environment, not just the table above.

## 5. Source Cross-check

The tables are based on the current compiler sources' `getenv` / `GetEnvironmentVariableW` calls and read sites in `vox_runtime.h` and `Code.window`. If a new environment variable is added, update this page and the [中文版](../zh-cn/环境变量.md) as well.
