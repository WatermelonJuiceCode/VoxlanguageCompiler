# Window API Example Code

This document is the companion example collection for `docs/us-en/API/window/`. It covers all seven public submodules with readable Vox code: `window` (the core), `animation`, `audio`, `collision`, `screen`, `turtle` and `ui`.

The examples follow the existing API documents and the real signatures in `Lib/Code/window/*.v`. Paths such as `assets/...` are placeholders for files you need to provide yourself (images, fonts, SVG, video or audio); they do not change any call signature. Each block can normally live in its own function or program. Snippets that share a window object say so explicitly.

> The older UI API docs contained a few entries that differed from the source, especially around `ui.UI` and `UIManager`; the API docs have now been corrected to match the real source. Section 8.7 retains the explanation of those entries, which are still excluded from coverage.

---

## 1. Imports and Minimal Runnable Example

### 1.1 Imports

The `window` core is available through `using Code;` + `using Code.window;`. Every other submodule must be imported explicitly. All public names live in their module namespace: `window.`, `animation.`, `audio.`, `collision.`, `screen.`, `turtle.`, `ui.`.

```vox
using Code;                    // File, List, Debug and other basic names
using Code.window;             // window.Window, window.draw, window.Image, window.Clock, ...
using Code.window.animation;   // animation.Animation
using Code.window.audio;       // audio.Music, audio.Sound
using Code.window.collision;   // collision.isCollision* (must be imported explicitly)
using Code.window.screen;      // screen.Screen, screen.ScreenGroup
using Code.window.turtle;      // turtle.Pen, turtle.PenSegment
using Code.window.ui;          // ui.Button, ui.UITheme, ui.Panel, ...
```

`window.collision`, `window.animation` and `window.turtle` are not part of the core namespace: do **not** write `window.isCollision...`. Likewise, use `animation.Animation` for animations, `audio.Music` for audio and `ui.Button` for widgets.

### 1.2 Minimal Runnable Example

This program needs no asset files. It creates an 800×600 window, pumps messages, clears the screen, draws two shapes and submits the back buffer each frame.

```vox
using Code;
using Code.window;

window.Window canvas = window.init(
    width=800, height=600, title="Hello Vox", resizable=true
);
window.Clock clock = new window.Clock();

while (!canvas.shouldClose()) {
    // tick resets this frame's edge-input state and returns seconds since the last tick
    double dt = clock.tick(60.0);

    // message synchronises system events, keyboard/mouse and file-drop state with this frame
    if (window.message(window.QUIT, canvas)) break;

    canvas.fill(window.RGB(30, 30, 30));
    window.draw.text(canvas, "Hello World!", 40, 40, window.RGB(255, 255, 255));
    window.draw.circle(canvas, 400, 300, 80, window.RGBA(0, 122, 204, 200), true);

    // Submit the back buffer every frame or nothing will appear on screen
    canvas.update();
}

canvas.quit();
window.quit();
```

Drawing order is call order: earlier calls go underneath later ones. Every drawing helper takes the target window `canvas` explicitly.

---

## 2. `window`: Window Core

### 2.1 Window construction, properties, size limits and framebuffer pixels

`window.init(...)` is the convenience alias for `new window.Window(...)`. Most window properties can be changed at runtime; the main loop still does all drawing through `fill` / drawing calls / `update`.

```vox
using Code;
using Code.window;

window.Window canvas = window.init(
    width=960, height=540, title="Window Core", iconPath="", resizable=true
);

// Handles, live size and size limits
int64 osHandle = canvas.getHandle();
int64 nativeHandle = canvas.getNativeHandle();
int width = canvas.getWidth();
int height = canvas.getHeight();
canvas.setSize(1024, 600);
canvas.setMinSize(320, 200);
canvas.setMaxSize(1920, 1080);
canvas.setSizeLimits(320, 200, 1920, 1080);
int minW = canvas.getMinWidth();
int minH = canvas.getMinHeight();
int maxW = canvas.getMaxWidth();
int maxH = canvas.getMaxHeight();
canvas.clearSizeLimits();          // remove the min/max limits

// Title, icon, fullscreen, position and window chrome
canvas.setTitle("Window Core Demo");
string iconPath = "assets/icon.png"; // provide an existing, loadable icon
canvas.setIcon(iconPath);
canvas.setFullscreen(true);
bool fullscreen = canvas.isFullscreen();
canvas.setFullscreen(false);

canvas.setPos(120, 80);
canvas.setTitleBarVisible(true);
canvas.setBordered(true);
canvas.setAlwaysOnTop(false);
canvas.setOpacity(0.95);
canvas.setResizable(true);
canvas.setSkipTaskbar(false);
canvas.setClickThrough(false);
canvas.setCloseOnEscape(true);

canvas.hide();
bool hidden = canvas.isHidden();
canvas.show();

// Non-blocking native drag/resize (Windows); the loop keeps running while dragging
canvas.setNonBlockingFrame(true);

window.Clock clock = new window.Clock();
while (!canvas.shouldClose()) {
    if (window.message(window.QUIT, canvas)) break;
    clock.tick(60.0);
    canvas.fill(window.RGB(24, 24, 28));

    if (canvas.isDragging()) { Debug.log("dragging"); }
    if (canvas.isResizing()) { Debug.log("resizing"); }

    // Exact frame-buffer pixel access: packed format 0xAABBGGRR (low byte is R)
    window.Color old = canvas.getPixel(10, 10);
    canvas.setPixel(10, 10, window.RGBA(255, 200, 0, 255));
    List<uint32> raw = canvas.getRawPixels();
    if (raw.size() == canvas.getWidth() * canvas.getHeight()) {
        bool replaced = canvas.setRawPixels(raw); // returns false when the length does not match
        Debug.log(replaced);
    }

    canvas.update();
}

canvas.close();   // alias of canvas.quit(): closes this window and releases its handle
window.quit();    // shuts down the whole window system
```

`shouldClose()` pumps one QUIT event; calling `window.message(window.QUIT, canvas)` once per frame is still recommended so keyboard, mouse, file-drop and wheel state are refreshed too. `getNativeHandle()` is the OS handle (HWND etc.); `getHandle()` is Vox's internal handle. Do not mix them up.

### 2.2 Messages, keyboard, mouse, cursors and clipboard

Keyboard queries come in two flavours: `keyDown` / `keyUp` are **edge** events (true on one frame); `pressed` is a **state** (true while held); `keyRepeated` covers the initial press and OS auto-repeat. Mouse buttons use the same queries with `MOUSE_LEFT` / `MOUSE_RIGHT` / `MOUSE_MIDDLE`.

```vox
using Code;
using Code.window;

window.Window canvas = window.init(width=800, height=600, title="Input");
window.Clock clock = new window.Clock();

// Cursors: prefer window.Cursor constants; the no-argument helpers are also shown
window.setCursor(window.Cursor.ARROW);
window.setCursorArrow();
window.setCursorIBeam();
window.setCursorHand();
window.setCursorCross();
window.setCursorSizeNWSE();
window.setCursorSizeNESW();
window.setCursorSizeAll();

window.setClipboard("Vox clipboard example");
string clip = window.getClipboard();
window.sleep(16);

bool running = true;
while (running && !canvas.shouldClose()) {
    double dt = clock.tick(60.0);

    if (window.message(window.QUIT, canvas)) break;

    if (window.message(window.DROP_FILE, canvas)) {
        string dropped = window.dropPath(); // path of the file dropped this frame
        Debug.log(dropped);
    }
    if (window.message(window.MOUSE_MOVE, canvas)) {
        int mx = window.mouseX(canvas);
        int my = window.mouseY(canvas);
        Debug.log(mx, my);
    }
    if (window.message(window.ANY_KEY, canvas)) {
        int code = window.getAnyKey(); // last key pressed this frame, or 0
        if (code == window.KEY_F1) { Debug.log("F1"); }
    }

    // Keyboard edges and state
    if (window.keyDown(window.KEY_SPACE)) { /* jump or confirm: fires once */ }
    if (window.keyUp(window.KEY_SPACE)) { /* key released */ }
    if (window.pressed(window.KEY_LEFT)) { /* held: continuous movement */ }
    if (window.keyRepeated(window.KEY_A)) { /* auto-repeat, e.g. text entry */ }

    // Mouse buttons also go through keyDown / pressed
    if (window.keyDown(window.MOUSE_LEFT)) { /* left click edge this frame */ }
    if (window.pressed(window.MOUSE_LEFT)) { /* left button held while dragging */ }
    if (window.keyDown(window.MOUSE_RIGHT)) { /* right click */ }
    if (window.keyDown(window.MOUSE_MIDDLE)) { /* middle click */ }

    // ANY_KEY is also accepted by all four keyboard queries
    if (window.keyDown(window.ANY_KEY)) { /* ... */ }
    if (window.keyUp(window.ANY_KEY)) { /* ... */ }
    if (window.pressed(window.ANY_KEY)) { /* ... */ }
    if (window.keyRepeated(window.ANY_KEY)) { /* ... */ }

    // Wheel: positive Y means up; the direction helpers read the same frame data
    double wheelX = window.mouseWheelX();
    double wheelY = window.mouseWheelY();
    if (window.mouseWheelUp()) { /* ... */ }
    if (window.mouseWheelDown()) { /* ... */ }

    // Text typed this frame (for input widgets or KEY_* handling)
    string typed = window.getCharInput();
    if (typed != "") Debug.log(typed);

    // Common mouse controls
    if (window.keyDown(window.KEY_H)) window.showCursor(false);
    if (window.keyUp(window.KEY_H)) window.showCursor(true);
    if (window.keyDown(window.KEY_0)) {
        window.setMousePos(canvas, canvas.getWidth() / 2, canvas.getHeight() / 2);
    }
    if (window.keyDown(window.KEY_ESCAPE)) running = false;

    canvas.fill(window.RGB(18, 18, 18));
    canvas.update();
}

canvas.quit();
window.quit();
```

