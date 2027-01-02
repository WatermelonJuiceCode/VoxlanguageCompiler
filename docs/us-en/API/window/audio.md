# Audio（window/audio.v）

`Code.window.audio` provides two classes for audio playback: background‑music `Music` and short‑sound‑effect `Sound`.

```
using Code;
using Code.window.audio;
```

> 
> Access audio objects via `audio.`: `audio.Music`, `audio.Sound`.

## 1. Quick Start

```
using Code;
using Code.window.audio;
// Background music
audio.Music bgm = new audio.Music(new File("assets/bgm.mp3"));
bgm.setVolume(80);
bgm.play(loop=true);
// Sound effect
audio.Sound hit = new audio.Sound(new File("assets/hit.wav"));
hit.play();
// Release resources on exit
bgm.destroy();
hit.destroy();
```

> 
> Constructor accepts **`File`** instance, not raw string path.
> Valid syntax: `new audio.Music(new File("bgm.mp3"))`; path resolution follows `File` rules.

## 2. `audio.Music` (Background Music)

### 2.1 Constructors

```
audio.Music music = new audio.Music(new File("bgm.mp3"));
audio.Music empty = new audio.Music();          // Null‑placeholder object, handle = 0
```

| Method | Description |
| --- | --- |
| `play(bool loop = false)` | Begin playback; `loop = true` enables infinite repeat |
| `pause()` | Suspend playback |
| `resume()` | Resume from paused position |
| `stop()` | Halt playback; typically rewinds to audio start |
| `setVolume(int volume)` | Set playback volume (integer; effective range determined by audio backend) |
| `destroy()` | Free underlying music resource |

Method calls on empty placeholder objects (`handle == 0`) are safe no‑ops.

### 2.2 Example: Main‑Menu BGM

```
audio.Music menuBgm = new audio.Music(new File("assets/menu.ogg"));
menuBgm.setVolume(60);
menuBgm.play(loop=true);
// Switch to in‑game music
menuBgm.stop();
audio.Music gameBgm = new audio.Music(new File("assets/game.ogg"));
gameBgm.play(loop=true);
```

## 3. `audio.Sound` (Sound Effects)

### 3.1 Constructors

```
audio.Sound sound = new audio.Sound(new File("hit.wav"));
audio.Sound empty = new audio.Sound();
```

| Method | Description |
| --- | --- |
| `play(bool loop = false)` | Trigger sound playback; loop rarely used for short effects |
| `stop()` | Halt playing sound instance |
| `destroy()` | Free sound‑effect resource |

### 3.2 Example: Click / Collision SFX

```
audio.Sound click = new audio.Sound(new File("assets/click.wav"));
if (button.isClicked(canvas)) {
    click.play();
}
```

## 4. Resource Lifecycle

`Music` / `Sound` lack automatic `_del_` destructor. Explicitly call `destroy()` before program exit:

```
window.quit();          // or canvas.quit();
bgm.destroy();
hit.destroy();
```

Long‑running programs that repeatedly instantiate audio objects will leak backend handles if `destroy()` is omitted.

## 5. Implementation Status (2.4.0)

Starting in 2.4.0, `vox_music_*` / `vox_sound_*` use a real audio backend:

- FFmpeg decodes OGG Vorbis, MP3, WAV, FLAC and other formats supported by the bundled FFmpeg build. OGG (`.ogg`) is supported and tested;
- SDL3 sends PCM to the default playback device;
- `play(bool loop=false)`, `pause()`, `resume()`, `stop()`, `setVolume(int)` and `destroy()` all work;
- `Music` resumes from its paused position; `stop()` rewinds to the beginning; `loop=true` repeats;
- `Sound` is intended for short effects; each `play()` starts from the beginning and plays once;
- `setVolume(volume)` accepts an integer from 0 to 100 (values outside are clamped); 100 is the original volume.

If construction throws `FileNotFoundException: Cannot load audio: ...`, check the path, whether FFmpeg supports the codec, and whether the system has an available playback device.
## 6. Frequently Asked Questions

**Q：`new audio.Music("bgm.mp3")` reports type‑mismatch compile error？**
A：Constructor expects `File` instance. Write `new audio.Music(new File("bgm.mp3"))`.

**Q：How to enable looped playback？**
A：Use `music.play(loop=true)`. `Sound.play()` also accepts loop argument though seldom used for SFX.

**Q：What is valid volume numeric range？**
A：`setVolume(int)` uses an integer volume from 0 to 100. Use `stop()` / `pause()` for immediate muting.

---

# Screen Scene Management（window/screen.v）

`Code.window.screen` supplies minimal scene‑abstraction types:

