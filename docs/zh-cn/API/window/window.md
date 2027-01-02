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

推荐用 `Cursor` 常量：

| 常量 | 值 | 含义 |
|---|---:|---|
| `window.Cursor.ARROW` | 0 | 普通箭头 |
| `window.Cursor.IBEAM` | 1 | 文本输入 I 形 |
| `window.Cursor.HAND` | 2 | 手形（可点击） |
| `window.Cursor.CROSS` | 3 | 十字 |
| `window.Cursor.SIZE_NWSE` | 4 | 西北—东南缩放 |
| `window.Cursor.SIZE_NESW` | 5 | 东北—西南缩放 |
| `window.Cursor.SIZE_ALL` | 6 | 移动 |

```vox
window.setCursor(window.Cursor.HAND);

// 等价的无参快捷函数
window.setCursorArrow();
window.setCursorIBeam();
window.setCursorHand();
window.setCursorCross();
window.setCursorSizeNWSE();
window.setCursorSizeNESW();
window.setCursorSizeAll();
```

旧的 `CURSOR_ARROW` / `CURSOR_HAND` 等常量仍然保留。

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
| `iconPath` | `""` | 窗口图标路径；支持 `.ico`（Win32 原生）与 `.png`/`.jpg` 等图片，相对路径按源文件目录解析 |
| `resizable` | `true`（部分重载） | 是否允许拖拽改变大小 |

模块级 `window.init(...)` 是 `new window.Window(...)` 的快捷方式，参数相同。

### 3.2 方法

| 方法 | 返回 | 说明 |
|---|---|---|
| `getHandle()` | `int64` | 底层窗口句柄（一般不需要手动使用） |
| `getWidth()` / `getHeight()` | `int` | 当前窗口尺寸，原生缩放后实时读取 |
| `setSize(int width, int height)` | `void` | 调整窗口客户区大小 |
| `setMinSize(int width, int height)` | `void` | 最小窗口尺寸；`0, 0` 取消限制 |
| `setMaxSize(int width, int height)` | `void` | 最大窗口尺寸；`0, 0` 取消限制 |
| `setSizeLimits(minW, minH, maxW, maxH)` | `void` | 一次设置最小/最大尺寸 |
| `clearSizeLimits()` | `void` | 取消最小/最大尺寸限制 |
| `getMinWidth()` / `getMinHeight()` | `int` | 当前最小尺寸 |
| `getMaxWidth()` / `getMaxHeight()` | `int` | 当前最大尺寸 |
| `shouldClose()` | `bool` | 是否收到关闭请求（会泵一次 QUIT 事件） |
| `setTitle(string)` | `void` | 修改标题 |
| `setIcon(string)` | `void` | 运行中修改窗口图标（`.ico` / `.png` 等） |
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
| `setSkipTaskbar(bool)` | `void` | 隐藏/恢复任务栏按钮（Windows / Linux X11） |
| `setClickThrough(bool)` | `void` | 鼠标点击穿透（桌宠；Windows / Linux X11 客户区） |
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

### 4.4 碰撞检测（独立模块）

碰撞检测已经全部移出 `window` 核心，放到独立的 [window.collision](collision.md) 模块中。

**必须显式导入**：

```vox
using Code.window.collision;
```

然后通过 `collision.` 调用：

```vox
collision.isCollisionPointRect(px, py, rx, ry, rw, rh)
```

`window.isCollisionPointRect`、`window.isCollisionRectRect`、`window.isCollisionCircleCircle` 在核心模块里已经不存在。完整列表（圆、椭圆、线段、三角形、胶囊体等）见 [collision.md](collision.md)。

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
| `setSize(size)` | 修改字号并重新加载字体面 |
| `quit()` | 释放字体 |

模块自带 `window.defaultFont`（`Draw.text` 不传字体时使用）。

---

## 6. 绘图：`window.draw`

`Draw` 的实例是 `window.draw`，所有方法都是静态方法，直接通过实例调用：

