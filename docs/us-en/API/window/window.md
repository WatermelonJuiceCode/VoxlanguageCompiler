# Window Core（window/*init*.v）

`Code.window` is Vox’s foundational module for windowing, drawing, input handling, images, SVG, video, fonts and gamepad support. This document covers all public API inside `Lib/Code/window/_init_.v`.

```
using Code;
using Code.window;
```

> 
> Classes and functions live under `window` namespace: `window.Window`, `window.draw.text(...)`. Constants and global functions are accessed via `window.QUIT`, `window.keyDown(...)`.

## 1. Minimal Working Example

```
using Code;
using Code.window;
window.Window canvas = window.init(
    width=800, height=600,
    title="Hello Vox", resizable=true
);
window.Clock clock = new window.Clock();
while (!canvas.shouldClose()) {
    double dt = clock.tick();
    if (window.message(window.QUIT)) break;
    canvas.fill(window.RGB(30, 30, 30));
    window.draw.text(canvas, "Hello World!", 40, 40,
                     window.RGB(255, 255, 255));
    window.draw.circle(canvas, 400, 300, 80,
                       window.RGBA(0, 122, 204, 200), true);
    canvas.update();
}
canvas.quit();
window.quit();
```

Drawing order follows invocation order: earlier calls render underneath later ones.

## 2. Constants

### 2.1 Message Types (passed to `window.message`)

| Constant | Value | Meaning |
| --- | --- | --- |
| `QUIT` | 1 | Quit request received (close‑button / Alt+F4) |
| `DROP_FILE` | 2 | Files were dropped into window this frame |
| `ANY_KEY` | 3 | Any key pressed this frame |
| `MOUSE_MOVE` | 4 | Mouse moved this frame |

### 2.2 Mouse Buttons

| Constant | Value |
| --- | --- |
| `MOUSE_LEFT` | 1 |
| `MOUSE_RIGHT` | 2 |
| `MOUSE_MIDDLE` | 4 |

### 2.3 Cursor Styles

Prefer the `Cursor` constants:

| Constant | Value | Meaning |
|---|---:|---|
| `window.Cursor.ARROW` | 0 | Default arrow |
| `window.Cursor.IBEAM` | 1 | Text I-beam |
| `window.Cursor.HAND` | 2 | Hand / clickable |
| `window.Cursor.CROSS` | 3 | Crosshair |
| `window.Cursor.SIZE_NWSE` | 4 | NW–SE resize |
| `window.Cursor.SIZE_NESW` | 5 | NE–SW resize |
| `window.Cursor.SIZE_ALL` | 6 | Move |

```vox
window.setCursor(window.Cursor.HAND);

// Convenience helpers
window.setCursorArrow();
window.setCursorIBeam();
window.setCursorHand();
window.setCursorCross();
window.setCursorSizeNWSE();
window.setCursorSizeNESW();
window.setCursorSizeAll();
```

The old `CURSOR_ARROW` / `CURSOR_HAND` constants remain available.

### 2.4 Keyboard Constants

| Constant | Value | Constant | Value |
| --- | --- | --- | --- |
| `KEY_BACKSPACE` | 8 | `KEY_TAB` | 9 |
| `KEY_ENTER` | 13 | `KEY_SHIFT` | 16 |
| `KEY_CTRL` | 17 | `KEY_ALT` | 18 |
| `KEY_ESCAPE` | 27 | `KEY_SPACE` | 32 |
| `KEY_PAGEUP` | 33 | `KEY_PAGEDOWN` | 34 |
| `KEY_END` | 35 | `KEY_HOME` | 36 |
| `KEY_LEFT` | 37 | `KEY_UP` | 38 |
| `KEY_RIGHT` | 39 | `KEY_DOWN` | 40 |
| `KEY_DELETE` | 46 |  |  |