`ANY_KEY` is a pseudo key code (value 3). Pass it only to `message` or the four keyboard queries; never compare it with a real hardware key code. `window.Cursor` provides `ARROW`, `IBEAM`, `HAND`, `CROSS`, `SIZE_NWSE`, `SIZE_NESW` and `SIZE_ALL`; the legacy `CURSOR_*` constants remain available.

### 2.3 Colors, fonts and `window.draw` primitives

`window.Color` has four public fields: `r`, `g`, `b`, `a`. `window.RGB` / `window.RGBA` accept plain arguments as well as tuple overloads. `window.draw` is a ready-made `Draw` instance; its methods are static and are called through `window.draw.`.

```vox
using Code;
using Code.window;

window.Window canvas = window.init(width=960, height=640, title="Drawing");

window.Font font = new window.Font("Microsoft YaHei", 20, bold=true, italic=false);
int64 fontHandle = font.getHandle();
int fontSize = font.getSize();
font.setSize(24);                 // change size and reload the font face
Debug.log(fontHandle, fontSize);

window.Color accent = window.RGBA(0, 122, 204, 220);
window.Color light = window.RGB(230, 230, 230);
window.Color fromTuple = window.RGB((255, 180, 0));
window.Color fromTupleAlpha = window.RGBA((255, 180, 0, 200));

// The six primitives: fill=false strokes with the given thickness
window.draw.rect(canvas, 24, 24, 220, 80, accent, true, 1);
window.draw.roundRect(canvas, 24, 124, 220, 80, 12, light, false, 2);
window.draw.circle(canvas, 380, 70, 40, fromTuple, false, 3);
window.draw.ellipse(canvas, 380, 200, 70, 30, accent, true, 1);
window.draw.line(canvas, 24, 240, 440, 240, light, 2);
window.draw.triangle(canvas, (40, 280), (180, 280), (110, 360), fromTupleAlpha, true, 2);

// Text: default font, custom font, and custom font with colour emoji
window.draw.text(canvas, "Hello, Vox!", 40, 390, light);
window.draw.text(canvas, "Custom font", 40, 430, light, font);
window.draw.text(canvas, "😀", 40, 480, light, font, true);
int w1 = window.draw.measureText(canvas, "Hello, Vox!");
int w2 = window.draw.measureText(canvas, "Custom font", font);
Debug.log(w1, w2);

// Clipping affects later drawing only; always pair setClip with resetClip
window.draw.setClip(canvas, 24, 24, 480, 500);
window.draw.rect(canvas, 0, 0, 900, 900, window.RGBA(255, 0, 0, 40), true, 1);
window.draw.resetClip(canvas);

font.quit();
```

`window.Font` also exposes the public fields `name`, `size`, `bold` and `italic`. `window.defaultFont` is used when no font is passed to `draw.text`; never call `quit()` on it. After `Font.quit()`, do not draw text with that font again.

### 2.4 Images and SVG

`window.draw.image` / `window.draw.svg` automatically honour the object's own `flipX`, `flipY` and `angle` fields. `Image` and `SVG` are not reference-counted; call `quit()` when you are done.

```vox
using Code;
using Code.window;

window.Window canvas = window.init(width=960, height=640, title="Images and SVG");

// These assets must exist
window.Image player = new window.Image("assets/player.png");
window.Image fromFile = new window.Image(new File("assets/player.png"));
window.Image cropped = player.crop(0, 0, 32, 32);         // returns a new Image
window.Image sliced = player.slice(0, 0, 32, 32);         // alias of crop
window.Image editable = new window.Image(new File("assets/player.png"));
editable.cropSelf(0, 0, 48, 48);                          // crop in place
editable.sliceSelf(0, 0, 32, 32);                         // in-place alias

int64 imgHandle = player.getHandle();
int iw = player.getWidth();
int ih = player.getHeight();
window.Color pixel = player.getPixel(0, 0);
player.setPixel(0, 0, window.RGB(255, 0, 0));
List<uint32> pixels = player.getRawPixels();              // 0xAABBGGRR
bool rawOk = player.setRawPixels(pixels);                 // length must match

player.flipX = true;
player.flipY = false;
player.angle = -15.0;                                      // negative = counter-clockwise
window.draw.image(canvas, player, 40, 40, 96, 96);
window.draw.image(canvas, cropped, 160, 40, 32, 32);
window.draw.image(canvas, sliced, 210, 40, 32, 32);
window.draw.image(canvas, editable, 260, 40, 32, 32);
window.draw.image(canvas, fromFile, 320, 40);              // 0 width/height = natural size

window.SVG icon = new window.SVG("assets/icon.svg");
window.SVG iconFromFile = new window.SVG(new File("assets/icon.svg"));
int64 svgHandle = icon.getHandle();
int sw = icon.getWidth();
int sh = icon.getHeight();
string xml = icon.getRawXml();
int elements = icon.getElementCount();
icon.flipX = false;
icon.flipY = true;
icon.angle = 90.0;
window.draw.svg(canvas, icon, 420, 40, 64, 64);

Debug.log(imgHandle, iw, ih, pixel.a, rawOk, svgHandle, sw, sh, xml != "", elements);

cropped.quit();
sliced.quit();
editable.quit();
player.quit();
fromFile.quit();
icon.quit();
iconFromFile.quit();
```

`new window.Image()` / `new window.SVG()` create empty objects; `draw.image` / `draw.svg` safely ignore empty objects (and `null`). The SVG parser currently supports the basic primitives `rect`, `circle`, `line` and `path`; `draw.svg` applies the transform fields as well.

### 2.5 Video

The constructor also takes a `File`. `Video` wraps a reference-counted `shared_ptr` resource: there is no manual `quit()`; copies share one player. Construct `new Video(file)` twice if you need two independent players.

```vox
using Code;
using Code.window;

window.Window canvas = window.init(width=960, height=640, title="Video");

// A video file decodable by the bundled FFmpeg build
window.Video video = new window.Video(new File("assets/intro.mp4"));
video.setVolume(0.8);           // 0.0 mute, 1.0 original amplitude; above 1.0 allowed (≤ 4.0 recommended)
video.setSpeed(1.0);            // 0.1–8.0
video.goto(0, "frame");         // type accepts "frame" / "second" / "s"
video.play(loop=true);

window.Clock clock = new window.Clock();
while (!canvas.shouldClose()) {
    if (window.message(window.QUIT, canvas)) break;
    clock.tick(60.0);

    video.update();             // advance the decoded frame every frame while playing
    canvas.fill(window.RGB(0, 0, 0));
    window.draw.video(canvas, video, 0, 0, canvas.getWidth(), canvas.getHeight(), 90);

    window.Image snapshot = video.getFrameImage(); // exact snapshot of the current decoded frame
    if (snapshot.getWidth() > 0) {
        window.draw.image(canvas, snapshot, 16, 16, 160, 90);
    }
    snapshot.quit();
    canvas.update();
}

bool playing = video.isPlaying();
int frame = video.getFrame();
double second = video.getSecond();
double duration = video.getDuration();
double fps = video.getFPS();
int vw = video.getWidth();
int vh = video.getHeight();
double volume = video.getVolume();
double speed = video.getSpeed();
bool loop = video.isLoop();

video.pause();
video.resume();
video.stop();
video.setLoop(false);
video.goto(1, "second");
video.goto(500, "frame");
video.goto(1, "s");

Debug.log(playing, frame, second, duration, fps, vw, vh, volume, speed, loop);

canvas.quit();
window.quit();
```

`Video` also has `_del_` for automatic release; it has no manual `quit()` method, and a copy is not an independent player: copies still share the same underlying player.

### 2.6 Clock and gamepad

`Clock.tick(targetFps)` returns seconds and caps the frame rate when `targetFps > 0`; `reset()` restarts the timing (useful after a pause to drop a huge `dt`). `Joystick` is also reference-counted; check `isConnected()` before reading buttons/axes and triggering rumble.

```vox
using Code;
using Code.window;

window.Window canvas = window.init(width=800, height=600, title="Clock and Joystick");
window.Clock clock = new window.Clock();
window.Joystick pad = new window.Joystick(0); // gamepad at index 0
int padIndex = pad.index;                     // public field

while (!canvas.shouldClose()) {
    if (window.message(window.QUIT, canvas)) break;

    double dt = clock.tick(60.0);
    if (dt > 0.25) clock.reset();             // drop an oversized dt after a pause or hitch
    canvas.fill(window.RGB(24, 24, 28));

    if (pad.isConnected()) {
        string padName = pad.name();
        if (pad.button(window.JOY_A)) { /* A: confirm */ }
        if (pad.button(window.JOY_START)) { /* Start */ }
        double lx = pad.axis(window.JOY_AXIS_LEFT_X);
        double ly = pad.axis(window.JOY_AXIS_LEFT_Y);
        double trigger = pad.axis(window.JOY_AXIS_LEFT_TRIGGER);
        if (lx > 0.5) { /* left stick pushed right */ }
        if (window.keyDown(window.KEY_R)) {
            pad.rumble(0.6, 0.3, 150);        // low frequency, high frequency, duration in ms
        }
        Debug.log(padName, padIndex, lx, ly, trigger);
    }

    canvas.update();
}

canvas.quit();
window.quit();
```

