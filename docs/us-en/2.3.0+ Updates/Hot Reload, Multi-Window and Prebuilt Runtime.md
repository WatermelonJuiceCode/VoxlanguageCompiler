# Hot Reload, Multi-Window and Prebuilt Runtime

2.3.0 fixes module initialization, window resizing and multi-window behavior for `vox run --hot`, and adds a prebuilt Code runtime cache.

## Real hot reload

`vox run xxx.v --hot` now:

1. compiles modules and the app body into an app DLL;
2. loads it with the runner and calls `vox_user_main`;
3. rebuilds and reloads the DLL when source changes, without terminating the window process.

Module-level and private top-level globals are no longer initialized in `DllMain`. They are generated into `__vox_init_ns_*()` and called from `main` at runtime.

The original style below can therefore hot reload directly:

```vox
private window.Window settingsCanvas = window.init(title="Settings", resizable=false);
settingsCanvas.hide();
```

Globals keep their original declaration location and type. The compiler stores them, initializes them from `main` in import order, and moves top-level statements such as `settingsCanvas.hide()` into the module initializer.

## Multi-window

A new window automatically searches for a free position that does not overlap existing windows. Maximized/fullscreen windows are not treated as occupied space, so a new window appears above them. When no free space exists, windows are offset from the top-left of the usable area by id.

```vox
using Code;
using Code.window;

window.Window main = window.init(title="Main", width=800, height=600);
window.Window tools = window.init(title="Tools", width=400, height=300);

while (true) {
    if (window.message(window.QUIT, main)) break;

    main.fill(window.RGB(25, 25, 25));
    tools.fill(window.RGB(40, 40, 40));

    main.update();
    tools.update();
}
```

Set an explicit position when needed:

```vox
tools.setPosition(900, 100);
```

Notes:

- every window must call `update()` separately;
- pass the corresponding window handle to `window.message`;
- close one window with `canvas.quit()`; `window.quit()` closes all windows;
- multi-window rendering uses the software renderer to avoid losing the GL context during DLL hot reload.

## Resize flicker

Window resize fixes:

- only handle `SDL_EVENT_WINDOW_PIXEL_SIZE_CHANGED`, not `WINDOW_RESIZED` as well, which previously rebuilt the texture twice;
- `resizeBuffer` keeps the overlapping area of the old buffer and fills the new edges, avoiding a full black frame during resize;
- return immediately when the size did not change.

## Prebuilt Code runtime

Cold builds no longer recompile window, SDL, stb, and other modules.

Prebuilt artifacts:

```text
Lib/Code/prebuilt/
  modules/*.o          # module objects, named by content hash
  vox_runtime_pch.hpp  # runtime-only PCH
  vox_runtime_pch.hpp.gch
  manifest.json
```

The installer bundles the whole `Lib/Code/prebuilt` directory. On a cold start:

- module object hits reduce `modbuild` to about 0.01 s;
- the runtime PCH is used for app unity compilation;
- measured cold start is about 4 s, about 0.15 s after cache hits.

### Regenerating prebuilt artifacts

After changing `Lib/Code/**`, `vox_runtime.h`, or window headers, regenerate:

```powershell
.\scripts\build-prebuilt-runtime.ps1
```

The script recompiles Code modules with the current compiler, then rebuilds the runtime PCH and `manifest.json`.

### Compatibility

- existing global windows, images, fonts, and buttons need no changes;
- multi-window placement follows the OS default; use `setPosition` for a fixed position;
- after changing `vox_runtime.h` or window headers, regenerate prebuilt artifacts or the build falls back to on-the-fly compilation.