Digit keys `KEY_0` ~ `KEY_9` (48‑57), letter keys `KEY_A` ~ `KEY_Z` (65‑90), function keys `KEY_F1` ~ `KEY_F12` (112‑123).

### 2.5 Gamepad Constants

Buttons: `JOY_A`(0), `JOY_B`(1), `JOY_X`(2), `JOY_Y`(3), `JOY_BACK`(4), `JOY_GUIDE`(5), `JOY_START`(6), `JOY_LEFT_STICK`(7), `JOY_RIGHT_STICK`(8), `JOY_LEFT_SHOULDER`(9), `JOY_RIGHT_SHOULDER`(10), `JOY_DPAD_UP`(11) ~ `JOY_DPAD_RIGHT`(14)

Axes: `JOY_AXIS_LEFT_X`(0), `JOY_AXIS_LEFT_Y`(1), `JOY_AXIS_RIGHT_X`(2), `JOY_AXIS_RIGHT_Y`(3), `JOY_AXIS_LEFT_TRIGGER`(4), `JOY_AXIS_RIGHT_TRIGGER`(5)

## 3. `window.Window`

### 3.1 Constructors

```
window.Window win1 = new window.Window();
window.Window win2 = new window.Window(800, 600, "Title", "icon.png", true);
window.Window win3 = new window.Window(800, 600, "Title", true);          // No icon + resizable
window.Window win4 = new window.Window(width=800, height=600,
                                       title="Title", iconPath="", resizable=false);
```

| Parameter | Default | Description |
| --- | --- | --- |
| `width` | 800 | Window width in pixels |
| `height` | 600 | Window height in pixels |
| `title` | `"Vox Window Application"` | Title‑bar caption |
| `iconPath` | `""` | Window icon path; `.ico` (native Win32) and `.png`/`.jpg` are supported; relative paths resolve from the source file directory |
| `resizable` | `true` (some overloads) | Enable drag‑resize |

Module‑level `window.init(...)` is convenience alias for `new window.Window(...)` with identical parameters.

### 3.2 Methods

| Method | Return | Description |
| --- | --- | --- |
| `getHandle()` | `int64` | Underlying OS‑window handle; rarely needed manually |
| `getWidth()` / `getHeight()` | `int` | Current window size; queried live after native resize |
| `setSize(int width, int height)` | `void` | Resize the window client area |
| `setMinSize(int width, int height)` | `void` | minimum window size; `0, 0` clears the limit |
| `setMaxSize(int width, int height)` | `void` | maximum window size; `0, 0` clears the limit |
| `setSizeLimits(minW, minH, maxW, maxH)` | `void` | set both limits at once |
| `clearSizeLimits()` | `void` | clear min/max limits |
| `getMinWidth()` / `getMinHeight()` | `int` | current minimum size |
| `getMaxWidth()` / `getMaxHeight()` | `int` | current maximum size |
| `shouldClose()` | `bool` | Whether a quit request was received; pumps one QUIT event |
| `setTitle(string)` | `void` | Modify title‑bar text |
| `setIcon(string)` | `void` | Change the window icon at runtime (`.ico` / `.png`, ...) |
| `setFullscreen(bool)` | `void` | Toggle full‑screen mode |
| `isFullscreen()` | `bool` | Query full‑screen state |
| `hide()` / `show()` | `void` | Hide / reveal window |
| `isHidden()` | `bool` | Query visibility |
| `setPos(int x, int y)` | `void` | Reposition window on desktop |
| `setTitleBarVisible(bool)` | `void` | Show/hide the native title bar |
| `setBordered(bool)` | `void` | Show/hide the window frame |
| `setAlwaysOnTop(bool)` | `void` | Keep the window above normal windows |
| `setOpacity(double)` | `void` | Set opacity 0.0–1.0 |
| `setResizable(bool)` | `void` | Enable/disable user resizing |
| `setSkipTaskbar(bool)` | `void` | Hide/restore the taskbar button (Windows / Linux X11) |
| `setClickThrough(bool)` | `void` | Mouse click-through (desktop pets; Windows / Linux X11 client area) |
| `setCloseOnEscape(bool)` | `void` | Allow Escape to close (enabled by default) |
| `fill(Color)` | `void` | Fill entire back‑buffer with solid color |
| `update()` | `void` | Submit back‑buffer content to screen; call once per frame |
| `quit()` / `close()` | `void` | Destroy window and release OS handle |

