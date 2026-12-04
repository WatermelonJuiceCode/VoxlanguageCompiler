# Window 窗口核心（window/_init_.v）

`Code.window` 是 Vox 的窗口、绘图、输入、图片、SVG、视频、字体和手柄基础模块。  
这一篇覆盖 `Lib/Code/window/_init_.v` 里的全部公开 API。

```vox
using Code;
using Code.window;
```

> 这个模块里的类/函数都挂在 `window` 命名空间下，所以通常写成 `window.Window`、`window.draw.text(...)`。  
> 常量和全局函数同样通过 `window.QUIT`、`window.keyDown(...)` 访问。

---

## 1. 最小可运行示例

```vox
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

绘制顺序就是调用顺序：先画的在下面，后画的在上面。

---

## 2. 常量

### 2.1 消息类型（传给 `window.message`）

| 常量 | 值 | 含义 |
|---|---:|---|
| `QUIT` | 1 | 收到退出请求（点关闭按钮 / Alt+F4） |
| `DROP_FILE` | 2 | 本帧有文件被拖进窗口 |
| `ANY_KEY` | 3 | 本帧有任意按键按下 |
| `MOUSE_MOVE` | 4 | 本帧鼠标移动过 |

### 2.2 鼠标按键

| 常量 | 值 |
|---|---:|
| `MOUSE_LEFT` | 1 |
| `MOUSE_RIGHT` | 2 |
| `MOUSE_MIDDLE` | 4 |

### 2.3 光标样式

`CURSOR_ARROW`(0)、`CURSOR_IBEAM`(1)、`CURSOR_HAND`(2)、`CURSOR_CROSS`(3)、`CURSOR_SIZE_NWSE`(4)、`CURSOR_SIZE_NESW`(5)、`CURSOR_SIZE_ALL`(6)

### 2.4 键盘常量

| 常量 | 值 | 常量 | 值 |
|---|---:|---|---:|
| `KEY_BACKSPACE` | 8 | `KEY_TAB` | 9 |
| `KEY_ENTER` | 13 | `KEY_SHIFT` | 16 |
| `KEY_CTRL` | 17 | `KEY_ALT` | 18 |
| `KEY_ESCAPE` | 27 | `KEY_SPACE` | 32 |
| `KEY_PAGEUP` | 33 | `KEY_PAGEDOWN` | 34 |
| `KEY_END` | 35 | `KEY_HOME` | 36 |
| `KEY_LEFT` | 37 | `KEY_UP` | 38 |
| `KEY_RIGHT` | 39 | `KEY_DOWN` | 40 |
| `KEY_DELETE` | 46 | | |

数字键 `KEY_0` ~ `KEY_9`（48–57）、字母键 `KEY_A` ~ `KEY_Z`（65–90）、功能键 `KEY_F1` ~ `KEY_F12`（112–123）。

### 2.5 手柄常量

按钮：`JOY_A`(0)、`JOY_B`(1)、`JOY_X`(2)、`JOY_Y`(3)、`JOY_BACK`(4)、`JOY_GUIDE`(5)、`JOY_START`(6)、`JOY_LEFT_STICK`(7)、`JOY_RIGHT_STICK`(8)、`JOY_LEFT_SHOULDER`(9)、`JOY_RIGHT_SHOULDER`(10)、`JOY_DPAD_UP`(11) ~ `JOY_DPAD_RIGHT`(14)

摇杆轴：`JOY_AXIS_LEFT_X`(0)、`JOY_AXIS_LEFT_Y`(1)、`JOY_AXIS_RIGHT_X`(2)、`JOY_AXIS_RIGHT_Y`(3)、`JOY_AXIS_LEFT_TRIGGER`(4)、`JOY_AXIS_RIGHT_TRIGGER`(5)

---

## 3. `window.Window`

### 3.1 构造

```vox
window.Window win1 = new window.Window();
window.Window win2 = new window.Window(800, 600, "标题", "icon.png", true);
window.Window win3 = new window.Window(800, 600, "标题", true);          // 无图标 + resizable
window.Window win4 = new window.Window(width=800, height=600,
                                       title="标题", iconPath="", resizable=false);