- `Screen`: base scene‑class with three lifecycle callbacks `start` / `update` / `exit`.
- `ScreenGroup`: container to aggregate multiple `Screen` instances and forward lifecycle events uniformly.

Designed for main‑menu, game levels, pause‑screen, settings‑page scene transitions.

```
using Code;
using Code.window.screen;
```

> 
> Access types under `screen.` namespace: `screen.Screen`, `screen.ScreenGroup`.

## 1. `screen.Screen`

`Screen` is base class with empty default implementations:

```
class Screen {
    self _init_();
    void start()  { /* Invoked once when scene becomes active */ }
    void update() { /* Invoked every frame while scene active */ }
    void exit()   { /* Invoked once when scene deactivates */ }
}
```

### 1.1 Lifecycle Table

| Method | Invocation Timing |
| --- | --- |
| `start()` | Runs one time on scene activation; perform one‑shot initialization |
| `update()` | Executes every frame as long as scene is active |
| `exit()` | Runs one time upon scene deactivation; release scene‑local resources |

### 1.2 Custom Scene Subclass Example

```
using Code;
using Code.window.screen;
class MenuScreen(screen.Screen) {
    private int tick = 0;
    override void start() {
        Debug.log("Enter main menu");
    }
    override void update() {
        self.tick++;
    }
    override void exit() {
        Debug.log("Leave main menu");
    }
}
```

- Inheritance syntax: `class YourSceneName(screen.Screen)`.
- Use `override` keyword for overridden lifecycle methods.
- Add custom fields, constructors and helper methods freely.

## 2. `screen.ScreenGroup`

### 2.1 Methods

| Method | Description |
| --- | --- |
| `add(*Screen screens)` | Append one or multiple scene objects to group |
| `remove(*Screen screens)` | Remove one or multiple scenes (equality comparison) |
| `start()` | Mark group as active and invoke `.start()` on every contained scene |
| `update()` | Call `.update()` for all scenes inside group |
| `exit()` | Mark group as inactive and invoke `.exit()` for every contained scene |
| `isOn()` | Return group active‑state boolean |

### 2.2 Full Example

```
using Code;
using Code.window;
using Code.window.screen;
class MenuScreen(screen.Screen) {
    override void start() { Debug.log("menu start"); }
    override void update() { /* ... */ }
    override void exit()  { Debug.log("menu exit"); }
}
class GameScreen(screen.Screen) {
    override void start() { Debug.log("game start"); }
    override void update() { /* ... */ }
    override void exit()  { Debug.log("game exit"); }
}
window.Window canvas = window.init(width=800, height=600, title="Screens");
ScreenGroup group = new ScreenGroup();
group.add(new MenuScreen(), new GameScreen());
group.start();
window.Clock clock = new window.Clock();
while (!canvas.shouldClose()) {
    if (window.message(window.QUIT)) break;
    canvas.fill(window.RGB(20, 20, 20));
    group.update();            // Per‑frame update for all contained scenes
    canvas.update();
}
group.exit();
canvas.quit();
window.quit();
```

### 2.3 Scene‑Switching Patterns

`ScreenGroup` has no built‑in "switch‑to‑single‑scene" API. Two common approaches:

```
group.exit();              // Terminate current group
group = new ScreenGroup();
group.add(new GameScreen());
group.start();
```

Alternative: maintain a manual `currentScene` field and conditionally invoke its `update()` inside main‑loop.

## 3. Important Notes

1. **ScreenGroup does not pump OS events**: keep calling `window.message(window.QUIT)` in outer main‑loop.
2. **Avoid repeated `start()` / `exit()`**: `ScreenGroup` sets internal `isOn` flag; repeated calls will trigger duplicate scene‑lifecycle callbacks.
3. **Equality semantics for `remove`**: `ScreenGroup` stores scenes inside `List<Screen>`. Subclass instances compare by reference (`shared_ptr` pointer equality); base‑class instances compare by value equality. Re‑instantiating `ScreenGroup` is simpler for scene‑switch workflows.
4. **Not thread‑safe**: all `ScreenGroup` methods must execute on main‑loop thread.


## 7. Low-level Access (2.5.0)

- `Music.getHandle()` / `Sound.getHandle()`: raw audio handle.
- `getDuration()`, `getFrameCount()`, `getSampleRate()`, `getChannels()`: decoded length, frame count, sample rate and channel count.
- `getVolume()`; `Sound.setVolume(int)`: volume read/write.
- `Music.isPlaying()` / `isPaused()`; `Sound.isPlaying()`: playback state.
- `Music.getRawSamples()` / `Sound.getRawSamples()`: snapshot of all decoded interleaved stereo `float` PCM as `List<float>`.