> 
> You **must** call `canvas.update()` each frame otherwise window content will not refresh.

### 3.3 Non-Blocking Native Drag & Resize (Windows)

Enabled by default. Dragging the native title bar or resizing a native border no longer enters the Windows modal move/size loop, so the game loop keeps running.

| Method | Return | Description |
| --- | --- | --- |
| `setNonBlockingFrame(bool)` | `void` | Enable/disable non-blocking native drag & resize; enabled by default |
| `isDragging()` | `bool` | Whether the window is currently being dragged |
| `isResizing()` | `bool` | Whether the window is currently being resized |

```vox
while (!canvas.shouldClose()) {
    canvas.fill(window.RGB(30, 30, 30));

    // Still runs while the native window is being dragged/resized
    Debug.log(canvas.isDragging(), canvas.isResizing());

    canvas.update();
}
```

Restore native Windows behaviour:

```vox
canvas.setNonBlockingFrame(false);
```

Notes:

- Currently Windows-only; Linux/macOS still use the system-native drag behaviour.
- Basic edge snapping is supported: top maximizes, left/right take half the monitor, and corners take quarters; Windows 11 Snap Layouts and snap previews are not included.
- Minimum window size is `160 x 100`.
- Drag/resize is applied with `SetWindowPos` every frame; normal SDL resize events are still dispatched.

## 4. Module‑Level Functions

### 4.1 Event & Main‑Loop Helpers

```
bool message(int msgType, window.Window? canvas = null)
```

`message` is main window‑event entry point: **invoke at least once per frame** (usually `message(QUIT)` first). It synchronizes system events, keyboard‑mouse state and file‑drop status for current frame. Subsequent reads of `keyDown`, `mouseX` etc. reflect updated state.

```
if (window.message(window.QUIT)) break;                 // Global quit check
if (window.message(window.DROP_FILE)) {
    string path = window.dropPath();                    // Path of dropped file
}
if (window.message(window.ANY_KEY)) {
    int lastKey = window.getAnyKey();                   // Last key pressed this frame
}
if (window.message(window.MOUSE_MOVE)) { /* ... */ }
```

You may supply second argument to poll events scoped to one specific window only:

```
if (window.message(window.QUIT, myWindow)) { ... }
```

| Function | Description |
| --- | --- |
| `window.quit()` | Terminate whole window subsystem; place near program exit |
| `window.sleep(int ms)` | Suspend execution for given milliseconds |
| `window.getCharInput()` | Text character input for current frame (for input widgets) |
| `window.setClipboard(string)` / `window.getClipboard()` | System clipboard read‑write |
| `window.dropPath()` | File path dropped into window this frame |
| `window.getAnyKey()` | Key‑code of last key pressed; returns `0` if none |

### 4.2 Keyboard

| Function | Semantics |
| --- | --- |
| `window.keyDown(k)` | **Edge‑triggered**: true exactly one frame on key press |
| `window.keyUp(k)` | **Edge‑triggered**: true exactly one frame on key release |
| `window.pressed(k)` | **State query**: true while key remains physically held |
| `window.keyRepeated(k)` | True on initial press and OS‑generated auto‑repeat events |

```
if (window.keyDown(window.KEY_SPACE)) {
    // One‑shot trigger: jump / confirm actions
}
if (window.pressed(window.KEY_LEFT)) {
    // Continuous hold: movement logic
}
```

`window.ANY_KEY` can be passed to these four functions:

