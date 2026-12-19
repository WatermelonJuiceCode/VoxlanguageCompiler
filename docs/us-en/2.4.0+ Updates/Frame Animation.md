# Frame-by-Frame Animation (2.4.0)

2.4.0 adds the lightweight `window.animation` module in the separate file `Lib/Code/window/animation.v`.

Import it explicitly:

```vox
using Code;
using Code.window;
using Code.window.animation;
```

Main class: `animation.Animation`.

```vox
window.Image[] frames = [
    new window.Image(new File("../assets/img/expl" + (string)i + ".png"));
    int i in range(9)
];

// frames, fps, loop, autoPlay
animation.Animation boom = new animation.Animation(frames, 18.0, false, false);
boom.play();

// Each game frame
boom.update(dt);
boom.drawCentered(canvas, x, y, 80, 80);
```

Main methods:

- `update(dt)`: advance by seconds; returns whether a frame advanced, wrapped or finished;
- `draw(win, x, y, width=0, height=0)` and `drawCentered(...)`: draw the current frame;
- `play()` / `pause()` / `stop()` / `restart()`: playback control;
- `getFrame()`, `getFrameAt(index)`, `getFrameIndex()`, `getFrameCount()`, `getWidth()`, `getHeight()`, `getFPS()`, `getDuration()`, `isPlaying()`, `isFinished()`, `isLoop()`: queries;
- `setFrames(frames)`, `setFPS(fps)`, `setLoop(loop)`: settings.

It only sequences preloaded `window.Image` frames; it does not tween, ease, load or destroy images. With `loop=false` it is a one-shot animation: after the last frame `isFinished()` is `true`, and calling `play()` again restarts from frame 0.

Full API: `docs/us-en/API/window/animation.md`.
