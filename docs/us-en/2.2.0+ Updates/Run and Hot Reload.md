# Run and Hot Reload

> Since 2.5.0 there is statement-level incremental hot reload; see [Statement-Level Hot Reload](../2.5.0+%20Updates/Statement-Level%20Hot%20Reload.md).

Starting with 2.2.0, `vox run` and `vox build` have clearer responsibilities:

```text
vox run    daily development, debugging, fast iteration
vox build  final build, distributable program
```

---

## vox run

```powershell
vox run test.v
```

Use this while actively writing code. It does not leave intermediate files in your project directory. Build artifacts go to the system temp directory:

```text
%TEMP%\vox_cache\run\_shared\
```

Your project directory only contains source files:

```text
test.v
```

### Common options

```powershell
vox run test.v -d              # debug build: skip extra optimization and packaging
vox run test.v --nowarning     # suppress warnings
vox run test.v -v              # verbose build logs
vox run test.v -O              # enable optimization
```

`-d` is the usual choice during development. It compiles faster and is easier to debug.

---

## vox build

```powershell
vox build test.v
```

Produces a complete, standalone executable. Use `vox build` for releases and for programs you send to other people. Do not distribute the output of `vox run`.

A pure Vox file can be built directly:

```powershell
vox build hello.v
```

Bundling resources:

```powershell
vox build game.v --folder assets
vox build game.v --file config.json
```

---

## Hot reload: vox run --hot

```powershell
vox run test.v --hot
```

`--hot` starts a persistent runner. When you edit the source, the compiler rebuilds the program and the runner loads the new version automatically.

Flow:

```text
first run      compile and start the runner
edit source    rebuild automatically
DLL updated    runner loads the new version automatically
```

The runner shares the current console. It does not open an extra CMD window.

### When reload happens

Hot reload happens after the current `vox_user_main` returns.

Console program:

```text
program finishes -> runner checks for a new build -> runs it again if available
```

Window program:

```text
window closes -> runner checks for a new build -> opens the new version if available
```

It does not forcibly interrupt a running window main loop. Close the current window to pick up the new version.

### Exit

Press `Ctrl+C` in the terminal running `vox run --hot`. The compiler and the runner exit together, with no background process left behind.

---

## Why the first run is slow

The first run has to prepare:

- standard-library module objects;
- module header cache;
- program build cache.

The first run is therefore usually much slower than later runs. After that, changing only `main` or top-level code is typically much faster.

The compiler maintains these caches automatically. No extra command is required.

If the cache is damaged or you want a clean start:

```powershell
vox clean
```

Then run again.

---

## Recommended workflow

During development:

```powershell
vox run test.v --hot
```

Edit, save, and wait for the automatic reload.

For release:

```powershell
vox build test.v
```

This produces the final executable.

---

## Common questions

### There is no exe or dll in my project directory

That is expected. `vox run` keeps its artifacts in the temp directory. The project directory only keeps source files.

### My code changed but nothing reloaded

Make sure the program has returned:

- for a console program, has it finished running?
- for a window program, has the window been closed?
- does the terminal still show `[vox hot] watching ...`?

### The first build is still slow

The first build has to create the caches. This is expected. Later iterations reuse them.

### How do I clear all caches?

```powershell
vox clean
```

This clears build caches only. It does not delete source files.