```
if (window.keyDown(window.ANY_KEY))  { /* Any key pressed this frame */ }
if (window.keyUp(window.ANY_KEY))    { /* Any key released this frame */ }
if (window.pressed(window.ANY_KEY))  { /* Any key currently held */ }
if (window.keyRepeated(window.ANY_KEY)) { /* Any key auto‑repeating */ }
```

### 4.3 Mouse

| Function | Description |
| --- | --- |
| `window.mouseX(win)` / `window.mouseY(win)` | Mouse position relative to target window |
| `window.setMousePos(win, x, y)` | Reposition system mouse cursor |
| `window.showCursor(bool show = true)` | Show / hide OS mouse cursor |
| `window.setCursor(int type)` | Assign cursor appearance (`CURSOR_*` constants) |
| `window.mouseWheelX()` / `window.mouseWheelY()` | Scroll delta; positive Y value means scroll‑up |
| `window.mouseWheelUp()` / `window.mouseWheelDown()` | Convenience predicates for scroll direction |

Mouse‑button events reuse keyboard event functions:

```
if (window.keyDown(window.MOUSE_LEFT)) { /* Left‑mouse click edge this frame */ }
if (window.pressed(window.MOUSE_LEFT))  { /* Left‑mouse held (for dragging) */ }
```

### 4.4 Collision Detection (Separate Module)

All collision detection has moved out of the `window` core into the separate [window.collision](collision.md) module.

**You must import it explicitly**:

```vox
using Code.window.collision;
```

Then call functions through `collision.`:

```vox
collision.isCollisionPointRect(px, py, rx, ry, rw, rh)
```

`window.isCollisionPointRect`, `window.isCollisionRectRect` and `window.isCollisionCircleCircle` no longer exist in the core module. See [collision.md](collision.md) for the full list (circles, ellipses, segments, triangles, capsules and more).

## 5. Color & Font

### 5.1 `Color`

```
struct Color {
    public int r, g, b, a;
}
window.Color c1 = window.RGB(255, 0, 0);                  // a = 255
window.Color c2 = window.RGBA(0, 122, 204, 160);
window.Color c3 = window.RGB((255, 0, 0));                // tuple overload
window.Color c4 = window.RGBA((0, 122, 204, 160));        // tuple overload
```

### 5.2 `Font`

```
window.Font f1 = new window.Font();                       // System default font, size 18
window.Font f2 = new window.Font("Microsoft YaHei", 20, bold=true);
window.Font f3 = new window.Font("C:/Windows/Fonts/msyh.ttc", 24);
```

| Member | Description |
| --- | --- |
| `name` / `size` / `bold` / `italic` | Public font properties |
| `getHandle()` | Underlying font resource handle |
| `getSize()` | Font point‑size |
| `setSize(size)` | change the size and reload the font face |
| `quit()` | Release font resource |

Global module `window.defaultFont` is used when no font argument is supplied to `Draw.text`.

## 6. Drawing: `window.draw`

`window.draw` is singleton draw‑instance; all drawing methods are invoked through it.

```
window.draw.rect(canvas, x, y, w, h, color, fill=true, thickness=1);
window.draw.roundRect(canvas, x, y, w, h, radius, color, fill=true, thickness=1);
window.draw.circle(canvas, cx, cy, radius, color, fill=true, thickness=1);
window.draw.ellipse(canvas, cx, cy, rx, ry, color, fill=true, thickness=1);
window.draw.line(canvas, x1, y1, x2, y2, color, thickness=1);
window.draw.triangle(canvas, (x1, y1), (x2, y2), (x3, y3), color, fill, thickness=3);
```

