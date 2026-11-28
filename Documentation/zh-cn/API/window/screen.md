# Screen 屏幕/场景管理（window/screen.v）

`Code.window.screen` 提供极简的“场景/屏幕”抽象：

- `Screen`：一个场景基类，有 `start` / `update` / `exit` 三个生命周期方法；
- `ScreenGroup`：把多个 `Screen` 组织在一起，统一转发这三个生命周期。

适合做主菜单、游戏场景、暂停界面、设置页之间的切换。

```vox
using Code;
using Code.window.screen;
```

> 通过 `screen.` 访问：`screen.Screen`、`screen.ScreenGroup`。

---

## 1. `screen.Screen`

`Screen` 本身是一个空实现的基类：

```vox
class Screen {
    self _init_();

    void start()  { /* 进入场景时调用一次 */ }
    void update() { /* 每帧调用 */ }
    void exit()   { /* 离开场景时调用一次 */ }
}
```

### 1.1 生命周期

| 方法 | 调用时机 |
|---|---|
| `start()` | 场景第一次进入时调用一次（初始化状态） |
| `update()` | 场景处于活动状态时，每帧调用 |
| `exit()` | 场景离开时调用一次（清理资源） |

### 1.2 自定义场景

```vox
using Code;
using Code.window.screen;

class MenuScreen(screen.Screen) {
    private int tick = 0;

    override void start() {
        Debug.log("进入主菜单");
    }

    override void update() {
        self.tick++;
    }

    override void exit() {
        Debug.log("离开主菜单");
    }
}
```

- 继承写法：`class 你的场景名(screen.Screen)`。
- 重写方法时建议加 `override`。
- 可以自由添加字段、构造函数和其他方法。

---

## 2. `screen.ScreenGroup`

### 2.1 方法

| 方法 | 说明 |
|---|---|
| `add(*Screen screens)` | 添加一个或多个场景 |
| `remove(*Screen screens)` | 移除一个或多个场景（按相等性） |
| `start()` | 标记为开启，并对所有场景调用 `start()` |
| `update()` | 对所有场景调用 `update()` |
| `exit()` | 标记为关闭，并对所有场景调用 `exit()` |
| `isOn()` | 当前是否处于开启状态 |

### 2.2 示例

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

    group.update();            // 所有场景的 update（每帧）

    canvas.update();
}

group.exit();
canvas.quit();
window.quit();
```

### 2.3 场景切换

`ScreenGroup` 不提供“立刻切换到某个场景”的 API，最简单的做法是：

```vox
group.exit();              // 结束当前组
group = new ScreenGroup();
group.add(new GameScreen());
group.start();
```

或者自己维护一个“当前场景”字段，在循环里根据状态调用对应场景的 `update()`。

---

## 3. 注意事项

1. **`ScreenGroup` 不帮你泵事件**：`window.message(window.QUIT)` 仍要在主循环里自己调用。
2. **`start()` / `exit()` 不要重复调用**：`ScreenGroup` 的 `start()` 会把 `isOn` 置为 true，`exit()` 置为 false；重复调用会重复触发场景生命周期。
3. **`remove` 的相等性**：`ScreenGroup` 内部是 `List<Screen>`；当 `Screen` 有子类时按引用（`shared_ptr` 指针）比较，没有子类时按值比较（需要相等定义）。如果只是简单切换场景，重新创建 `ScreenGroup` 更省心。
4. **不是线程安全**：`ScreenGroup` 只是普通容器，需要在主循环线程调用。
