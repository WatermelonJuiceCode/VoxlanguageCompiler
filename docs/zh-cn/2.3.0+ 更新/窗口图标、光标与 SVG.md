# 窗口图标、光标与 SVG 缩放

## 窗口图标

`window.init(...)` / `new window.Window(...)` 的 `iconPath` 现在真正生效：

```vox
window.Window canvas = window.init(
    title="Vox Engine",
    iconPath="../resources/icons/Vox Logo.ico"
);

// 运行中修改
canvas.setIcon("../resources/images/Vox Logo.png");
```

- `.ico` 使用 Win32 `LoadImageW` + `WM_SETICON`，大小图标都会设置；
- `.png` / `.jpg` 等使用 stb_image 解码后 `SDL_SetWindowIcon`；
- 相对路径按 `.v` 源文件目录解析；
- 新增 `Window.setIcon(string)`。

## 光标

`Cursor` 常量比裸数字直观：

```vox
window.setCursor(window.Cursor.HAND);
window.setCursor(window.Cursor.IBEAM);
window.setCursor(window.Cursor.ARROW);
```

还提供无参快捷函数：

```vox
window.setCursorArrow();
window.setCursorIBeam();
window.setCursorHand();
window.setCursorCross();
window.setCursorSizeNWSE();
window.setCursorSizeNESW();
window.setCursorSizeAll();
```

旧的 `CURSOR_*` 常量保留。

## SVG 无损缩放

旧解析器在加载时把曲线固定拆成 12 段，再缩放点列，放大后就是固定分辨率的颗粒感。现在：

- `<path>` 保留原始 `d`；
- 每次绘制按目标像素尺寸重新细分曲线（按尺度缓存）；
- 最小 16 段、最大 512 段；
- 填充 4× 纵向超采样抗锯齿；
- 粗描边按像素到线段距离计算覆盖率；
- `<g fill="...">` / `<g stroke="...">` 会被子元素继承。

```vox
window.draw.svg(canvas, icon, 20, 20, 30, 30);
window.draw.svg(canvas, icon, 80, 20, 120, 120);   // 重新按 120px 细分
```

同一个 SVG 在 30px、120px、500px 下都保持平滑。

## UI 基类与 UIManager

所有 `window.ui` 组件继承 `window.ui.UI`：

```vox
ui.UI ui = new ui.Button(10, 10, 120, 40, "OK");
ui.UIManager manager = new ui.UIManager();
manager.add(new ui.Button(...), new ui.Slider(...));
manager.addAll(new ui.Button(...), new ui.Checkbox(...));
manager.setPosition(0, canvas.getWidth() - 50, 10);
manager.draw(canvas);
manager.update(canvas);
```

`UI` 提供 `setPosition` / `getX` / `getY` / `setVisible` / `containsPoint` 等公共能力；`UIManager` 负责批量绘制、更新、显隐和命中测试。

> `UIManager.add` 会保存组件的副本；要在循环里移动某个组件，用 `manager.setPosition(index, x, y)`，或把组件声明成 `UI` 共享对象后再 `add`。