| Method | Description |
| --- | --- |
| `rect` | Draw rectangle |
| `roundRect` | Draw rounded rectangle; `radius` is corner radius |
| `circle` | Draw circle; `cx, cy` denote circle center |
| `ellipse` | Draw ellipse; `x, y` is the center and `rx, ry` are horizontal/vertical radii |
| `line` | Draw line segment |
| `triangle` | Draw triangle; vertices passed as `tuple[int, int]` |
| `text` | Draw text (see subsection below) |
| `measureText` | Calculate pixel width of text string |
| `image` / `svg` / `video` | Render image / SVG / video asset |
| `setClip` / `resetClip` | Activate / deactivate rectangular scissor‑clip region |

### 6.1 Text Rendering

```
// 1) Use default font
window.draw.text(canvas, "Hello", x, y, window.RGB(255, 255, 255));
// 2) Supply custom font
window.draw.text(canvas, "Hello", x, y, color, font);
// 3) Custom font + colored Emoji support
window.draw.text(canvas, "😀", x, y, color, font, true);
int w = window.draw.measureText(canvas, "Hello");
int w2 = window.draw.measureText(canvas, "Hello", font);
```

### 6.2 Image / SVG / Video Drawing

```
window.draw.image(canvas, img, x, y, w=0, h=0);       // w/h zero → use native asset dimensions
window.draw.svg(canvas, svgObj, x, y, w=0, h=0);
window.draw.video(canvas, video, x, y, w=0, h=0, quality=100);
```

`draw.image` / `draw.svg` automatically respect transformation properties stored inside asset objects (see next sections).

### 6.3 Clipping

```
window.draw.setClip(canvas, 100, 100, 300, 200);
// … drawing restricted to rectangle …
window.draw.resetClip(canvas);
```

## 7. `window.Image`

```
window.Image img = new window.Image("player.png");
window.Image img2 = new window.Image(new File("player.png"));
window.Image empty = new window.Image();                  // Empty placeholder image
```

| Field | Type | Default | Description |
| --- | --- | --- | --- |
| `flipX` | `bool` | false | Horizontal mirror flip |
| `flipY` | `bool` | false | Vertical mirror flip |
| `angle` | `double` | 0.0 | Clockwise rotation in degrees; rotates around center of destination draw rectangle |

| Method | Description |
| --- | --- |
| `getHandle()` | Underlying image resource handle |
| `getWidth()` / `getHeight()` | Native pixel dimensions of source asset |
| `crop(x, y, w, h)` | Crop and return new independent `Image` instance |
| `slice(x, y, w, h)` | Alias for `crop()` |
| `cropSelf(x, y, w, h)` | Perform crop mutation in‑place on current object |
| `sliceSelf(x, y, w, h)` | In‑place crop alias |
| `quit()` | Release underlying image resource |

Transformation usage example:

```
window.Image bird = new window.Image("bird.png");
bird.flipX = true;      // Flip horizontally (facing left)
bird.angle = -15.0;     // Rotate counter‑clockwise 15 degrees
window.draw.image(canvas, bird, 100, 100, 64, 64);
```

## 8. `window.SVG`

```
window.SVG icon = new window.SVG("icon.svg");
window.SVG icon2 = new window.SVG(new File("icon.svg"));
```

| Field | Type | Default | Description |
| --- | --- | --- | --- |
| `flipX` | `bool` | false | Horizontal mirror flip |
| `flipY` | `bool` | false | Vertical mirror flip |
| `angle` | `double` | 0.0 | Clockwise rotation angle in degrees |

| Method | Description |
| --- | --- |
| `getHandle()` | Underlying SVG resource handle |
| `getWidth()` / `getHeight()` | ViewBox logical dimensions |
| `quit()` | Release SVG resource |

```
icon.flipY = true;
icon.angle = 90.0;
window.draw.svg(canvas, icon, 20, 20, 48, 48);
```

Supported SVG primitives: `rect`, `circle`, `line`, `path`, plus `fill` / `stroke` / `stroke‑width`, simple inline `style="..."`, and `<g fill="...">` inheritance. `ellipse` / `polygon`, gradients, filters and embedded text are not yet implemented in current parser.

