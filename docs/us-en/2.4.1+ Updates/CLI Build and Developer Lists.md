# CLI Builds, Developer Lists and Diagnostic Names (2.4.1)

2.4.1 refines the O2 option for `vox build`, adds team support to developer metadata, and continues improving the CLI and diagnostics.

## The `vox build` O2 option

```powershell
vox build main.v        # normal build (O0)
vox build main.v -O     # opt into O2
```

Pass `-O`, `--op`, `-O2` or `--O2` explicitly when optimization is needed. Starting with 2.5.0, `vox build` no longer enables O2 by default and uses the same normal flags as `vox run`; no `-O2` is used without an optimization option.

`vox run` defaults to O0 for fast iteration; use `vox run main.v -O` when optimization is needed. The verbose modes for `vox run -v` remain available:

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


## Cross-platform build metadata

Project metadata from `vox.json` (or `--company/--url/--icon/--version/--note/--dev`) travels with `vox build` outputs:

- **Every target executable** embeds a portable text record:
  `VOX_BUILD_METADATA_V1|{"schema":"vox.build.metadata.v1","name":...,"version":...,"companyName":...,"companyUrl":...,"note":...,"icon":...,"targetSystem":...,"developers":[...]}`
  It lives in read-only data and can be found with `strings`; it does not depend on `.desktop`, `Info.plist`, or Windows resources.
- **Windows exe** also has PE `VERSIONINFO` (`ProductName`, `CompanyName`, `FileVersion`, `FileDescription`, `Comments`, etc.) and an icon. Native Windows builds use MinGW `windres`; Linux/macOS-host Windows cross builds now fall back to Zig's built-in `zig rc`, so version/company/developer/icon metadata is not lost when the host changes.
- **Linux `--gui`** additionally writes a `.desktop` with `Name`, `Comment`, `Version`, `Exec` and `Icon`. Plain ELF has no standard OS file-property version fields, but the portable record is still in the ELF.
- **macOS `--gui`** additionally creates an `.app` with `Info.plist` (`CFBundleName`, `CFBundleIdentifier`, versions, icon, etc.) and copies `SDL3.framework`; plain Mach-O still contains the portable record.

Note: ELF/Mach-O do not have Windows-style built-in file-property version fields; the portable record is the cross-platform common denominator, while GUI bundles use each OS's package/resource format.

Verified: native Windows-host and Linux-host cross-built Windows exes both carry PE VersionInfo and the portable record (`ProductName=VoxMetaDemo`, `CompanyName=Acme Labs`, `FileVersion=2.3.4`, `Comments=Alice, Bob`, etc. on Windows); Windows-host cross-built Linux GUI ELF + `.desktop` and the ELF portable record also passed.