```

| 参数 | 默认 | 说明 |
|---|---|---|
| `width` | 800 | 窗口宽（像素） |
| `height` | 600 | 窗口高（像素） |
| `title` | `"Vox Window Application"` | 标题栏文字 |
| `iconPath` | `""` | 窗口图标路径 |
| `resizable` | `true`（部分重载） | 是否允许拖拽改变大小 |

模块级 `window.init(...)` 是 `new window.Window(...)` 的快捷方式，参数相同。

### 3.2 方法

| 方法 | 返回 | 说明 |
|---|---|---|
| `getHandle()` | `int64` | 底层窗口句柄（一般不需要手动使用） |
| `getWidth()` / `getHeight()` | `int` | 当前窗口尺寸，原生缩放后实时读取 |
| `setSize(int width, int height)` | `void` | 调整窗口客户区大小 |
| `shouldClose()` | `bool` | 是否收到关闭请求（会泵一次 QUIT 事件） |
| `setTitle(string)` | `void` | 修改标题 |
| `setFullscreen(bool)` | `void` | 切换全屏 |
| `isFullscreen()` | `bool` | 是否全屏 |
| `hide()` / `show()` | `void` | 隐藏/显示窗口 |
| `isHidden()` | `bool` | 是否隐藏 |
| `setPos(int x, int y)` | `void` | 移动窗口 |
| `setTitleBarVisible(bool)` | `void` | 显示/隐藏原生标题栏 |
| `setBordered(bool)` | `void` | 显示/隐藏窗口边框 |
| `setAlwaysOnTop(bool)` | `void` | 置顶 |
| `setOpacity(double)` | `void` | 设置不透明度 0.0–1.0 |
| `setResizable(bool)` | `void` | 开关用户拖拽缩放 |
| `setSkipTaskbar(bool)` | `void` | 隐藏/恢复任务栏按钮（Windows） |
| `setClickThrough(bool)` | `void` | 鼠标点击穿透（桌宠） |
| `setCloseOnEscape(bool)` | `void` | 允许 Esc 关闭（默认开启，可关） |
| `fill(Color)` | `void` | 用纯色填充整个后台缓冲 |
| `update()` | `void` | 把后台缓冲提交到屏幕（每帧一次） |
| `quit()` / `close()` | `void` | 关闭窗口并释放句柄 |

> 每帧都必须调用 `canvas.update()`，否则窗口内容不会刷新。

### 3.3 非阻塞拖动与缩放（Windows）

默认开启。拖动原生标题栏或拉伸窗口边框时，不再进入 Windows 的 modal move/size loop，因此游戏循环会继续运行。

| 方法 | 返回 | 说明 |
|---|---|---|
| `setNonBlockingFrame(bool)` | `void` | 开启/关闭非阻塞原生拖动与缩放，默认开启 |
| `isDragging()` | `bool` | 当前是否正在拖动窗口 |
| `isResizing()` | `bool` | 当前是否正在缩放窗口 |

```vox
while (!canvas.shouldClose()) {
    canvas.fill(window.RGB(30, 30, 30));

    // 拖动/缩放期间这里仍会持续执行
    Debug.log(canvas.isDragging(), canvas.isResizing());

    canvas.update();
}
```

关闭后恢复 Windows 原生行为：

```vox
canvas.setNonBlockingFrame(false);
```

注意：

- 此功能目前只在 Windows 生效；Linux/macOS 仍使用系统原生拖动。
- 支持基本的贴边行为：顶部最大化、左右半屏、四个角各占四分之一屏幕；不包含 Windows 11 Snap Layouts / 贴边预览。
- 最小窗口尺寸为 `160 x 100`。
- 拖动/缩放通过每帧 `SetWindowPos` 完成，窗口尺寸变化仍会派发正常的 SDL resize 事件。

---

## 4. 模块级函数

### 4.1 事件与主循环

```vox
bool message(int msgType, window.Window? canvas = null)
```

`message` 是窗口事件的入口：**每帧至少调用一次**（通常先调用 `message(QUIT)`），它负责把系统事件、键鼠状态、拖拽等同步到当前帧。之后读到的 `keyDown` / `mouseX` 等才是最新的。

```vox
if (window.message(window.QUIT)) break;                 // 全局退出
if (window.message(window.DROP_FILE)) {
    string path = window.dropPath();                    // 被拖入的文件路径
}
if (window.message(window.ANY_KEY)) {
    int lastKey = window.getAnyKey();                   // 本帧最后按下的键
}
if (window.message(window.MOUSE_MOVE)) { /* ... */ }
```

也可以传第二个参数只轮询指定窗口：

```vox
if (window.message(window.QUIT, myWindow)) { ... }
```

| 函数 | 说明 |
|---|---|
| `window.quit()` | 退出整个窗口系统（通常放在最后） |
| `window.sleep(int ms)` | 休眠指定毫秒 |
| `window.getCharInput()` | 本帧输入的文本（配合 `KEY_*` 或输入框） |
| `window.setClipboard(string)` / `window.getClipboard()` | 系统剪贴板 |
| `window.dropPath()` | 本帧拖入的文件路径 |
| `window.getAnyKey()` | 本帧最后按下的键码（没有则为 0） |

### 4.2 键盘

| 函数 | 语义 |
|---|---|
| `window.keyDown(k)` | **本帧**按下（边沿，只 true 一帧） |
| `window.keyUp(k)` | **本帧**抬起（边沿） |
| `window.pressed(k)` | 当前**保持按下**（状态） |
| `window.keyRepeated(k)` | 首次按下或按住后的自动重复 |

```vox
if (window.keyDown(window.KEY_SPACE)) {
    // 只触发一次：适合“跳跃/确认”
}
if (window.pressed(window.KEY_LEFT)) {
    // 持续按住：适合“移动”
}
```

`window.ANY_KEY` 也可以传给这四个函数：

```vox
if (window.keyDown(window.ANY_KEY))  { /* 本帧任意键按下 */ }
if (window.keyUp(window.ANY_KEY))    { /* 本帧任意键抬起 */ }
if (window.pressed(window.ANY_KEY))  { /* 当前任意键按住 */ }
if (window.keyRepeated(window.ANY_KEY)) { /* 任意键重复 */ }
```

### 4.3 鼠标

| 函数 | 说明 |
|---|---|
| `window.mouseX(win)` / `window.mouseY(win)` | 鼠标相对窗口的坐标 |
| `window.setMousePos(win, x, y)` | 移动系统鼠标 |
| `window.showCursor(bool show = true)` | 显示/隐藏光标 |
| `window.setCursor(int type)` | 设置光标样式（`CURSOR_*`） |
| `window.mouseWheelX()` / `window.mouseWheelY()` | 滚轮偏移（Y 正值向上） |
| `window.mouseWheelUp()` / `window.mouseWheelDown()` | 滚轮方向快捷判断 |

鼠标按键同样走 `keyDown` / `keyUp` / `pressed`：

```vox
if (window.keyDown(window.MOUSE_LEFT)) { /* 本帧点击左键 */ }
if (window.pressed(window.MOUSE_LEFT))  { /* 左键按住（拖拽） */ }
```

### 4.4 碰撞检测

```vox
window.isCollisionPointRect(px, py, rx, ry, rw, rh)
window.isCollisionRectRect(x1, y1, w1, h1, x2, y2, w2, h2)
window.isCollisionCircleCircle(x1, y1, r1, x2, y2, r2)
```

---

## 5. 颜色与字体

### 5.1 `Color`

```vox
struct Color {
    public int r, g, b, a;
}