`path` keeps its original `d` data and is **re-tessellated at draw time for the target pixel size**, with the result cached per scale. Fills use 4× vertical supersampling for anti-aliasing, and thick strokes use per-pixel distance coverage. The same SVG stays smooth when drawn at 30px, 120px or 500px instead of showing the fixed-resolution grain of a bitmap.

## 9. `window.Video`

```
window.Video video = new window.Video(new File("movie.mp4"));
video.play(loop=true);
```

| Method | Description |
| --- | --- |
| `play(bool loop = false)` | Start playback; enable loop for infinite repeat |
| `pause()` / `resume()` / `stop()` | Pause / resume / halt playback |
| `update()` | Advance video frame; must be called per‑frame during playback |
| `getWidth()` / `getHeight()` | Native video resolution |
| `isPlaying()` | Query playback active status |
| `getFrame()` | Current decoded frame index |
| `getSecond()` | Current playback time in seconds |
| `goto(int pos, string type = "frame")` | Seek position; `type` accepts `"frame"` / `"second"` / `"s"` |
| `setVolume(double v)` | Volume level: 0.0 muted, 1.0 original amplitude; values above 1.0 allowed (recommended ≤4.0) |
| `getVolume()` / `setSpeed(double s)` / `getSpeed()` | Volume and playback speed control; valid speed range 0.1‑8.0 |

`Video` defines `_del_` destructor and uses reference‑counted underlying resource (`shared_ptr<Video>`). Destructor runs automatically when last reference is released. Safe to copy and store inside `List` or arrays:

```
List<window.Video> videos = [];
videos.add(new window.Video(new File("intro.mp4")));
videos.add(new window.Video(new File("loop.mp4")));
window.draw.video(canvas, videos[0], 0, 0, 640, 360);
// Copy shares same underlying video‑player instance
window.Video intro = videos[0];
intro.play(loop=false);
```

> 
> Copied `Video` variables reference identical player backend. To create two independent players for same source file call `new Video(file)` twice.
> Manual `quit()` is unnecessary; `_del_` releases FFmpeg resources automatically when references expire.

## 10. `window.Clock`

```
window.Clock clock = new window.Clock();
double dt = clock.tick();        // Uncapped frame‑timing
double dt60 = clock.tick(60.0);  // Cap maximum FPS to 60
```

| Method | Description |
| --- | --- |
| `tick(double targetFps = 0.0)` | Return elapsed seconds since previous tick; throttles frame‑rate if `targetFps > 0` |
| `reset()` | Reset internal timing counter |

> 
> `clock.tick()` also resets per‑frame edge‑input state; call once per iteration of main loop.

## 11. `window.Joystick` (Gamepad / Controller)

```
window.Joystick pad = new window.Joystick(0);
if (pad.isConnected()) {
    Debug.log(pad.name());
    if (pad.button(window.JOY_A)) { /* A‑button pressed */ }
    double lx = pad.axis(window.JOY_AXIS_LEFT_X);
    pad.rumble(0.8, 0.8, 200);
}
```

| Member | Description |
| --- | --- |
| `new Joystick(int index = 0)` | Open gamepad by device index |
| `index` | Public device index field |
| `isConnected()` | Test physical‑controller connection status |
| `name()` | Return controller product name string |
| `button(int btnCode)` | Read button pressed‑state using `JOY_*` constants |
| `axis(int axisCode)` | Read analog‑stick axis value |
| `rumble(low, high, durationMs)` | Trigger vibration effect for specified millisecond duration |

> 
> `Joystick` implements `_del_` and uses reference‑counted resources; copyable and storable inside `List`. Underlying gamepad handle closes automatically upon release of last reference.

## 12. Important Notes

