# Animation — Frame-by-Frame (window/animation.v)

`Code.window.animation` is a lightweight **frame-by-frame** animation module for `window`. It only sequences a set of already-loaded `window.Image` frames; it does not tween, interpolate or animate paths.

This module is not exposed by `using Code.window;` alone. Import it explicitly:

```vox
using Code;
using Code.window;
using Code.window.animation;
```

> Access through `animation.`: `animation.Animation`.

---

## 1. Quick Start

```vox
using Code;
using Code.window;
using Code.window.animation;

window.Image[] frames = [
    new window.Image(new File("../assets/img/rock" + (string)i + ".png"));
    int i in range(3)
];

animation.Animation anim = new animation.Animation(frames, 10.0, true);

// Once per game frame
anim.update(dt);
anim.draw(canvas, x, y);
// Or center it and scale to a given size:
// anim.drawCentered(canvas, centerX, centerY, 80, 40);
```

`new animation.Animation(frames, fps=12.0, loop=true, autoPlay=true)` starts playing immediately by default.

---

## 2. Constructor and Methods

### `new animation.Animation(frames, fps=12.0, loop=true, autoPlay=true)`

| Parameter | Type | Default | Description |
|---|---|---|---|
| `frames` | `window.Image[]` | — | Frames in play order |
| `fps` | `double` | `12.0` | Frames per second; `<= 0` falls back to `12.0` |
| `loop` | `bool` | `true` | Loop playback |
| `autoPlay` | `bool` | `true` | Start playing immediately on construction |

### Playback control

| Method | Description |
|---|---|
| `play()` | Start/resume playback; a finished non-looping animation restarts from frame 0 |
| `pause()` | Pause and keep the current frame |
| `stop()` | Stop and return to frame 0 |
| `restart()` | Restart playback from frame 0 |

### Update and draw

| Method | Description |
|---|---|
| `update(dt)` | Advance by `dt` seconds (`double`); returns whether the frame advanced, wrapped or finished (`bool`) |
| `draw(win, x, y, width=0, height=0)` | Draw current frame with top-left at `(x, y)`; a width/height of `0` keeps the natural size |
| `drawCentered(win, centerX, centerY, width=0, height=0)` | Draw current frame centered at `(centerX, centerY)` |

### State and queries

| Method | Returns | Description |
|---|---|---|
| `getFrame()` | `window.Image` | Copy of the current frame; empty Image when there are no frames |
| `getFrameAt(index)` | `window.Image` | Copy of a frame by index; empty Image when out of range |
| `getFrameIndex()` | `int` | Current zero-based frame index |
| `getFrameCount()` | `int` | Number of frames |
| `getWidth()` / `getHeight()` | `int` | Pixel size of current frame; 0 when there are no frames |
| `getFPS()` | `double` | Current frames per second |
| `getDuration()` | `double` | Seconds for one full playback |
| `isPlaying()` | `bool` | Whether playback is running |
| `isFinished()` | `bool` | Whether a non-looping animation reached its last frame |
| `isLoop()` | `bool` | Whether looping is enabled |

### Changing settings

| Method | Description |
|---|---|
| `setFrames(frames)` | Replace the frame list and return to frame 0 |
| `setFPS(fps)` | Change frames per second; `<= 0` falls back to `12.0` |
| `setLoop(loop)` | Enable/disable looping; enabling loop clears the finished flag |

---

## 3. Looping and One-Shot Animations

```vox
// Looping: idle, flight and other sustained animations
animation.Animation fly = new animation.Animation(frames, 12.0, true);

// Non-looping: explosion, hit and other one-shot animations
animation.Animation explosion = new animation.Animation(explosionFrames, 18.0, false, false);
explosion.play(); // start when needed
```

After a non-looping animation reaches its last frame:

```vox
explosion.isPlaying();  // false
explosion.isFinished(); // true
```

Calling `explosion.play()` again restarts it from frame 0.

---

## 4. Notes

- The animation only switches frames; it does **not** load images. Load images with `new window.Image(...)`.
- The animation does not own image handles. Call `Image.quit()` after the animation is no longer used; do not `quit()` frames while the animation is still playing.
- Call `update(dt)` once per game frame; `dt` can come directly from `window.Clock.tick()`.
- It does not auto-scale to the window. In `draw`, passing `0` uses the natural size; a non-zero width/height scales that call.