window.Color c1 = window.RGB(255, 0, 0);                  // a = 255
window.Color c2 = window.RGBA(0, 122, 204, 160);
window.Color c3 = window.RGB((255, 0, 0));                // tuple 重载
window.Color c4 = window.RGBA((0, 122, 204, 160));        // tuple 重载
```

### 5.2 `Font`

```vox
window.Font f1 = new window.Font();                       // 系统默认字体，18 号
window.Font f2 = new window.Font("Microsoft YaHei", 20, bold=true);
window.Font f3 = new window.Font("C:/Windows/Fonts/msyh.ttc", 24);
```

| 成员 | 说明 |
|---|---|
| `name` / `size` / `bold` / `italic` | 字体属性（公开字段） |
| `getHandle()` | 字体句柄 |
| `getSize()` | 字号 |
| `quit()` | 释放字体 |

模块自带 `window.defaultFont`（`Draw.text` 不传字体时使用）。

---

## 6. 绘图：`window.draw`

`Draw` 的实例是 `window.draw`，所有方法都是静态方法，直接通过实例调用：

```vox
window.draw.rect(canvas, x, y, w, h, color, fill=true, thickness=1);
window.draw.roundRect(canvas, x, y, w, h, radius, color, fill=true, thickness=1);
window.draw.circle(canvas, cx, cy, radius, color, fill=true, thickness=1);
window.draw.line(canvas, x1, y1, x2, y2, color, thickness=1);
window.draw.triangle(canvas, (x1, y1), (x2, y2), (x3, y3), color, fill, thickness=3);
```

| 方法 | 说明 |
|---|---|
| `rect` | 矩形 |
| `roundRect` | 圆角矩形（`radius` 为圆角半径） |
| `circle` | 圆（`cx, cy` 是圆心） |
| `line` | 直线 |
| `triangle` | 三角形（三个点是 `tuple[int, int]`） |
| `text` | 文本，见下 |
| `measureText` | 测量文本宽度 |
| `image` / `svg` / `video` | 绘制图片 / SVG / 视频 |
| `setClip` / `resetClip` | 设置/取消矩形裁剪区域 |

### 6.1 文本

```vox
// 1) 默认字体
window.draw.text(canvas, "Hello", x, y, window.RGB(255, 255, 255));