Gamepad button constants run from `JOY_A` up to `JOY_DPAD_RIGHT`; axis constants are `JOY_AXIS_LEFT_X`, `JOY_AXIS_LEFT_Y`, `JOY_AXIS_RIGHT_X`, `JOY_AXIS_RIGHT_Y`, `JOY_AXIS_LEFT_TRIGGER` and `JOY_AXIS_RIGHT_TRIGGER`. Sticks usually return -1.0–1.0, triggers usually 0.0–1.0.

### 2.7 `Rect` and `Layout`: hit testing and immediate-mode layout

`Rect` is a value struct; `inset` / `offset` return new rectangles and leave the original untouched. `Layout` hands out rectangles in call order and keeps no widget tree; `row` / `column` create a full-width band / full-height band child layout.

```vox
using Code;
using Code.window;

void drawLayoutDemo(window.Window canvas) {
    window.Layout root = new window.Layout(canvas); // current window size as the outer box
    root.setDirection(window.Layout.VERTICAL);
    root.setAlign(window.Layout.ALIGN_START);
    root.setGap(8);
    root.setPadding(12);                // all four sides
    root.setPadding(12, 8);             // horizontal, vertical
    root.setPadding(12, 8, 12, 8);      // left, top, right, bottom
    root.resize(canvas.getWidth(), canvas.getHeight());
    root.reset();

    window.Rect bounds = root.bounds();
    window.Rect content = root.content();
    int cw = root.contentWidth();
    int ch = root.contentHeight();
    int rem = root.remaining();

    window.Layout header = root.row(56); // full-width band in a vertical layout
    window.Rect titleRect = header.next(260, 40, window.Layout.ALIGN_CENTER);
    window.Rect logoRect = header.next(40, 40);

    window.Layout body = root.sub(400, 240); // reserve an area and get an independent child layout
    body.setDirection(window.Layout.HORIZONTAL);
    window.Layout side = body.column(120);   // full-height band in a horizontal layout
    window.Rect sideRect = side.nextFill(40);
    window.Rect rest = root.nextRemaining(); // consume the remaining main-axis space
    root.spacer(8);
    window.Layout footer = root.row(32);
    window.Rect footerRect = footer.nextFill(28);

    // All Rect query/transform methods
    int right = titleRect.right();
    int bottom = titleRect.bottom();
    int cx = titleRect.centerX();
    int cy = titleRect.centerY();
    bool empty = titleRect.isEmpty();
    bool inside = titleRect.contains(window.mouseX(canvas), window.mouseY(canvas));
    bool overlap = titleRect.intersects(new window.Rect(0, 0, 100, 100));
    window.Rect inner = titleRect.inset(4);
    window.Rect inner4 = titleRect.inset(2, 2, 2, 2);
    window.Rect moved = titleRect.offset(8, 4);

    window.draw.roundRect(canvas, titleRect.x, titleRect.y, titleRect.width, titleRect.height,
                          6, window.Colors.PRIMARY, false, 1);
    window.draw.rect(canvas, inner.x, inner.y, inner.width, inner.height,
                     window.Colors.ACCENT, false, 1);
    window.draw.rect(canvas, moved.x, moved.y, moved.width, moved.height,
                     window.Colors.WARNING, false, 1);

    Debug.log(bounds.width, content.x, cw, ch, rem, logoRect.x, sideRect.x,
              rest.x, footerRect.x, right, bottom, cx, cy, empty, inside, overlap,
              inner4.width, inner.width);
}
```

`Rect.contains` uses an exclusive right/bottom edge (a point exactly at `x + width` or `y + height` is outside); `contains` / `intersects` are not the same as the collision module's "touching" variants. `Layout.nextFill(size)` fills the width in a vertical layout and the height in a horizontal one; `nextRemaining()` claims the rest of the main axis; `spacer(size)` skips a distance without returning a Rect.

### 2.8 `Colors` presets

`window.Colors` provides more than 100 static `Color` presets plus the construction helpers `rgb` / `rgba` / `hex`. Fields are mutable; use a helper or `new window.Color(...)` when you need an independent copy.

```vox
using Code;
using Code.window;

window.Window canvas = window.init(width=800, height=600, title="Colors");
window.Color primary = window.Colors.rgb(64, 160, 255);
window.Color shadow = window.Colors.rgba(0, 0, 0, 128);
window.Color link = window.Colors.hex(0x40A0FF);

canvas.fill(window.Colors.DARK_BG);
window.draw.rect(canvas, 20, 20, 200, 60, window.Colors.PANEL, true, 1);
window.draw.rect(canvas, 20, 90, 200, 60, primary, true, 1);
window.draw.rect(canvas, 20, 160, 200, 60, shadow, true, 1);
window.draw.text(canvas, "Link", 30, 240, link);
window.draw.text(canvas, "Success", 30, 270, window.Colors.SUCCESS);
window.draw.rect(canvas, 0, 0, 200, 320, window.Colors.BLACK_50, true, 1);
canvas.update();
canvas.quit();
window.quit();
```

Common groups: basics (`BLACK`, `WHITE`, `RED`, `BLUE`, `YELLOW`, ...), shades and grays (`GRAY`, `DARK_GRAY`, `LIGHT_BLUE`, ...), translucent colours (`CLEAR`, `BLACK_50`, `SHADOW`, `OVERLAY`, `FROST`, ...), and UI theme colours (`DARK_BG`, `PANEL`, `BORDER`, `TEXT`, `PRIMARY`, `SUCCESS`, `WARNING`, `DANGER`, `INFO`, ...). Because the Windows headers define `TRANSPARENT` and `ERROR` macros, the transparent colour is named `CLEAR` and the error colour is `DANGER` (with `ERROR_COLOR` kept as an alias).

---

## 3. `animation`: Frame-by-Frame Animation

`animation.Animation` only sequences an array of already-loaded `window.Image` frames. It does not load images and does not own the image handles. Import it explicitly with `using Code.window.animation;` and use `animation.Animation`.

```vox
using Code;
using Code.window;
using Code.window.animation;

window.Window canvas = window.init(width=800, height=600, title="Animation");
window.Clock clock = new window.Clock();

// Requires assets/walk_0.png … assets/walk_3.png
window.Image[] frames = [
    new window.Image(new File("assets/walk_" + (string)i + ".png"));
    int i in range(4)
];

animation.Animation walk = new animation.Animation(frames, fps=12.0, loop=true, autoPlay=true);
animation.Animation once = new animation.Animation(frames, 18.0, false, false); // do not auto-play

// Setters (safe during setup or at runtime)
walk.setFPS(14.0);
walk.setLoop(true);
walk.restart();
walk.pause();
walk.play();
walk.stop();              // stop and return to frame 0
once.setFrames(frames);   // replace the frame list and return to frame 0
once.setLoop(false);
once.play();

while (!canvas.shouldClose()) {
    if (window.message(window.QUIT, canvas)) break;
    double dt = clock.tick(60.0);
    canvas.fill(window.RGB(24, 24, 28));

    bool changed = walk.update(dt); // true when the frame advanced, wrapped or finished
    walk.draw(canvas, 80, 80);                   // top-left anchored
    walk.drawCentered(canvas, 420, 300, 96, 96); // centred on (centerX, centerY)

    // Queries
    window.Image current = walk.getFrame();   // current frame; empty Image when there are no frames
    window.Image second = walk.getFrameAt(1); // by index; empty Image when out of range
    int index = walk.getFrameIndex();
    int count = walk.getFrameCount();
    int fw = walk.getWidth();
    int fh = walk.getHeight();
    double fps = walk.getFPS();
    double duration = walk.getDuration();
    bool playing = walk.isPlaying();
    bool loop = walk.isLoop();

    // Change playback settings at runtime
    if (window.keyDown(window.KEY_SPACE)) {
        if (walk.isPlaying()) walk.pause(); else walk.play();
    }
    if (window.keyDown(window.KEY_R)) walk.restart();
    if (window.keyDown(window.KEY_S)) walk.stop();
    if (window.keyDown(window.KEY_Q)) walk.setFPS(24.0);
    if (window.keyDown(window.KEY_W)) walk.setLoop(!walk.isLoop());

    // One-shot: when finished, isFinished() is true and play() restarts from frame 0
    once.update(dt);
    once.draw(canvas, 620, 80, 64, 64);
    if (once.isFinished()) {
        Debug.log("one-shot finished", once.isPlaying());
        once.play();
    }
    if (window.keyDown(window.KEY_E)) once.setFrames(frames);
    if (window.keyDown(window.KEY_T)) once.setLoop(true);

    Debug.log(changed, index, count, fw, fh, fps, duration, playing, loop,
              current.getWidth(), second.getWidth());

    canvas.update();
}

// The animation does not own the frames; release them once the animation is no longer used
foreach (window.Image frame; frame in frames) {
    frame.quit();
}

canvas.quit();
window.quit();
```

