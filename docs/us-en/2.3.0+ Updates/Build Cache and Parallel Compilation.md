# Build Cache and Parallel Compilation

`vox run` / `vox build` keep intermediate files in `%TEMP%\vox_cache` by default. Environment
variables can change this.

## `VOX_CACHE_DIR`

Put module objects, PCH and split-build artifacts in a custom directory (e.g. a RAM disk or a
separate SSD):

```powershell
$env:VOX_CACHE_DIR="R:\vox_cache"
vox run .\VoxEngine\scripts\engine.v --hot
```

Notes:

- The directory is created automatically;
- The PCH is about 260MB; a RAM disk noticeably reduces cold-build time;
- Different projects can share one cache directory (module objects are content-hashed).

## `VOX_JOBS`

Maximum number of parallel compiler jobs for module chunks and app units during cold builds:

```powershell
$env:VOX_JOBS="8"
vox run .\VoxEngine\scripts\engine.v --hot
```

Default is `hardware_concurrency()` clamped to 2..8. It has little effect when hot reload only
recompiles a single object.

## Windows Defender

Adding these to exclusions avoids real-time scanning slowing down PCH/object I/O:

- the Vox compiler directory;
- the project directory;
- `VOX_CACHE_DIR` (or `%TEMP%\vox_cache`).

## Tips

- While iterating, edit only app `.v` files; touching `Lib/Code` recompiles the window module;
- Use `vox build` for releases and `vox run --hot` for development;
- Cold-build time is dominated by the window module TU (SDL3 / FreeType / ffmpeg / stb), not by
  the size of your app code.


## Module DLL and fullApp

- `vox run` prelinks `Lib/Code` modules into `vox_modules_<hash>.dll`; the app DLL links only its import library;
- Projects using Lua automatically fall back to the normal link path (MinGW cross-DLL global-state limitation); set `VOX_MODULE_DLL=0` to force it off;
- Small projects (≤16 top-level units) are compiled as a single app TU (`fullApp`) to avoid repeated PCH loads; `VOX_APP_FULL=1` forces it on.
