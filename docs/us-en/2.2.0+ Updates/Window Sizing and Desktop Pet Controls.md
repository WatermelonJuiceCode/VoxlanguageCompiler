# Window Sizing and Desktop Pet Controls

2.2.0 completes live window size reading, runtime resizing, and a set of low-level controls for desktop pets and borderless tools.

## 1. Live Size

Previously:

```vox
public int getWidth() { return self.width; }
```

`self.width` was only assigned at creation, so native resizing still returned 800 / 600.

Now:

```vox
Debug.log(canvas.getWidth(), canvas.getHeight());
canvas.setSize(1000, 700);
Debug.log(canvas.getWidth(), canvas.getHeight());
```

```text
800 600
1000 700
```

`getWidth()` / `getHeight()` query the native window every call, so they update immediately when the user resizes.

## 2. setSize

```vox
canvas.setSize(1000, 700);
```

Updates both the native window and the internal pixel buffer.

## 3. Window Chrome

```vox
canvas.setTitleBarVisible(false);  // hide the title bar
canvas.setBordered(false);         // hide the whole frame
canvas.setAlwaysOnTop(true);       // keep above normal windows
canvas.setOpacity(0.85);           // 85% opaque
canvas.setResizable(false);        // disable user resizing
canvas.setSkipTaskbar(true);       // hide taskbar button (Windows)
canvas.setClickThrough(true);      // mouse click-through (Windows)
canvas.setCloseOnEscape(true);     // Escape-to-close (enabled by default)
```

| Method | Description |
|---|---|
| `setTitleBarVisible(bool)` | Show/hide the native title bar |
| `setBordered(bool)` | Show/hide the window frame |
| `setAlwaysOnTop(bool)` | Keep the window on top |
| `setOpacity(double)` | 0.0–1.0 opacity |
| `setResizable(bool)` | Allow/disable user resizing |
| `setSkipTaskbar(bool)` | Hide the taskbar button (Windows) |
| `setClickThrough(bool)` | Mouse click-through (Windows) |
| `setCloseOnEscape(bool)` | Escape-to-close (enabled by default) |

## 4. Hide but Keep Alive

```vox
canvas.hide();
Debug.log(canvas.isHidden());   // true
canvas.show();
```

The window is only invisible; the object, pixel buffer and handle stay alive.

## 5. system Display Information

```vox
using Code;
using Code.system;

Debug.log(system.getScreenWidth(), system.getScreenHeight());
Debug.log(system.getScreenWorkWidth(), system.getScreenWorkHeight());
Debug.log(system.getScreenCount(), system.getScreenScale());
```

| Function | Returns | Description |
|---|---|---|
| `getScreenWidth()` | `int` | Primary display width in pixels |
| `getScreenHeight()` | `int` | Primary display height in pixels |
| `getScreenWorkWidth()` | `int` | Usable desktop width (excluding taskbar) |
| `getScreenWorkHeight()` | `int` | Usable desktop height (excluding taskbar) |
| `getScreenCount()` | `int` | Number of connected displays |
| `getScreenScale()` | `double` | Primary display scale factor (1.0 = 96 DPI) |

## 6. Desktop Pet Example

```vox
using Code;
using Code.window.*;
using Code.window;
using Code.system;

Window pet = new Window(320, 320, "Vox Pet");
pet.setBordered(false);
pet.setAlwaysOnTop(true);
pet.setSkipTaskbar(true);
pet.setOpacity(0.95);
pet.setCloseOnEscape(true);

int y = system.getScreenWorkHeight() - 360;

while (!pet.shouldClose()) {
    pet.setPos(system.getScreenWidth() - 360, y);
    pet.fill(window.RGBA(0, 0, 0, 0));

    window.draw.circle(pet, 160, 160, 100,
                       window.RGBA(80, 170, 255, 230), true);

    pet.update();
}

pet.close();
```

## No Close Button?

If you use both:

```vox
canvas.setBordered(false);
canvas.setSkipTaskbar(true);
```

the window has neither a title-bar close button nor a taskbar button, so it looks impossible to close.

Choose one:

```vox
canvas.setCloseOnEscape(true);   // Esc to quit (enabled in the example)
```

or keep the taskbar/title bar:

```vox
canvas.setSkipTaskbar(false);
canvas.setBordered(true);
```

`setSkipTaskbar` only hides the taskbar button; **the process keeps running** and is still visible in Task Manager (usually the compiled temporary exe).

`shouldClose()` also returns true on Escape by default. If Escape has another meaning in your game:

```vox
canvas.setCloseOnEscape(false);
```

## Platform Notes

- `setSkipTaskbar` and `setClickThrough` use Win32 extended styles on Windows. On Linux X11 they use EWMH `_NET_WM_STATE_SKIP_TASKBAR`/`_NET_WM_STATE_SKIP_PAGER` and an empty XShape input region respectively (requires `libXext.so.6`); On macOS, click-through uses NSWindow `ignoresMouseEvents`, and skip-taskbar uses NSWindow `Transient | IgnoresCycle` collectionBehavior plus the NSApplication Accessory activation policy to hide the Dock icon/window cycle (restored when disabled). On Linux click-through applies to the SDL client area; the window-manager title bar/frame remains interactive.
- `setTitleBarVisible` toggles `WS_CAPTION` on Windows and falls back to `SDL_SetWindowBordered` elsewhere.
- Transparency / always-on-top / click-through depend on the OS compositor. `setAlwaysOnTop` was verified on Linux X11 via `_NET_WM_STATE_ABOVE`.
- Clipboard `window.setClipboard` / `window.getClipboard` uses SDL3; verified on Ubuntu X11 with external `xclip` reading the exact text written by Vox.