Highlights: `fps <= 0` falls back to 12.0; a non-looping animation sets `isPlaying()` to false and `isFinished()` to true at its last frame; calling `play()` again restarts from frame 0. Each frame only needs `update(dt)` followed by `draw` or `drawCentered`; passing 0 for `width` / `height` uses the frame's natural size.

---

## 4. `audio`: Background Music and Sound Effects

`audio.Music` is for background music and `audio.Sound` for short effects. Both constructors take a `File`, not a string; a failed load raises `FileNotFoundException`. A default-constructed object has `handle == 0` and every method is a safe no-op. Neither class defines `_del_`, so call `destroy()` explicitly.

```vox
using Code;
using Code.window.audio;

// Requires assets/bgm.ogg and assets/click.wav
audio.Music bgm = new audio.Music(new File("assets/bgm.ogg"));
audio.Sound click = new audio.Sound(new File("assets/click.wav"));

audio.Music silentMusic = new audio.Music();   // empty object: handle = 0
audio.Sound silentSound = new audio.Sound();   // empty object: handle = 0

// ---- Music: low-level metadata and playback control ----
int64 musicHandle = bgm.getHandle();
double musicDuration = bgm.getDuration();
int64 musicFrames = bgm.getFrameCount();
int musicRate = bgm.getSampleRate();
int musicChannels = bgm.getChannels();
int musicVolume = bgm.getVolume();
List<float> musicPcm = bgm.getRawSamples();    // interleaved stereo float PCM snapshot

bgm.setVolume(70);                              // integer 0–100; 100 is the original volume
bgm.play(loop=true);
bool musicPlaying = bgm.isPlaying();
bgm.pause();
bool musicPaused = bgm.isPaused();
bgm.resume();
bgm.stop();

// ---- Sound: short effects ----
int64 soundHandle = click.getHandle();
double soundDuration = click.getDuration();
int64 soundFrames = click.getFrameCount();
int soundRate = click.getSampleRate();
int soundChannels = click.getChannels();
click.setVolume(80);
int soundVolume = click.getVolume();
click.play(loop=false);                         // effects currently play once regardless of loop
bool soundPlaying = click.isPlaying();
List<float> soundPcm = click.getRawSamples();
click.stop();

Debug.log(musicHandle, musicDuration, musicFrames, musicRate, musicChannels,
          musicVolume, musicPcm.size(), musicPlaying, musicPaused,
          soundHandle, soundDuration, soundFrames, soundRate, soundChannels,
          soundVolume, soundPlaying, soundPcm.size());

// Release before exit; calling destroy() again is safe
bgm.destroy();
click.destroy();
silentMusic.destroy();
silentSound.destroy();
```

Highlights: `Music.play(loop=true)` loops; after `pause()`, `resume()` continues from the paused position; `stop()` rewinds to the start; `Sound.play()` starts from the beginning each time. Volumes are integers from 0 to 100 and out-of-range values are clamped. `getRawSamples()` returns a snapshot of all decoded PCM as `List<float>` and can be large, so do not call it every frame.

---

## 5. `collision`: 2D Collision Detection

The collision module must be imported explicitly with `using Code.window.collision;`. Every function is called through `collision.` and returns `bool`. The origin is the top-left corner and `y` grows downwards. `isCollisionRectRect` does not count edge/corner contact as overlap; use `isCollisionRectRectTouching` when touching should count. Names containing `Line` or `PointLine` are aliases of the finite-segment functions.

```vox
using Code;
using Code.window;
using Code.window.collision;

window.Window canvas = window.init(width=800, height=600, title="Collision");
window.Clock clock = new window.Clock();

while (!canvas.shouldClose()) {
    if (window.message(window.QUIT, canvas)) break;
    clock.tick(60.0);
    canvas.fill(window.RGB(24, 24, 28));

    int px = window.mouseX(canvas);
    int py = window.mouseY(canvas);
    window.Rect player = new window.Rect(100, 80, 32, 48);
    window.Rect rock = new window.Rect(140, 90, 40, 40);

    // ---- Points, rectangles, circles, ellipses ----
    bool pointRect = collision.isCollisionPointRect(
        px, py, player.x, player.y, player.width, player.height);
    bool rectRect = collision.isCollisionRectRect(
        player.x, player.y, player.width, player.height,
        rock.x, rock.y, rock.width, rock.height);
    bool rectTouch = collision.isCollisionRectRectTouching(
        player.x, player.y, player.width, player.height,
        rock.x, rock.y, rock.width, rock.height);

    double cx = 260.0, cy = 160.0, cr = 24.0;
    bool pointCircle = collision.isCollisionPointCircle(px, py, cx, cy, cr);
    bool circleCircle = collision.isCollisionCircleCircle(260, 160, 24, 300, 180, 20);
    bool circleRect = collision.isCollisionCircleRect(
        cx, cy, cr, rock.x, rock.y, rock.width, rock.height);
    bool rectCircle = collision.isCollisionRectCircle(
        rock.x, rock.y, rock.width, rock.height, cx, cy, cr);
    bool pointEllipse = collision.isCollisionPointEllipse(px, py, cx, cy, 60.0, 30.0);
    bool rectInside = collision.isCollisionRectInsideRect(110, 90, 10, 10, 100, 80, 100, 100);
    bool circleInside = collision.isCollisionCircleInsideCircle(260, 160, 10, 260, 160, 30);

    // ---- Point vs segment, and segment vs segment / rectangle / circle ----
    double ax = 80.0, ay = 260.0, bx = 220.0, by = 260.0;
    double dx = 80.0, dy = 300.0, ex = 220.0, ey = 340.0;
    bool pointSegment = collision.isCollisionPointSegment(px, py, ax, ay, bx, by, 4.0);
    bool pointLine = collision.isCollisionPointLine(px, py, ax, ay, bx, by);
    bool segmentSegment = collision.isCollisionSegmentSegment(ax, ay, bx, by, dx, dy, ex, ey);
    bool lineLine = collision.isCollisionLineLine(ax, ay, bx, by, dx, dy, ex, ey);
    bool segmentRect = collision.isCollisionSegmentRect(
        ax, ay, bx, by, rock.x, rock.y, rock.width, rock.height);
    bool lineRect = collision.isCollisionLineRect(
        ax, ay, bx, by, rock.x, rock.y, rock.width, rock.height);
    bool segmentCircle = collision.isCollisionSegmentCircle(ax, ay, bx, by, cx, cy, cr);
    bool lineCircle = collision.isCollisionLineCircle(ax, ay, bx, by, cx, cy, cr);

    // ---- Triangles ----
    double tax = 80.0, tay = 360.0, tbx = 160.0, tby = 360.0, tcx = 120.0, tcy = 420.0;
    double tdx = 160.0, tdy = 380.0, tex = 240.0, tey = 380.0, tfx = 200.0, tfy = 440.0;
    bool pointTriangle = collision.isCollisionPointTriangle(
        px, py, tax, tay, tbx, tby, tcx, tcy);
    bool triangleTriangle = collision.isCollisionTriangleTriangle(
        tax, tay, tbx, tby, tcx, tcy, tdx, tdy, tex, tey, tfx, tfy);
    bool triangleRect = collision.isCollisionTriangleRect(
        tax, tay, tbx, tby, tcx, tcy, rock.x, rock.y, rock.width, rock.height);
    bool triangleCircle = collision.isCollisionTriangleCircle(
        tax, tay, tbx, tby, tcx, tcy, cx, cy, cr);

    // ---- Capsules (a segment skeleton with semicircular ends) ----
    double cax = 80.0, cay = 480.0, cbx = 220.0, cby = 480.0, capR = 12.0;
    bool pointCapsule = collision.isCollisionPointCapsule(px, py, cax, cay, cbx, cby, capR);
    bool capsuleCircle = collision.isCollisionCapsuleCircle(
        cax, cay, cbx, cby, capR, cx, cy, cr);

    if (rectRect || rectTouch) { Debug.log("player touches rock"); }
    Debug.log(pointRect, pointCircle, circleCircle, circleRect, rectCircle, pointEllipse,
              rectInside, circleInside, pointSegment, pointLine, segmentSegment, lineLine,
              segmentRect, lineRect, segmentCircle, lineCircle, pointTriangle,
              triangleTriangle, triangleRect, triangleCircle, pointCapsule, capsuleCircle);

    canvas.update();
}

canvas.quit();
window.quit();
```

Boundary rules: point tests include the boundary; `isCollisionRectRect` excludes edge/corner contact while `isCollisionRectRectTouching` includes it; circle-circle and circle-rectangle tangency count as hits; segment, triangle and capsule tests count contact as an intersection. Negative widths/heights or radii are normalised (or made absolute) in the functions that support them.

---

## 6. `screen`: Scenes and Screen Groups

`screen.Screen` is an empty base class with the `start()` / `update()` / `exit()` lifecycle hooks; subclass and override them. `screen.ScreenGroup` drives several scenes together. **ScreenGroup does not pump events**: keep calling `window.message(...)` in the main loop.

