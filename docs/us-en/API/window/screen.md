# Screen — scenes and groups (window/screen.v)

`Code.window.screen` is a tiny scene/screen abstraction:

- `Screen` — a base class with the `start` / `update` / `exit` lifecycle;
- `ScreenGroup` — groups several screens and forwards the same lifecycle to all of them.

It is handy for main menus, game scenes, pause screens, settings pages and similar transitions.

```vox
using Code;
using Code.window.screen;
```

> Everything is accessed through `screen.`: `screen.Screen`, `screen.ScreenGroup`.

---

## 1. `screen.Screen`

`Screen` is an empty base class:

```vox
class Screen {
    self _init_();

    void start()  { /* called once when entering the scene */ }
    void update() { /* called every frame */ }
    void exit()   { /* called once when leaving the scene */ }
}
```

### 1.1 Lifecycle

| Method | When it runs |
|---|---|
| `start()` | Once when the screen is first entered (initialise state) |
| `update()` | Every frame while the screen is active |
| `exit()` | Once when the screen is left (clean up resources) |

### 1.2 A custom screen

```vox
using Code;
using Code.window.screen;

class MenuScreen(screen.Screen) {
    private int tick = 0;

    override void start() {
        Debug.log("enter main menu");
    }

    override void update() {
        self.tick++;
    }

    override void exit() {
        Debug.log("leave main menu");
    }
}
```

- Inherit with `class YourScreen(screen.Screen)`.
- Prefer the `override` keyword when replacing lifecycle methods.
- You can freely add fields, constructors and other methods.

---

## 2. `screen.ScreenGroup`

### 2.1 Methods

| Method | Description |
|---|---|
| `add(*Screen screens)` | Add one or more screens |
| `remove(*Screen screens)` | Remove one or more screens by equality |
| `start()` | Mark the group on and call `start()` on every screen |
| `update()` | Call `update()` on every screen |
| `exit()` | Mark the group off and call `exit()` on every screen |
| `isOn()` | Whether the group is currently on |

### 2.2 Example

```vox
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

    group.update();            // updates every screen once per frame

    canvas.update();
}

group.exit();
canvas.quit();
window.quit();
```

### 2.3 Switching scenes

`ScreenGroup` does not provide an immediate “switch to this screen” API. The simplest options are:

```vox
group.exit();              // finish the current group
group = new ScreenGroup();
group.add(new GameScreen());
group.start();
```

Or keep your own “current screen” field and call that screen's `update()` from the loop.

---

## 3. Notes

1. **`ScreenGroup` does not pump events**: keep calling `window.message(window.QUIT)` in your main loop.
2. **Do not call `start()` / `exit()` twice**: `start()` turns `isOn` on and `exit()` turns it off; repeated calls repeat lifecycle callbacks.
3. **`remove` equality**: the group stores a `List<Screen>`; derived screens compare by reference (`shared_ptr`), while a plain `Screen` compares by value. If you only need a simple switch, creating a new `ScreenGroup` is often simpler.
4. **Not thread-safe**: use it from the main loop thread.