```vox
window.draw.rect(canvas, x, y, w, h, color, fill=true, thickness=1);
window.draw.roundRect(canvas, x, y, w, h, radius, color, fill=true, thickness=1);
window.draw.circle(canvas, cx, cy, radius, color, fill=true, thickness=1);
window.draw.ellipse(canvas, cx, cy, rx, ry, color, fill=true, thickness=1);
window.draw.line(canvas, x1, y1, x2, y2, color, thickness=1);
window.draw.triangle(canvas, (x1, y1), (x2, y2), (x3, y3), color, fill, thickness=3);
```

| 方法 | 说明 |
|---|---|
| `rect` | 矩形 |
| `roundRect` | 圆角矩形（`radius` 为圆角半径） |
| `circle` | 圆（`cx, cy` 是圆心） |
| `ellipse` | 椭圆（`x, y` 是中心，`rx, ry` 是水平和垂直半径） |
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

> SVG 支持基础元素：`rect`、`circle`、`line`、`path`，以及 `fill`/`stroke`/`stroke-width`（含简单 `style="..."` 和 `<g fill="...">` 继承）。`ellipse`/`polygon`、渐变、滤镜、文本等当前解析器还未覆盖。
>
> `path` 会保留原始 `d` 数据，在**每次绘制时按目标像素尺寸重新细分曲线**，并按尺度缓存结果；填充有 4× 纵向超采样抗锯齿，描边按像素到线段的距离做抗锯齿。因此同一个 SVG 从 30px 放大到 120px/500px 仍保持平滑，不会像位图那样出现固定分辨率的颗粒感。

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

---

## 13. 布局：`Layout` 与 `Rect`

`Layout` 是立即模式的线性排版工具：按顺序分配矩形，不保存控件树；每个 `next()` 返回的 `Rect` 直接交给 `window.draw.*` 使用。
`Rect` 同时可用于命中测试（鼠标点击、按钮区域）。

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

| 方法 | 返回 | 说明 |
|---|---|---|
| `right()` | `int` | `x + width` |
| `bottom()` | `int` | `y + height` |
| `centerX()` / `centerY()` | `int` | 中心坐标 |
| `isEmpty()` | `bool` | 宽或高 <= 0 |
| `contains(px, py)` | `bool` | 点是否在矩形内 |
| `intersects(rect)` | `bool` | 两个矩形是否相交 |
| `inset(all)` | `Rect` | 四边内缩 |
| `inset(left, top, right, bottom)` | `Rect` | 分别内缩 |
| `offset(dx, dy)` | `Rect` | 平移，返回新矩形 |

`Rect` 是 `struct`（值类型），`inset`/`offset` 返回新对象，不修改原对象。

### 13.2 `Layout`

构造：

```vox
Layout layout = new Layout(x, y, width, height);
Layout layout = new Layout(canvas);      // 使用窗口当前宽高
```

| 方法 | 说明 |
|---|---|
| `setDirection(Layout.VERTICAL / Layout.HORIZONTAL)` | 主轴方向，默认垂直 |
| `setPadding(all)` | 四边内边距 |
| `setPadding(horizontal, vertical)` | 水平 / 垂直 |
| `setPadding(left, top, right, bottom)` | 四边分别设置 |
| `setGap(n)` | 相邻 item 间距 |
| `setAlign(Layout.ALIGN_START / CENTER / END / STRETCH)` | 交叉轴对齐 |
| `next(width, height)` | 按主轴分配矩形 |
| `next(width, height, align)` | 指定本次的交叉轴对齐 |
| `nextFill(size)` | 垂直布局占满宽 / 水平布局占满高 |
| `nextRemaining()` | 吃掉主轴剩余空间 |
| `spacer(size)` | 跳过一段距离 |
| `sub(width, height)` | 预留区域，返回子布局 |
| `row(height)` | 垂直布局中的整宽横带（水平子布局） |
| `column(width)` | 水平布局中的整高竖带（垂直子布局） |
| `reset()` | 游标回到起点 |
| `bounds()` / `content()` | 外框 / 去掉 padding 后的内容框 |
| `contentWidth()` / `contentHeight()` | 内容尺寸 |
| `remaining()` | 主轴剩余尺寸 |
| `resize(width, height)` | 窗口尺寸变化后更新 |

