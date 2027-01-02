# Window 尺寸与桌宠控制

2.2.0 补齐了 `Window` 的尺寸读取、运行时缩放，以及一组适合桌宠/无边框小工具的低级控制。

## 1. 尺寸实时读取

以前：

```vox
public int getWidth() { return self.width; }
```

`self.width` 只在创建时赋值，所以原生缩放后仍然返回 800 / 600。

现在：

```vox
Debug.log(canvas.getWidth(), canvas.getHeight());
canvas.setSize(1000, 700);
Debug.log(canvas.getWidth(), canvas.getHeight());
```

输出：

```text
800 600
1000 700
```

`getWidth()` / `getHeight()` 每次从原生窗口查询实际像素尺寸，用户拖拽缩放后也会立即变化。

## 2. setSize

```vox
canvas.setSize(1000, 700);
```

同时更新原生窗口尺寸和内部像素缓冲区。

## 3. 标题栏与窗口外观

```vox
canvas.setTitleBarVisible(false);  // 隐藏标题栏
canvas.setBordered(false);         // 隐藏整个边框
canvas.setAlwaysOnTop(true);       // 置顶
canvas.setOpacity(0.85);           // 85% 不透明
canvas.setResizable(false);        // 禁止用户拖拽缩放
canvas.setSkipTaskbar(true);       // 隐藏任务栏按钮（Windows）
canvas.setClickThrough(true);      // 鼠标点击穿透（Windows）
canvas.setCloseOnEscape(true);     // Esc 关闭（默认已开启）
```

| 方法 | 说明 |
|---|---|
| `setTitleBarVisible(bool)` | 隐藏/显示原生标题栏 |
| `setBordered(bool)` | 隐藏/显示窗口边框 |
| `setAlwaysOnTop(bool)` | 置顶 |
| `setOpacity(double)` | 0.0–1.0 不透明度 |
| `setResizable(bool)` | 是否允许用户缩放 |
| `setSkipTaskbar(bool)` | 隐藏任务栏按钮（Windows） |
| `setClickThrough(bool)` | 鼠标点击穿透（Windows） |
| `setCloseOnEscape(bool)` | Esc 关闭（默认开启，可关闭） |

## 4. 隐藏但保留窗口

```vox
canvas.hide();
Debug.log(canvas.isHidden());   // true
canvas.show();
```

窗口只是不可见，窗口对象、绘制缓冲区和句柄都仍然存在。

## 5. system 显示器信息

```vox
using Code;
using Code.system;

Debug.log(system.getScreenWidth(), system.getScreenHeight());
Debug.log(system.getScreenWorkWidth(), system.getScreenWorkHeight());
Debug.log(system.getScreenCount(), system.getScreenScale());
```

| 函数 | 返回 | 说明 |
|---|---|---|
| `getScreenWidth()` | `int` | 主显示器宽度（像素） |
| `getScreenHeight()` | `int` | 主显示器高度（像素） |
| `getScreenWorkWidth()` | `int` | 可用桌面宽度（不含任务栏） |
| `getScreenWorkHeight()` | `int` | 可用桌面高度（不含任务栏） |
| `getScreenCount()` | `int` | 已连接显示器数量 |
| `getScreenScale()` | `double` | 主显示器缩放比例（1.0 = 96 DPI） |

## 6. 桌宠示例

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

## 没有关闭按钮怎么办

如果同时用了：

```vox
canvas.setBordered(false);
canvas.setSkipTaskbar(true);
```

窗口既没有标题栏关闭按钮，也没有任务栏按钮，看起来就“关不掉”。

两种方式二选一：

```vox
canvas.setCloseOnEscape(true);   // 按 Esc 退出（示例已启用）
```

或者保留任务栏/标题栏：

```vox
canvas.setSkipTaskbar(false);
canvas.setBordered(true);
```

`setSkipTaskbar` 只隐藏任务栏按钮，**进程仍在运行**；任务管理器里仍能看到，通常显示为编译后的临时 exe。

`shouldClose()` 默认也会在按下 Esc 时返回 true；游戏里如果 Esc 另有用途，可以：

```vox
canvas.setCloseOnEscape(false);
```

## 平台说明

- `setSkipTaskbar` 和 `setClickThrough` 在 Windows 上使用 Win32 扩展样式；Linux X11 分别使用 EWMH `_NET_WM_STATE_SKIP_TASKBAR`/`_NET_WM_STATE_SKIP_PAGER` 和 XShape 空输入区域（需要 `libXext.so.6`）；macOS 使用 NSWindow 的 `ignoresMouseEvents` 实现点击穿透，并用 NSWindow 的 `Transient | IgnoresCycle` collectionBehavior 加 NSApplication 的 Accessory 激活策略隐藏 Dock 图标/窗口循环（关闭后恢复）。Linux 下点击穿透作用于 SDL 客户区，窗口管理器标题栏/外框仍可交互。
- `setTitleBarVisible` 在 Windows 上只切换 `WS_CAPTION`；其他平台退化为 `SDL_SetWindowBordered`。
- 透明/置顶/点击穿透的效果取决于系统窗口合成器。`setAlwaysOnTop` 在 Linux X11 已通过 `_NET_WM_STATE_ABOVE` 验证。
- 剪贴板 `window.setClipboard` / `window.getClipboard` 使用 SDL3；已在 Ubuntu X11 上用外部 `xclip` 验证可读取到写入的中文/ASCII 文本。
