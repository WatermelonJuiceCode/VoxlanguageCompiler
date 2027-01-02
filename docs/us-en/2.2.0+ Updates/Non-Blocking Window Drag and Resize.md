# Non-Blocking Window Drag & Resize

Before 2.2.0, `window` used the native Windows title bar. Holding the title bar or border let Windows enter its modal move/size loop:

- the `while` loop stopped;
- game logic, animation and timers paused;
- the window appeared “not responding”;
- force-killing it commonly produced exit code `-805306369` (`0xCFFFFFFF`).

`async` / `await` cannot fix this: it only starts background work, while the modal loop blocks the window-owning thread itself.

## Current Behaviour

Non-blocking drag and resize are enabled by default on Windows:

```vox
window.Window canvas = window.init(800, 600, "Game");

while (!canvas.shouldClose()) {
    canvas.fill(window.RGB(30, 30, 30));

    // Still runs while the native window is dragged/resized
    updateGame();
    drawGame(canvas);

    canvas.update();
}
```

The native title bar and border still look the same, but dragging/resizing is applied from `voxWindowFor.h` every frame instead of entering the Windows modal loop.

## API

```vox
canvas.setNonBlockingFrame(true);   // default
canvas.setNonBlockingFrame(false);  // restore native blocking behaviour

bool dragging = canvas.isDragging();
bool resizing = canvas.isResizing();
```

| Method | Description |
|---|---|
| `setNonBlockingFrame(bool)` | Enable/disable non-blocking native drag & resize |
| `isDragging()` | Whether the window is currently being dragged |
| `isResizing()` | Whether the window is currently being resized |

## Implementation

On Windows the window procedure is subclassed and intercepts:

```text
WM_NCLBUTTONDOWN
  HTCAPTION / HTLEFT / HTRIGHT / HTTOP / HTTOPLEFT / ...
```

Instead of forwarding to `DefWindowProc` (which enters the modal loop), the runtime records:

- the initial mouse screen position;
- the initial window rectangle;
- the drag/resize mode.

Each frame, before drawing, the runtime queries the cursor and applies the move/resize using `SetWindowPos`; the back-buffer is resized before the frame is drawn, avoiding a black flash during resizing.

## Notes

1. Windows uses a custom window procedure; Linux X11 detects dragging and resizing via SDL global-mouse/window-position polling (with live XTranslateCoordinates/XGetGeometry geometry) and supports basic snapping. Verified under Xvfb + Openbox: native titlebar drag reported `isDragging()` true then false and snapped a 320x200 window to 640x800 on the left edge; native border resize reported `isResizing()` true then false and changed width 320→440. macOS reuses the SDL path but is not yet hardware-verified.
2. Basic edge snapping is supported: top maximizes, left/right take half the monitor, and corners take quarters; Windows 11 Snap Layouts and snap previews are not included.
3. Minimum window size is `160 x 100`.
4. Native maximize/minimize/close and title-bar double-click messages are still forwarded.
5. `Panel` drag/resize was already custom per-frame and was not affected by the native modal loop; this change fixes the **OS window itself**.

## Relationship to async/await

`async` / `await` is suitable for loading, AI, networking and other background work, but do not use it to call `Window` / `canvas` directly:

- SDL window and renderer are thread-affine;
- window events must be handled by the owning thread;
- this fix keeps the game loop single-threaded.

If UI and game logic need true parallelism later, use a dedicated window thread plus a separate game thread.