// 2) 指定字体
window.draw.text(canvas, "Hello", x, y, color, font);

// 3) 指定字体 + 彩色 Emoji
window.draw.text(canvas, "😀", x, y, color, font, true);

int w = window.draw.measureText(canvas, "Hello");
int w2 = window.draw.measureText(canvas, "Hello", font);
```

### 6.2 图片 / SVG / 视频

```vox
window.draw.image(canvas, img, x, y, w=0, h=0);       // w/h 为 0 → 按原尺寸
window.draw.svg(canvas, svgObj, x, y, w=0, h=0);
window.draw.video(canvas, video, x, y, w=0, h=0, quality=100);
```

`draw.image` / `draw.svg` 会自动读取对象上的方向属性（见下一节）。

### 6.3 裁剪

```vox
window.draw.setClip(canvas, 100, 100, 300, 200);
// ... 只在这个矩形里绘制 ...
window.draw.resetClip(canvas);
```

---

## 7. `window.Image`

```vox
window.Image img = new window.Image("player.png");
window.Image img2 = new window.Image(new File("player.png"));
window.Image empty = new window.Image();                  // 空图
```

| 字段 | 类型 | 默认 | 说明 |
|---|---|---|---|
| `flipX` | `bool` | false | 水平翻转 |
| `flipY` | `bool` | false | 垂直翻转 |
| `angle` | `double` | 0.0 | 顺时针旋转角度（度），围绕绘制矩形中心 |

| 方法 | 说明 |
|---|---|
| `getHandle()` | 底层图片句柄 |
| `getWidth()` / `getHeight()` | 原图尺寸 |
| `crop(x, y, w, h)` | 裁剪并返回新 `Image` |
| `slice(x, y, w, h)` | 同上（别名） |
| `cropSelf(x, y, w, h)` | 原地裁剪 |
| `sliceSelf(x, y, w, h)` | 同上（别名） |
| `quit()` | 释放图片 |

方向示例：

```vox
window.Image bird = new window.Image("bird.png");
bird.flipX = true;      // 朝左
bird.angle = -15.0;     // 逆时针倾斜 15°
window.draw.image(canvas, bird, 100, 100, 64, 64);
```

---

## 8. `window.SVG`

```vox
window.SVG icon = new window.SVG("icon.svg");
window.SVG icon2 = new window.SVG(new File("icon.svg"));
```

| 字段 | 类型 | 默认 | 说明 |
|---|---|---|---|
| `flipX` | `bool` | false | 水平翻转 |
| `flipY` | `bool` | false | 垂直翻转 |
| `angle` | `double` | 0.0 | 顺时针旋转角度（度） |

| 方法 | 说明 |
|---|---|
| `getHandle()` | 底层 SVG 句柄 |
| `getWidth()` / `getHeight()` | viewBox 尺寸 |
| `quit()` | 释放 SVG |

```vox
icon.flipY = true;
icon.angle = 90.0;
window.draw.svg(canvas, icon, 20, 20, 48, 48);
```

> SVG 支持基础元素：`rect`、`circle`、`line`、`path`，以及 `fill`/`stroke`/`stroke-width`（含简单 `style="..."`）。`ellipse`/`polygon`、渐变、滤镜、文本等当前解析器还未覆盖。

---

## 9. `window.Video`

```vox
window.Video video = new window.Video(new File("movie.mp4"));
video.play(loop=true);
```

| 方法 | 说明 |
|---|---|
| `play(bool loop = false)` | 播放 |
| `pause()` / `resume()` / `stop()` | 暂停 / 继续 / 停止 |
| `update()` | 推进视频帧（播放时需要每帧调用） |
| `getWidth()` / `getHeight()` | 视频尺寸 |
| `isPlaying()` | 是否正在播放 |
| `getFrame()` | 当前帧号 |
| `getSecond()` | 当前秒数 |
| `goto(int pos, string type = "frame")` | 跳转；`type` 可为 `"frame"` / `"second"` / `"s"` |
| `setVolume(double v)` | 0.0 静音，1.0 原音量，可超过 1.0（建议 ≤ 4.0） |
| `getVolume()` / `setSpeed(double s)` / `getSpeed()` | 音量与倍速（0.1–8.0） |

`Video` 定义了 `_del_`，在底层按**引用计数资源**（`shared_ptr<Video>`）表示：析构函数会在最后一个引用释放时调用一次，所以它既可以自动释放，也可以安全拷贝、放进 `List`/数组：

```vox
List<window.Video> videos = [];
videos.add(new window.Video(new File("intro.mp4")));
videos.add(new window.Video(new File("loop.mp4")));