示例（左右分栏）：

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

> `row()` 只有在垂直布局里才有“整宽”语义；`column()` 只有在水平布局里才有“整高”语义。

---

## 14. 颜色预设：`Colors`

`Colors` 提供 100+ 个 `Color` 预设，覆盖基础色、深浅色、半透明和 UI 主题色。

```vox
canvas.fill(Colors.DARK_BG);
window.draw.rect(canvas, x, y, w, h, Colors.PANEL);
window.draw.text(canvas, "OK", x, y, Colors.SUCCESS);
window.draw.rect(canvas, x, y, w, h, Colors.BLACK_50);   // 半透明遮罩
```

### 14.1 常用预设

| 分类 | 名称 |
|---|---|
| 基础 | `BLACK` `WHITE` `RED` `GREEN` `LIME` `BLUE` `YELLOW` `CYAN` `MAGENTA` `ORANGE` `PURPLE` `PINK` `BROWN` `GRAY` `SILVER` `MAROON` `OLIVE` `NAVY` `TEAL` |
| 深浅 | `DARK_RED` `DARK_GREEN` `DARK_BLUE` `DARK_GRAY` `LIGHT_GRAY` `LIGHT_BLUE` `LIGHT_GREEN` `DEEP_SKY_BLUE` `ROYAL_BLUE` `STEEL_BLUE` `MIDNIGHT_BLUE` |
| 半透明 | `CLEAR` `BLACK_25` `BLACK_50` `BLACK_75` `WHITE_50` `RED_50` `GREEN_50` `BLUE_50` `SHADOW` `OVERLAY` `FROST` |
| UI 主题 | `BG` `DARK_BG` `BACKGROUND` `SURFACE` `PANEL` `BORDER` `TEXT` `TEXT_MUTED` `TEXT_DISABLED` `PRIMARY` `SECONDARY` `ACCENT` `SUCCESS` `WARNING` `DANGER` `INFO` `LINK` `HOVER` `PRESSED` `DISABLED` |

其余还包括绿色系、橙色/红色/黄色、紫色/粉色、青色/蓝绿色和灰阶各十余个名称，见 `Lib/Code/window/_init_.v`。

### 14.2 辅助构造

```vox
Colors.rgb(r, g, b);        // a = 255
Colors.rgba(r, g, b, a);
Colors.hex(0x40A0FF);       // 0xRRGGBB
```

### 14.3 注意

- `Colors` 的字段是 `static Color`（C++ 的 `constexpr Color` 不合法），可以被修改；需要独立副本时用 `Colors.rgb(...)` 或 `new window.Color(...)`。
- `TRANSPARENT` 和 `ERROR` 是 Windows 头文件里的宏，所以透明色叫 `CLEAR`，错误色叫 `DANGER`（同时保留 `ERROR_COLOR`）。
- `Colors` 与 `window.RGB` / `window.RGBA` 完全兼容：`canvas.fill(Colors.PANEL)` 等价于传任意 `Color`。

## 15. 底层访问（2.5.0）

- `Window.getPixel(x, y)` / `setPixel(x, y, color)`、`getRawPixels()` / `setRawPixels(pixels)`：窗口帧缓冲的精确像素读写（`0xAABBGGRR`）；`getNativeHandle()` 返回系统窗口句柄。
- `Image.getPixel` / `setPixel`、`getRawPixels` / `setRawPixels`：CPU 图片的精确像素读写；设置像素后会重建 mipmap。
- `Video.getDuration()`、`getFPS()`、`isLoop()` / `setLoop(bool)`、`getFrameImage()`：视频时长/帧率/循环控制，以及当前解码帧的精确 `Image` 快照。
- `SVG.getRawXml()`、`SVG.getElementCount()`：原始 XML 和已解析元素数量。

详见 `docs/zh-cn/2.5.0+ 更新/GUI 底层访问.md`。