1. **Event pumping**: call `window.message(window.QUIT)` every main‑loop iteration, otherwise keyboard, mouse and drop‑file state will not update.
2. **Edge vs State events**: `keyDown` / `keyUp` produce single‑frame edge events. Use `pressed()` for continuous‑hold detection.
3. **`ANY_KEY` is synthetic constant (value 3)**: do not compare it to real hardware key‑codes; only pass as argument to `keyDown`/`keyUp`/`pressed`/`keyRepeated` / `message`.
4. **Resource release**: `Image`, `SVG`, `Font` require manual `.quit()`. Types with `_del_` (`Video`, `Joystick`, `Clock`) manage resources via reference‑count auto‑release.
5. **`_del_` types use `shared_ptr` semantics**: copies point to same underlying resource; destructor triggers when final reference vanishes.
6. **Image/SVG transforms**: `flipX` / `flipY` / `angle` apply automatically during `draw.image` / `draw.svg` rendering; no extra draw‑call parameters needed.
---

## 13. Layout: `Layout` and `Rect`

`Layout` is an immediate-mode linear layout helper: it hands out rectangles in order and keeps no widget tree.
Each `Rect` returned by `next()` can be passed straight to `window.draw.*`.
`Rect` is also useful for hit-testing (mouse clicks, buttons).

```vox
using Code;
using Code.window.*;

window.Window canvas = window.init(width=800, height=600, title="Layout");
Layout root = new Layout(canvas);
root.setPadding(12);
root.setGap(8);

Layout header = root.row(64);
Rect logo = header.next(64, 64, Layout.ALIGN_CENTER);
Rect title = header.next(300, 64, Layout.ALIGN_CENTER);

window.draw.image(canvas, logoImage, logo.x, logo.y, logo.width, logo.height);
window.draw.text(canvas, "Vox Engine", title.x, title.y + 20, window.RGB(230, 230, 230));
```

### 13.1 `Rect`

```vox
struct Rect {
    public int x, y, width, height;
}
```

| Method | Returns | Description |
|---|---|---|
| `right()` | `int` | `x + width` |
| `bottom()` | `int` | `y + height` |
| `centerX()` / `centerY()` | `int` | center coordinates |
| `isEmpty()` | `bool` | width or height <= 0 |
| `contains(px, py)` | `bool` | point inside the rect |
| `intersects(rect)` | `bool` | rects overlap |
| `inset(all)` | `Rect` | inset all sides |
| `inset(left, top, right, bottom)` | `Rect` | inset per side |
| `offset(dx, dy)` | `Rect` | translate, returns a new rect |

`Rect` is a value `struct`; `inset` / `offset` return a new object and do not mutate the original.

### 13.2 `Layout`

Construction:

```vox
Layout layout = new Layout(x, y, width, height);
Layout layout = new Layout(canvas);      // current window size
```

| Method | Description |
|---|---|
| `setDirection(Layout.VERTICAL / Layout.HORIZONTAL)` | main axis, vertical by default |
| `setPadding(all)` | padding on all sides |
| `setPadding(horizontal, vertical)` | horizontal / vertical |
| `setPadding(left, top, right, bottom)` | per-side padding |
| `setGap(n)` | space between items |
| `setAlign(Layout.ALIGN_START / CENTER / END / STRETCH)` | cross-axis alignment |
| `next(width, height)` | allocate a rect on the main axis |
| `next(width, height, align)` | allocate with this call's alignment |
| `nextFill(size)` | fill width for vertical / height for horizontal |
| `nextRemaining()` | take the rest of the main axis |
| `spacer(size)` | skip a distance |
| `sub(width, height)` | reserve an area, return a child layout |
| `row(height)` | full-width band in a vertical layout (horizontal child) |
| `column(width)` | full-height band in a horizontal layout (vertical child) |
| `reset()` | reset the cursor |
| `bounds()` / `content()` | outer / padded content rect |
| `contentWidth()` / `contentHeight()` | content size |
| `remaining()` | remaining main-axis size |
| `resize(width, height)` | update after a window resize |

Example (two columns):