window.draw.video(canvas, videos[0], 0, 0, 640, 360);

// 拷贝共享同一个底层视频；最后一个引用销毁时才真正释放
window.Video intro = videos[0];
intro.play(loop=false);
```

> 拷贝出来的 `Video` 共享同一个底层播放器；如果希望同一文件有**两个独立播放器**，请 `new Video(file)` 两次。  
> 不需要手动 `quit()`；`Video` 的 `_del_` 会在最后一个引用消失时销毁底层 FFmpeg 资源。

---

## 10. `window.Clock`

```vox
window.Clock clock = new window.Clock();

double dt = clock.tick();        // 不限帧
double dt60 = clock.tick(60.0);  // 限制 60 FPS
```

| 方法 | 说明 |
|---|---|
| `tick(double targetFps = 0.0)` | 返回距上一帧的秒数；`targetFps > 0` 时限制帧率 |
| `reset()` | 重置计时 |

> `clock.tick()` 同时会重置本帧的“边沿输入”状态；主循环里应每帧调用一次。

---

## 11. `window.Joystick`（手柄）

```vox
window.Joystick pad = new window.Joystick(0);
if (pad.isConnected()) {
    Debug.log(pad.name());
    if (pad.button(window.JOY_A)) { /* 按 A */ }
    double lx = pad.axis(window.JOY_AXIS_LEFT_X);
    pad.rumble(0.8, 0.8, 200);
}
```

| 成员 | 说明 |
|---|---|
| `new Joystick(int index = 0)` | 打开第 `index` 个手柄 |
| `index` | 手柄编号（公开字段） |
| `isConnected()` | 是否连接 |
| `name()` | 手柄名称 |
| `button(int btnCode)` | 按钮是否按下（`JOY_*`） |
| `axis(int axisCode)` | 摇杆轴值（`JOY_AXIS_*`） |
| `rumble(low, high, durationMs)` | 震动 |

> `Joystick` 也定义了 `_del_`，底层按引用计数资源表示：可以拷贝、放进 `List`/数组；最后一个引用释放时自动关闭手柄。

---

## 12. 注意事项

1. **事件只泵一次**：主循环每帧先 `window.message(window.QUIT)`，否则键盘/鼠标/拖拽状态不会更新。
2. **边沿与状态**：`keyDown`/`keyUp` 是边沿，`pressed` 是状态；不要用 `keyDown` 判断“持续按住”。
3. **`ANY_KEY` 是伪键码 3**：不要拿它和真实键码混用；只建议传给 `keyDown`/`keyUp`/`pressed`/`keyRepeated` 或 `message`。
4. **资源释放**：`Image`、`SVG`、`Font` 需要 `quit()`；带 `_del_` 的类（`Video`、`Joystick`、`Clock` 等）由引用计数自动释放。
5. **`_del_` 类**按引用计数资源（`shared_ptr`）表示：可以拷贝、放进 `List`/数组；析构在最后一个引用释放时调用一次。拷贝共享同一底层资源。
6. **图片/SVG 方向**：`flipX`/`flipY`/`angle` 在 `draw.image`/`draw.svg` 时自动生效，无需额外参数。
