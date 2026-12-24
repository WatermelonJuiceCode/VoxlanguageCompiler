# CLI Builds, Developer Lists and Diagnostic Names (2.4.1)

2.4.1 changes the default optimization for `vox build`, adds team support to developer metadata, and continues improving the CLI and diagnostics.

## `vox build` enables O2 by default

```powershell
vox build main.v
```

`vox build` now compiles the generated C++ with `-O2` by default before producing the target executable. `-O`, `--op`, `-O2` and `--O2` are still accepted.

`vox run` still defaults to O0 for fast iteration; use `vox run main.v -O` when optimization is needed. The verbose modes for `vox run -v` remain available:

```powershell
vox run main.v -v
vox run main.v -v source
vox run main.v -v ast
vox run main.v -v c
vox run main.v -v all
```

## Team developer lists

`vox config developers` now accepts multiple names, whether comma-separated, quoted, bracketed or passed as multiple arguments:

```powershell
vox config developers WatermelonCode, People
vox config developers "[WatermelonCode, People]"
vox config developers "WatermelonCode, People"
vox config developers WatermelonCode People
```

Both writing and reading use a comma-separated list:

```powershell
vox config developers
# WatermelonCode, People
```

`vox build --dev` accepts multiple developers too:

```powershell
vox build main.v --dev "WatermelonCode, People"
vox build main.v --dev WatermelonCode, People
vox build main.v --dev WatermelonCode --dev People
```

The names are written to the Windows executable version information (`Comments`); a `vox.json` created from config also puts every name into the `Developers` array.

## `vox run` option cleanup

- `-w` / `--window` is no longer a `vox run` option; it belongs to `vox build` (`vox build --window`).
- `-k` / `--keepgoing` only applies to `vox run`.
- The `vox run -v` mode subcommands `source`, `ast`, `c` and `all` remain available.

## Diagnostic names

Compiler diagnostics now use Vox-facing names instead of generated internal names such as `vox_mod_...` and `vox_g_...`. For example:

```vox
using Code;
using Code.window;
window.Window w = window.init(unknowName=123);
```

now reports:

```text
ArgumentException: no matching overload for 'window.init' with the supplied arguments
```

instead of `vox_mod_Code_window.init`. Imported types in diagnostics are also shown as `window.Window` rather than internal names.

`vox --version` prints `2.4.1`.