```vox
Layout root = new Layout(canvas);
root.setPadding(10);

Layout header = root.row(56);
Layout body   = root.row(root.remaining());

Layout left  = body.column(240);
Layout right = body.column(body.remaining());

Rect panel = left.nextFill(200);
Rect main  = right.nextFill(200);
```

> `row()` is "full width" only inside a vertical layout; `column()` is "full height" only inside a horizontal layout.

---

## 14. Color Presets: `Colors`

`Colors` provides 100+ `Color` presets covering basic colors, shades, translucency and UI theme colors.

```vox
canvas.fill(Colors.DARK_BG);
window.draw.rect(canvas, x, y, w, h, Colors.PANEL);
window.draw.text(canvas, "OK", x, y, Colors.SUCCESS);
window.draw.rect(canvas, x, y, w, h, Colors.BLACK_50);   // translucent overlay
```

### 14.1 Common presets

| Group | Names |
|---|---|
| Basic | `BLACK` `WHITE` `RED` `GREEN` `LIME` `BLUE` `YELLOW` `CYAN` `MAGENTA` `ORANGE` `PURPLE` `PINK` `BROWN` `GRAY` `SILVER` `MAROON` `OLIVE` `NAVY` `TEAL` |
| Shades | `DARK_RED` `DARK_GREEN` `DARK_BLUE` `DARK_GRAY` `LIGHT_GRAY` `LIGHT_BLUE` `LIGHT_GREEN` `DEEP_SKY_BLUE` `ROYAL_BLUE` `STEEL_BLUE` `MIDNIGHT_BLUE` |
| Translucent | `CLEAR` `BLACK_25` `BLACK_50` `BLACK_75` `WHITE_50` `RED_50` `GREEN_50` `BLUE_50` `SHADOW` `OVERLAY` `FROST` |
| UI theme | `BG` `DARK_BG` `BACKGROUND` `SURFACE` `PANEL` `BORDER` `TEXT` `TEXT_MUTED` `TEXT_DISABLED` `PRIMARY` `SECONDARY` `ACCENT` `SUCCESS` `WARNING` `DANGER` `INFO` `LINK` `HOVER` `PRESSED` `DISABLED` |

There are also 10+ names each for greens, orange/red/yellow, purple/pink, cyan/teal and grays; see `Lib/Code/window/_init_.v`.

### 14.2 Helpers

```vox
Colors.rgb(r, g, b);        // a = 255
Colors.rgba(r, g, b, a);
Colors.hex(0x40A0FF);       // 0xRRGGBB
```

### 14.3 Notes

- `Colors` fields are `static Color` (C++ `constexpr Color` is invalid), so they are mutable; use `Colors.rgb(...)` or `new window.Color(...)` when you need an independent copy.
- `TRANSPARENT` and `ERROR` are macros in Windows headers, so the transparent color is `CLEAR` and the error color is `DANGER` (`ERROR_COLOR` is kept as an alias).
- `Colors` is fully compatible with `window.RGB` / `window.RGBA`: `canvas.fill(Colors.PANEL)` takes any `Color`.

## 15. Low-level Access (2.5.0)

- `Window.getPixel(x, y)` / `setPixel(x, y, color)`, `getRawPixels()` / `setRawPixels(pixels)`: exact frame-buffer pixel access (`0xAABBGGRR`); `getNativeHandle()` returns the native OS window handle.
- `Image.getPixel` / `setPixel`, `getRawPixels` / `setRawPixels`: exact CPU-image pixel access; setting a pixel rebuilds mip maps.
- `Video.getDuration()`, `getFPS()`, `isLoop()` / `setLoop(bool)`, `getFrameImage()`: video metadata/looping and an exact `Image` snapshot of the current decoded frame.
- `SVG.getRawXml()`, `SVG.getElementCount()`: original XML source and parsed element count.

See `docs/us-en/2.5.0+ Updates/Low-level GUI Access.md`.