```vox
using Code;
using Code.window;
using Code.window.screen;

class MenuScreen(screen.Screen) {
    private int ticks = 0;

    override void start() { Debug.log("menu start"); }
    override void update() { self.ticks++; }
    override void exit() { Debug.log("menu exit", self.ticks); }
}

class GameScreen(screen.Screen) {
    override void start() { Debug.log("game start"); }
    override void update() { /* update the game world every frame */ }
    override void exit() { Debug.log("game exit"); }
}

window.Window canvas = window.init(width=800, height=600, title="Screens");
MenuScreen menu = new MenuScreen();
GameScreen game = new GameScreen();

screen.ScreenGroup group = new screen.ScreenGroup();
group.add(menu, game);                 // add one or more scenes at once
group.start();                         // calls start() on every scene and sets isOn to true
if (group.isOn()) { /* the group is running */ }

while (!canvas.shouldClose()) {
    if (window.message(window.QUIT, canvas)) break;
    canvas.fill(window.RGB(20, 20, 20));

    group.update();                    // every scene's update
    if (window.keyDown(window.KEY_M)) {
        group.remove(menu);            // remove one or more scenes by equality
    }

    canvas.update();
}

group.exit();                          // calls exit() on every scene and sets isOn to false
if (!group.isOn()) { /* the group is now off */ }

// A simple way to switch scenes is to build a fresh group
group = new screen.ScreenGroup();
group.add(game);
group.start();
group.update();
group.exit();

canvas.quit();
window.quit();
```

Highlights: `ScreenGroup` has no "switch immediately to this scene" API; either `exit()` and build a new group, or keep your own current-scene field and call its `update()` directly. Do not call `start()` / `exit()` repeatedly — the lifecycle callbacks fire again each time. Neither the group nor a `Screen` is thread-safe. `remove` compares derived screens by reference; rebuilding the group is usually the simplest way to switch scenes.

---

## 7. `turtle`: Turtle Graphics and Trails

Each pen-down movement adds a `turtle.PenSegment` to a `turtle.Pen`. Angles are in degrees: 0° points right and 90° points down (screen Y grows downwards). `draw(canvas)` only redraws the recorded trail and the cursor triangle; it does not clear the screen. For an animated trail, call `canvas.fill(...)` and then `pen.draw(canvas)`.

```vox
using Code;
using Code.window;
using Code.window.turtle;

window.Window canvas = window.init(width=800, height=600, title="Turtle");
turtle.Pen pen = new turtle.Pen(startX=400.0, startY=300.0); // starts facing right, pen down

pen.setColor(window.RGB(120, 200, 255));
pen.setThickness(3);
pen.setCursorColor(window.RGB(255, 100, 100));
pen.setCursorSize(8.0);
pen.showCursor(true);

// A square, then a pen-up move, then a diagonal stroke
pen.penDown();
for (int i = 0; i < 4; i++) {
    pen.forward(120);
    pen.turnRight(90);
}
pen.penUp();               // movement leaves no trail while the pen is up
pen.goto(100, 100);
pen.penDown();
pen.turnLeft(45);
pen.backward(40);          // equivalent to forward(-40)
pen.forward(80);
pen.goto(400, 300);

// Use trail segment data directly (all fields are public)
turtle.PenSegment seg = new turtle.PenSegment(
    100.0, 100.0, 220.0, 100.0, window.RGB(255, 0, 0), 2
);
double sx = seg.x1;
double sy = seg.y1;
double ex = seg.x2;
double ey = seg.y2;
window.Color segColor = seg.color;
int segThickness = seg.thickness;
seg.thickness = 4;
pen.showCursor(false);
Debug.log(sx, sy, ex, ey, segColor.a, segThickness);

while (!canvas.shouldClose()) {
    if (window.message(window.QUIT, canvas)) break;
    canvas.fill(window.RGB(15, 15, 15));

    pen.draw(canvas);      // draw the whole trail plus the optional cursor triangle
    if (window.keyDown(window.KEY_C)) pen.clear(); // erase the trail, keep position/heading/colours

    canvas.update();
}

canvas.quit();
window.quit();
```

The `PenSegment` constructor signature is `(double x1, double y1, double x2, double y2, Color color, int thickness)`. `Pen.clear()` does not change the position, heading, colours or thickness. `Pen`'s internal path list is private, so record your own `PenSegment` objects externally if you need custom rendering. `pen.showCursor(false)` hides only the turtle arrow, not the OS mouse cursor (that is `window.showCursor`).

---

## 8. `ui`: Interface Widgets

UI widgets use window pixel coordinates by default and normally run between `canvas.fill(...)` and `canvas.update()`. Widgets differ in their per-frame calling convention: some `update()` methods handle input and draw in one call, while others need `update()` followed by `draw()`. In addition, children of a `Panel` use coordinates relative to the panel content area and `add` requires `ref`.

> These UI examples were checked against the real source. The `ui.UI` base class and several `UIManager` methods in the older docs do not exist in the source and have been removed from the API docs; see [8.7](#87-documentation-vs-source-differences-not-counted-in-coverage). Only APIs that actually exist are used below.

### 8.1 Themes, buttons, labels, checkboxes, selects and switches

```vox
using Code;
using Code.window;
using Code.window.ui;

window.Window canvas = window.init(width=960, height=640, title="UI Basics");
window.Font font = new window.Font("Microsoft YaHei", 18);
// Button background assets; these files must exist
window.Image buttonImage = new window.Image("assets/button.png");
window.SVG buttonSvg = new window.SVG("assets/button.svg");

// ---- UITheme: default constructor, three presets, custom constructor, readable/writable fields ----
ui.UITheme defaultTheme = new ui.UITheme();
ui.UITheme lightTheme = ui.UITheme.light();
ui.UITheme darkTheme = ui.UITheme.dark();
ui.UITheme modernTheme = ui.UITheme.modernDark();
ui.UITheme customTheme = new ui.UITheme(
    window.RGB(40, 40, 44), window.RGB(60, 60, 66),
    window.RGB(0, 122, 204), window.RGB(240, 240, 240),
    borderRadius=6
);
customTheme.normalBg = window.Colors.PANEL;
customTheme.hoverBg = window.Colors.BORDER;
customTheme.activeBg = window.Colors.PRIMARY;
customTheme.disabledBg = window.Colors.DARK_GRAY;
customTheme.textColor = window.Colors.TEXT;
customTheme.disabledTextColor = window.Colors.TEXT_DISABLED;
customTheme.borderColor = window.Colors.BORDER;
customTheme.focusBorderColor = window.Colors.LINK;
customTheme.selectionBg = window.Colors.BLUE_50;
int cornerRadius = customTheme.borderRadius;
ui.UITheme fallbackTheme = ui.defaultUITheme; // the default for all widgets

// ---- Button ----
ui.Button button = new ui.Button(
    x=40, y=40, width=180, height=44, text="Click me", enabled=true
);
button.setPosition(40, 40);
int bx = button.getX();
int by = button.getY();
button.setFont(font);
button.setImage(buttonImage);   // an image takes precedence over SVG
button.setSvg(buttonSvg);
button.setEnabled(false);
button.setEnabled(true);
button.setTheme(modernTheme);
button.click();                 // simulated click: the next isClicked() returns true

// ---- Label ----
ui.Label label = new ui.Label(40, 100, 320, 32, "Settings");
label.setPosition(40, 100);
label.setText("Settings");
label.setTextSize(24);
label.setFontSize(22);
label.textAlign = 1;            // 1 = centred
label.theme = fallbackTheme;    // assign the theme through the public field
int lx = label.getX();
int ly = label.getY();

// ---- Checkbox ----
ui.Checkbox checkbox = new ui.Checkbox(40, 150, "Enable sound", true);
checkbox.setFont(font);
checkbox.setTheme(lightTheme);
checkbox.setChecked(true);

// ---- Select ----
ui.Select select = new ui.Select(40, 200, 200, 40);
select.setFont(font);
select.setTheme(darkTheme);
select.addOption("Low");
select.addOption("Medium");
select.addOption("High");

// ---- Switch ----
ui.Switch toggle = new ui.Switch(300, 200, 50, false);
toggle.setTheme(modernTheme);
toggle.setChecked(true);
toggle.toggle();                // flips back to false; demonstrates the toggle interface

bool drawOnly = false;          // set true to redraw only, without processing input this frame
while (!canvas.shouldClose()) {
    if (window.message(window.QUIT, canvas)) break;
    canvas.fill(window.RGB(24, 24, 28));

    // Button.update is a no-op; draw + isClicked is the standard pattern
    button.update(canvas);
    button.draw(canvas);
    bool clicked = button.isClicked(canvas);
    bool pressed = button.isPressed(canvas);
    bool hovered = button.isHovered(canvas);
    if (clicked) Debug.log("button clicked", bx, by, pressed, hovered);

    // Label.update is also a no-op; normally just call draw
    label.update(canvas);
    label.draw(canvas);

    if (drawOnly) {
        checkbox.draw(canvas);  // draw the current appearance only
        select.draw(canvas);
    } else {
        checkbox.update(canvas); // processes the click and draws
        select.update(canvas);   // handles expand/select and draws
    }
    bool checked = checkbox.isChecked();
    string selected = select.getSelected();

    // Switch: update handles interaction and animation, then draw
    toggle.update(canvas);
    toggle.draw(canvas);
    bool on = toggle.isChecked();

    Debug.log(cornerRadius, lx, ly, clicked, checked, selected, on);
    canvas.update();
}

buttonImage.quit();
buttonSvg.quit();
font.quit();
canvas.quit();
window.quit();
```

Highlights: `UITheme` objects can be shared; modifying their fields affects every widget referencing them. `Button`, `Label` and `ProgressBar` have an empty `update`, so `draw` or `update` can be used for them; `Checkbox`, `Select` and `Switch` handle drawing inside `update`, so a separate `draw` is only for redraw-only paths. `select.getSelected()` returns an empty string when there are no options; `Switch.checked` and `Checkbox.checked` can also be read directly.

### 8.2 Input, slider, progress bar, colour picker and list

```vox
using Code;
using Code.window;
using Code.window.ui;

window.Window canvas = window.init(width=1100, height=640, title="UI Inputs");
window.Font font = new window.Font("Microsoft YaHei", 18);
ui.UITheme theme = ui.UITheme.modernDark();

// These assets must exist
window.Image caretImage = new window.Image("assets/caret.png");
window.SVG caretSvg = new window.SVG("assets/caret.svg");
window.Image bananaImage = new window.Image("assets/banana.png");
window.SVG swordSvg = new window.SVG("assets/sword.svg");

// ---- Input ----
ui.Input input = new ui.Input(
    x=40, y=40, width=360, height=44,
    placeholder="Type here...", isMultiLine=false,
    allowSelectAll=true, allowUndoRedo=true, tabSpaces=4
);
input.setFont(font);
input.setTheme(theme);
input.setPassword(false);
input.setReadOnly(false);
input.setReadOnlyRange(0, 3, true);
bool posReadOnly = input.isPosReadOnly(0);
bool rangeReadOnly = input.isRangeReadOnly(0, 3);
input.setReadOnlyRange(0, 3, false); // clear the partial read-only range
input.setBlinkSpeed(500);
input.setCursorImage(caretImage);
input.setCursorSvg(caretSvg);
input.setText("Vox window");
input.setCursorPos(0);
input.insertAt(input.getCursorPos(), "Hello ");
input.selectAll();
bool hasSelection = input.hasSelection();
int selStart = input.getSelectionStart();
int selEnd = input.getSelectionEnd();
input.undo();
input.redo();
input.deleteSelection();            // delete the current selection

// ---- Slider ----
ui.Slider slider = new ui.Slider(40, 120, 300, max=100, val=30);
slider.setTheme(theme);
slider.setRange(0, 100);
slider.setValue(40);
float sliderValue = slider.getValue();

// ---- ProgressBar (horizontal and vertical) ----
ui.ProgressBar bar = new ui.ProgressBar(40, 170, 300, 20, val=0.25, showText=true, vertical=false);
bar.setTheme(theme);
bar.setFont(font);
bar.setValue(0.5);
float barValue = bar.getValue();
ui.ProgressBar vbar = new ui.ProgressBar(380, 120, 20, 120, vertical=true);
vbar.setValue(0.75);

// ---- ColorPicker ----
ui.ColorPicker picker = new ui.ColorPicker(40, 230, 280, false); // true = compact button
picker.setTheme(theme);
picker.selectedColor = window.Colors.ACCENT;

// ---- ListItem and ListBox ----
ui.ListItem item = new ui.ListItem("First item", null, null, true);
item.selected = true;
item.selectable = true;
Debug.log(item.text, item.selected);

ui.ListBox list = new ui.ListBox(400, 230, 320, 240, true, true);
list.setMultiSelect(true, true);
list.addItem("Apple");
list.addItem("Banana", bananaImage);
list.addItem("Sword", null, swordSvg, true);

bool drawOnly = false;              // set true to redraw only, without processing input this frame
while (!canvas.shouldClose()) {
    if (window.message(window.QUIT, canvas)) break;
    canvas.fill(window.RGB(24, 24, 28));

    // Input.update processes input and draws; Input.draw only draws
    if (drawOnly) {
        input.draw(canvas);
        picker.draw(canvas);
    } else {
        input.update(canvas);
        picker.update(canvas);
    }
    bool focused = input.isFocused;
    string currentText = input.getText();
    int cursorPos = input.getCursorPos();
    window.Color picked = picker.getColor();

    slider.update(canvas);          // process dragging
    slider.draw(canvas);            // draw
    bar.update(canvas);             // ProgressBar.update is a no-op
    bar.draw(canvas);
    vbar.update(canvas);
    vbar.draw(canvas);

    list.update(canvas);            // mouse, keyboard and wheel input
    list.draw(canvas);
    foreach (ui.ListItem selectedItem; selectedItem in list.getSelectedItems()) {
        Debug.log(selectedItem.text);
    }
    foreach (string selectedText; selectedText in list.getSelectedTexts()) {
        Debug.log(selectedText);
    }

    Debug.log(posReadOnly, rangeReadOnly, hasSelection, selStart, selEnd,
              focused, currentText, cursorPos, sliderValue, barValue, picked.a);
    canvas.update();
}

caretImage.quit();
caretSvg.quit();
bananaImage.quit();
swordSvg.quit();
font.quit();
canvas.quit();
window.quit();
```

Highlights: `Input.update` handles keyboard input and drawing internally. Once focused it supports arrow keys, Home/End, Shift selection, Ctrl+A/C/X/V and Ctrl+Z/Y; Enter inserts a line break in multiline mode and Tab inserts `tabSpaces` spaces. `isReadOnlyRange` / `isPosReadOnly` query partial read-only ranges. While a `Slider` is being dragged it sets the global `ui.ui_dragging` flag so other widgets do not react to the same drag. `ProgressBar.setValue` clamps to 0–1. `ColorPicker` with `onlyWindow=true` is a compact button that opens an advanced colour window. `ListBox` shows a scrollbar automatically when its content exceeds its height; `getSelectedItems()` / `getSelectedTexts()` return the current selection.

### 8.3 `Panel`: a draggable, resizable virtual window

Normal widgets can be placed inside a panel; child coordinates are relative to the panel content area, and children must be added as `panel.add(ref widget)`. Supported types: `Button`, `Input`, `Checkbox`, `Select`, `Label`, `ColorPicker`, `ProgressBar`, `Slider`, `Switch`, `ListBox`. A panel is not a clipping region. `Panel.update` forwards `update` to its children, so a following `Panel.draw` may draw widgets such as `Input` a second time after they already drew themselves in `update`.

```vox
using Code;
using Code.window;
using Code.window.ui;

window.Window canvas = window.init(width=1000, height=700, title="Panel");
window.Font titleFont = new window.Font("Microsoft YaHei", 20, bold=true);
// Title/body background assets (images take precedence over SVG)
window.Image titleImage = new window.Image("assets/panel_title.png");
window.SVG titleSvg = new window.SVG("assets/panel_title.svg");
window.Image bodyImage = new window.Image("assets/panel_body.png");
window.SVG bodySvg = new window.SVG("assets/panel_body.svg");

ui.Panel panel = new ui.Panel(80, 60, 440, 360, "Toolbox");
ui.Button okButton = new ui.Button(16, 16, 110, 34, "OK");
ui.Input nameInput = new ui.Input(16, 60, 200, 36, "Name...");
ui.Checkbox wrapCheck = new ui.Checkbox(16, 106, "Wrap", true);
ui.Select modeSelect = new ui.Select(16, 140, 160, 36);
modeSelect.addOption("Mode A");
ui.Label infoLabel = new ui.Label(16, 186, 200, 28, "Ready");
ui.Slider opacitySlider = new ui.Slider(210, 16, 180, max=100, val=100);
ui.ProgressBar progress = new ui.ProgressBar(16, 232, 300, 18, val=0.5);
ui.Switch enabledSwitch = new ui.Switch(210, 64, 50, true);
ui.ColorPicker picker = new ui.ColorPicker(210, 110, 180, false);
ui.ListBox recentList = new ui.ListBox(16, 264, 300, 70);
recentList.addItem("Recent file");

// Appearance: text, colours, images/SVG, title font
panel.setTitle("Toolbox");
panel.setTitleColor(window.RGB(38, 100, 180));
panel.setBodyColor(window.RGB(45, 45, 50));
panel.setBorderColor(window.RGB(90, 90, 100));
panel.setTitleTextColor(window.RGB(255, 255, 255));
panel.setCloseColor(window.RGB(220, 70, 70));
panel.setTitleImage(titleImage);
panel.setTitleSvg(titleSvg);
panel.setBodyImage(bodyImage);
panel.setBodySvg(bodySvg);
panel.setTitleFont(titleFont);
panel.setResizable(true);            // false disables corner resizing

// Children must be passed with ref: the panel operates on the originals, not copies
panel.add(ref okButton);
panel.add(ref nameInput);
panel.add(ref wrapCheck);
panel.add(ref modeSelect);
panel.add(ref infoLabel);
panel.add(ref opacitySlider);
panel.add(ref progress);
panel.add(ref enabledSwitch);
panel.add(ref picker);
panel.add(ref recentList);

panel.setPosition(120, 80);
panel.setSize(480, 420);
int panelX = panel.getX();
int panelY = panel.getY();
int panelW = panel.getWidth();
int panelH = panel.getHeight();
int childCount = panel.childCount();
panel.onClose(() => {
    Debug.log("panel closed");
});
panel.hide();
panel.show();                     // isVisible() is true after show

while (!canvas.shouldClose()) {
    if (window.message(window.QUIT, canvas)) break;
    canvas.fill(window.RGB(24, 24, 28));
    panel.update(canvas);         // forwards update to every child
    panel.draw(canvas);
    if (window.keyDown(window.KEY_F4)) panel.hide();
    if (window.keyDown(window.KEY_F5)) panel.show();
    if (window.keyDown(window.KEY_F6)) panel.setSize(540, 460);
    if (window.keyDown(window.KEY_F7)) panel.setPosition(panelX + 20, panelY + 20);
    bool visible = panel.isVisible();
    Debug.log(panelW, panelH, childCount, visible);
    canvas.update();
}

panel.close();                    // hides the panel and calls the onClose callback
panel.clear();                    // remove all children
panel.hide();
panel.show();
panel.close();

titleImage.quit();
titleSvg.quit();
bodyImage.quit();
bodySvg.quit();
titleFont.quit();
canvas.quit();
window.quit();
```

Highlights: Panel's `add` supports ten widget types through concrete overloads; there is no generic `add(UI)`. Disable corner resizing with `setResizable(false)`. `setSize` enforces a minimum of 160×100; hovering a corner switches to the resize cursor. Child coordinates are already relative, so do not add `panel.x/y`. Widget and panel lifetimes must cover the entire usage period. The `onClose` callback runs on `close()`, but not on `hide()`.

### 8.4 `MessageBox`, `SystemMessageBox` and `FileDialog`

All three are blocking interfaces: a dialog or file picker pauses the main loop. Call them from a button click or an explicit user action, **never every frame**. `MessageBox` is an in-app custom-drawn dialog; `SystemMessageBox` / `FileDialog` are native OS interfaces.

```vox
using Code;
using Code.window;
using Code.window.ui;

void showDialogs(window.Window canvas, ui.UITheme theme) {
    // In-app message box: returns the clicked button's text; empty string if the window closes
    string infoResult = ui.MessageBox.info(
        canvas, "Information", "Operation completed.", ["Continue"], theme, 120, 80
    );
    if (infoResult == "Continue") Debug.log("continue");

    string errorResult = ui.MessageBox.error(
        canvas, "Error", "Could not load the file.", ["Retry", "Cancel"]
    );
    string warningResult = ui.MessageBox.warning(
        canvas, "Warning", "Discard unsaved changes?", ["Discard", "Keep editing"]
    );
    string succeedResult = ui.MessageBox.succeed(
        canvas, "Done", "The file was saved.", ["OK"]
    );

    // Native OS message boxes
    string nativeInfo = ui.SystemMessageBox.info(
        canvas, "Hint", "Native information box.", ["OK"]
    );
    string nativeWarning = ui.SystemMessageBox.warning(
        canvas, "Warning", "Continue?", ["Yes", "No"]
    );
    string nativeError = ui.SystemMessageBox.error(
        canvas, "Error", "Load failed.", ["OK"]
    );
    int infoType = ui.SystemMessageBox.TYPE_INFO;        // 0x1
    int warningType = ui.SystemMessageBox.TYPE_WARNING;  // 0x2
    int errorType = ui.SystemMessageBox.TYPE_ERROR;      // 0x10

    // FileDialog: false selects files, true selects folders; the list holds extension filters
    ui.FileDialog fileDialog = new ui.FileDialog(
        false, ["*.v", "*.vox"], "Select a Vox file"
    );
    bool isFolderMode = fileDialog.isFolder;
    List<string> filters = fileDialog.extensions;
    string dialogTitle = fileDialog.title;
    File file = fileDialog.open();
    if (file.path() != "") {
        Debug.log("selected", file.path());
    } else {
        Debug.log("file selection cancelled");           // cancel returns File("")
    }

    ui.FileDialog folderDialog = new ui.FileDialog(true, [], "Select project folder");
    File folder = folderDialog.open();
    if (folder.path() == "") Debug.log("folder selection cancelled");

    Debug.log(errorResult, warningResult, succeedResult, nativeInfo, nativeWarning,
              nativeError, infoType, warningType, errorType, isFolderMode,
              filters.size(), dialogTitle, folder.path());
}

window.Window canvas = window.init(width=800, height=600, title="Dialogs");
ui.UITheme theme = ui.UITheme.modernDark();
window.Clock clock = new window.Clock();

while (!canvas.shouldClose()) {
    if (window.message(window.QUIT, canvas)) break;
    clock.tick(60.0);
    canvas.fill(window.RGB(24, 24, 28));

    // Open only on an explicit key press; never call dialogs unconditionally every frame
    if (window.keyDown(window.KEY_F1)) {
        showDialogs(canvas, theme);
    }

    canvas.update();
}

canvas.quit();
window.quit();
```

Highlights: the four `MessageBox` entry points `info` / `error` / `warning` / `succeed` share one implementation and differ only in semantic naming; they accept a custom `UITheme` plus `posX` / `posY` (-1 centres automatically). The button list is rendered vertically and the return value is the clicked button's caption. `SystemMessageBox.TYPE_INFO` / `TYPE_WARNING` / `TYPE_ERROR` are the icon-type constants. `FileDialog` ignores extensions in folder mode and returns an empty `path()` when cancelled.

### 8.5 `ContextMenu`: right-click menu with submenus

Every leaf callback must return `bool`: `true` accepts the selection and closes the menu, `false` keeps it open. Groups only open a submenu and never run a leaf callback.

```vox
using Code;
using Code.window;
using Code.window.ui;

window.Window canvas = window.init(width=960, height=640, title="Context Menu");
window.Font menuFont = new window.Font("Microsoft YaHei", 16);
ui.UITheme menuTheme = ui.UITheme.dark();
window.Clock clock = new window.Clock();

ui.ContextMenu menu = new ui.ContextMenu();
menu.setTheme(menuTheme);
menu.setFont(menuFont);
menu.setWidth(220);
menu.setRowHeight(30);
menu.setDirection(1);            // 1 = submenus open to the right, -1 = to the left

menu.add("Direct action", bool() => {
    Debug.log("direct action");
    return true;                 // accept and close
});
menu.addSeparator();
int group1 = menu.addGroup("Group 1");              // returns the group id
int group2 = menu.addGroupTo(group1, "Group 2");    // nested group
menu.addTo(group2, "Nested action", bool() => {
    return true;
});
menu.add("Keep open", bool() => {
    return false;                // keep the menu open
});

while (!canvas.shouldClose()) {
    if (window.message(window.QUIT, canvas)) break;
    clock.tick(60.0);
    canvas.fill(window.RGB(24, 24, 28));

    if (window.keyDown(window.KEY_F2)) {
        menu.openAt(window.mouseX(canvas), window.mouseY(canvas));
    }
    if (window.keyDown(window.KEY_F3)) menu.openAtMouse(canvas);
    if (menu.handleRightClick(canvas)) { /* the right click opened/closed the menu */ }

    menu.update(canvas);
    menu.draw(canvas);

    if (menu.hasSelection()) {
        List<string> path = menu.getSelected();   // full path: group names + leaf name
        List<string> taken = menu.takeSelected(); // return the path and clear the selection
        Debug.log(path.size(), taken.size());
    }

    canvas.update();
}

menuFont.quit();
canvas.quit();
window.quit();
```

Highlights: `getSelected()` returns the current full path (`List<string>`); `takeSelected()` returns the same path and clears the selection; use `hasSelection()` to test. `handleRightClick(canvas)` is the right-click open/close convenience; you can also open with `openAt(x, y)` or `openAtMouse(canvas)`. Set `setTheme` / `setFont` / `setWidth` / `setRowHeight` before opening.

### 8.6 `UIManager` (the real source interface)

The real `ui.UIManager` only has the interface shown here: `add(ref concrete widget)`, `draw(Window)`, `update(Window)`, `setPosition(index, x, y)` and `count()`. It captures the original widgets through `ref` closures, so `manager.setPosition(...)` below moves the original `ok` / `gain`. There is no generic `add(UI)`, `get`, `addAll`, `setVisible`, etc.

```vox
using Code;
using Code.window;
using Code.window.ui;

window.Window canvas = window.init(width=900, height=600, title="UIManager");
window.Clock clock = new window.Clock();
ui.Button ok = new ui.Button(20, 20, 120, 40, "OK");
ui.Slider gain = new ui.Slider(20, 80, 200, max=100, val=50);
ui.Checkbox mute = new ui.Checkbox(20, 130, "Mute", false);

ui.UIManager manager = new ui.UIManager();
manager.add(ref ok);
manager.add(ref gain);
manager.add(ref mute);

while (!canvas.shouldClose()) {
    if (window.message(window.QUIT, canvas)) break;
    clock.tick(60.0);
    canvas.fill(window.RGB(24, 24, 28));

    manager.update(canvas);      // update in insertion order
    manager.draw(canvas);

    if (ok.isClicked(canvas)) {
        manager.setPosition(0, 240, 20); // index must follow insertion order
    }
    if (gain.getValue() > 80.0) {
        manager.setPosition(1, 20, 80);
    }
    int count = manager.count();
    int okX = ok.getX();             // ref operates on the original widget
    Debug.log(count, okX, mute.isChecked());

    canvas.update();
}

canvas.quit();
window.quit();
```

`add` requires an addressable variable/field and an explicit `ref`; do not write `manager.add(new ui.Button(...))` or `manager.add(ref expression)`. The concrete types with source overloads are `Button`, `Select`, `Input`, `Checkbox`, `Label`, `ProgressBar`, `Slider`, `Switch`, `ListBox`, `Panel`, `ColorPicker` and `ContextMenu`. `ContextMenu` has no position interface, so `setPosition` on its index has no real movement effect (the source `_positions` list can get out of sync with `_draws` after a `ContextMenu` is added); this is a boundary of the current implementation worth noting.

### 8.7 Documentation vs source differences (not counted in coverage)

These examples were checked item by item against `Lib/Code/window/ui.v`. The following items appeared in the older UI API docs but do not exist in the source (or do not hold for all widgets); the API docs have now been corrected. They are therefore **not** called in the examples above and are **not** included in the coverage statistics below:

- The common base class `ui.UI` described in the older docs does not exist in the real source. The `UI` methods `setVisible(bool)` and `containsPoint(x, y)` have no implementation anywhere in the UI source.
- `setSize`, `getWidth`, `getHeight`, `isVisible`, `show` and `hide` exist only on `ui.Panel`, not as common methods on every UI widget; do not call them on `Button` / `Input` and so on. `setPosition` / `getX` / `getY` exist on most concrete widgets, but `ContextMenu` does not have those three methods, and there is no unified `ui.UI` base class.
- The `ui.UIManager` methods `addAll(*UI)`, `get(index)`, `setVisible(index, bool)`, `setVisibleAll(bool)`, `hitTest(x, y)`, `isEmpty()` and `clear()` do not exist in the source.
- The older docs said `UIManager.add` stores a copy of the widget, but the source captures the original through a `ref` closure. The docs sample `manager.add(new ui.Button(...))` also lacks `ref`; the source signature requires `manager.add(ref button)`.
- The actual `UIManager` interface is only `add(ref concrete widget)` (twelve concrete widget overloads), `draw(Window)`, `update(Window)`, `setPosition(index, int x, int y)` and `count()`. Section 8.6 follows these real interfaces.

Apart from those corrected legacy entries, every public method listed in the seven window API docs has a matching source signature and is actually called in a code block above. The API docs have been updated to match the source.

---

## 9. Method Coverage Index

The table counts by "owning class/module + method name": the same method name in different classes counts separately, overloads count once, and constructors, fields and constants are not counted. Every entry in the table is actually called in a Vox code block above (except the legacy documentation-only entries excluded in 8.7, which have been corrected).

| Module | Group | Method entries |
|---|---|---:|
| `window` | `Window` instance methods | 41 |
| | Module-level functions (`init`, `message`, keyboard, mouse, `RGB`/`RGBA`, ...) | 31 |
| | `Font` | 4 |
| | `draw` (`Draw`) | 13 |
| | `Image` | 12 |
| | `SVG` | 6 |
| | `Video` | 20 |
| | `Clock` | 2 |
| | `Joystick` | 5 |
| | `Rect` | 9 |
| | `Layout` | 18 |
| | `Colors` | 3 |
| | **Subtotal** | **164** |
| `animation` | `Animation` | 21 |
| `audio` | `Music` 15 + `Sound` 12 | 27 |
| `collision` | 24 collision functions | 24 |
| `screen` | `Screen` 3 + `ScreenGroup` 6 | 9 |
| `turtle` | `Pen` | 14 |
| `ui` | `UITheme` 3, `Button` 11, `Input` 24, `Checkbox` 6, `Select` 6, `Label` 5, `ColorPicker` 4, `MessageBox` 4, `SystemMessageBox` 3, `ProgressBar` 6, `Slider` 6, `Switch` 6, `ListBox` 6, `Panel` 28, `ContextMenu` 18, `UIManager` 5, `FileDialog` 1 | 142 |
| **Total** | | **401** |

Notes: `Button.update`, `Label.update` and `ProgressBar.update` are no-op implementations that the docs mention and the source actually has, so each counts as one entry. Panel's `add` counts once as a method name (the source has ten concrete-type overloads; 8.3 demonstrates all of them), while `UIManager.add` counts separately (twelve overloads; 8.6 demonstrates three). `Input.setReadOnlyRange` is called with both `ro=true` and `ro=false` but counts once; likewise the two `Rect.inset` overloads count once. The UI/UIManager methods listed in the docs but absent from the source are excluded from the 401 entries; see 8.7. `FileDialog.open` is called in section 8.4 and counts as one entry.

---

## 10. Summary

### 10.1 Typical flow

1. **Import what you need**: the core via `using Code.window;`; animation, audio, collision, screen, turtle and UI via their own explicit imports. Do not drop the `window.` prefix for the core or the module prefixes for the others.
2. **Initialise**: `window.init(...)` creates the window and `new window.Clock()` provides timing. Load images, SVG, fonts and audio as needed. Enter scenes with `ScreenGroup.start()`. Configure themes, fonts and options on UI widgets before entering the main loop.
3. **Each frame**: call `window.message(window.QUIT, canvas)` first (at least once per frame), then `clock.tick(...)` to get `dt` and reset edge input. Read input and update state (`animation.update(dt)`, `video.update()`, `group.update()`, each widget's `update`). Clear and draw (`canvas.fill` → `draw.*` / `animation.draw` / `pen.draw` / UI `draw`), then call `canvas.update()` to submit.
4. **Clean up**: `group.exit()`, close panels/menus, release manually-managed `Image` / `SVG` / `Font` and `audio` objects, and finally call `canvas.quit()` and `window.quit()`. `Video`, `Joystick` and `Clock` use reference-counted `_del_` and need no manual `quit()` (and video has none).

### 10.2 Choosing an API

- **Window configuration**: create with `window.init`; use `Window` instance methods to change the title/size/opacity/fullscreen at runtime. For pixel-level work use `getPixel` / `setPixel` / `getRawPixels` / `setRawPixels` and remember the `0xAABBGGRR` layout.
- **Input**: use `keyDown` for a one-shot trigger, `pressed` for continuous movement and `keyRepeated` for auto-repeat. Mouse buttons go through the same three queries. `ANY_KEY` is only a pseudo code for `message` and the four keyboard queries.
- **Drawing**: shapes use `window.draw.*`; text measurement uses `draw.measureText`; image/SVG transforms live on the object and apply automatically at draw time. Pair `setClip` with `resetClip`.
- **Resources**: `Image.crop` / `slice` return new objects while `cropSelf` / `sliceSelf` modify in place. Call `Font.quit`, `Image.quit` and `SVG.quit` yourself. A copied `Video` shares the player; construct again for an independent one. `Music` suits looping background tracks, `Sound` suits short effects that restart from the beginning.
- **Animation**: `Animation` only plays preloaded frames. Use `loop=true` for idle loops and `loop=false, autoPlay=false` for one-shots; when `isFinished()` becomes true, call `play()` to replay.
- **Collision**: choose by shape: `isCollisionPoint*` / `isCollision*Rect` / `isCollisionCircle*` for points, rectangles, circles and ellipses; finite segments use `Segment*` with `Line*` aliases; use `isCollisionRectRectTouching` when edge/corner contact counts; capsules use `isCollisionPointCapsule` / `isCollisionCapsuleCircle`.
- **Scenes**: keep your own current-scene field for a single scene; use `ScreenGroup` to drive several scenes together. It does not pump messages; `exit()` and rebuild the group to switch.
- **Turtle**: `forward` / `backward` / `turnLeft` / `turnRight` / `goto` move and record; `penUp` / `penDown` control whether a trail is left; `draw` only redraws and does not clear; `clear` clears the trail without resetting position or heading.
- **UI**: `Button` / `Label` / `ProgressBar` have empty `update`, so just `draw`. `Checkbox` / `Select` / `ColorPicker` / `Slider` handle interaction and draw inside `update`. `Switch` / `ListBox` / `Panel` / `ContextMenu` follow the `update` then `draw` order shown above. `MessageBox` / `SystemMessageBox` / `FileDialog` are blocking and should be triggered only by explicit user actions. `Panel.add` and `UIManager.add` require `ref`.

### 10.3 Common pitfalls

1. **Forgetting `message` or `canvas.update()`**: the former leaves keyboard/mouse/wheel/drop state stale; the latter leaves the back buffer invisible. Call both each frame.
2. **Mixing edges with state**: using `keyDown` for "move while held" only moves for one frame; use `pressed`. `ANY_KEY` is not a real hardware key code.
3. **Mixing manual release with reference counting**: `Image`, `SVG` and `Font` need `quit()`; `Video`, `Joystick` and `Clock` use `_del_`, and video must not be released manually. The animation does not own its frames, so stop using it before quitting frame images.
4. **Coordinates and boundaries**: window pixels start at the top-left with `y` growing down. `Rect.contains` excludes the right/bottom edges. `collision.isCollisionRectRect` excludes contact, while `isCollisionRectRectTouching` includes it. Turtle angles: 0° right, 90° down.
5. **Draw order and clearing**: `fill` first, then draw. `pen.draw`, `animation.draw` and widget `draw` do not clear for you. Forgetting `resetClip` after `setClip` affects all later drawing.
6. **Blocking and per-frame calls**: `MessageBox` / `SystemMessageBox` / `FileDialog.open()` block the event loop; do not call them unconditionally each frame or from inside `draw`. Audio `getRawSamples()` and video `getFrameImage()` return snapshots — call them when needed, not unconditionally every frame.
7. **Corrected legacy UI entries**: do not use the non-existent `ui.UI` / `UIManager` methods listed in 8.7. `UIManager.add` needs `ref` and operates on the original widget. Set Panel position/options/themes before the main loop; after adding widgets to a Panel, use coordinates relative to its content area.
8. **No collision functions in the `window` core**: import `Code.window.collision;` and call `collision.*`; `window.isCollision...` does not exist. The same applies to animation, audio, turtle, screen and UI — import each module explicitly.


