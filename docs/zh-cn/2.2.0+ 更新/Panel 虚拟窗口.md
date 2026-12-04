# Panel：虚拟窗口

2.2.0 为 `Code.window.ui` 增加了 `Panel`。它是一块可以拖动、缩放、关闭的“虚拟窗口”，可以把现有 UI 控件放进去，形成独立的小面板。

## 最小示例

```vox
using Code;
using Code.window;
using Code.window.ui;

window.Window canvas = window.init(900, 600, "Panel Demo");

ui.Button button = new ui.Button(16, 16, 120, 36, "Click");
ui.Panel panel = new ui.Panel(80, 60, 360, 260, "Toolbox");

panel.add(ref button);

panel.onClose(() => {
    Debug.log("panel closed");
});

while (!canvas.shouldClose()) {
    if (window.message(window.QUIT)) break;

    canvas.fill(RGB(30, 30, 30));

    panel.update(canvas);   // 处理面板拖动、缩放、关闭
    panel.draw(canvas);     // 绘制面板和子控件

    if (button.isClicked(canvas)) {
        Debug.log("clicked");
    }

    canvas.update();
}
```

> 注意：`Panel.add` 的参数是 `ref`，添加已有控件时写 `panel.add(ref button)`，这样 Panel 操作的就是原控件，而不是副本。

## 相对坐标

子控件原来的 `x/y` 会被当作 **Panel 内容区的相对坐标**。Panel 移动或缩放时，子控件会跟着移动。

内容区原点在：

```text
(panel.x + 4, panel.y + 30 + 4)
```

标题栏高度固定为 30 像素。

## 外观

默认：

- 标题栏：蓝色 `RGB(0, 122, 204)`
- 内容区：亮灰色 `RGB(238, 238, 238)`
- 标题文字：白色

可以替换颜色、图片或 SVG：

```vox
panel.setTitleColor(RGB(40, 90, 160));
panel.setBodyColor(RGB(248, 248, 248));
panel.setTitleTextColor(RGB(255, 255, 255));

panel.setTitleImage(myTitleImage);
panel.setTitleSvg(myTitleSvg);
panel.setBodyImage(myBodyImage);
panel.setBodySvg(myBodySvg);
```

图片/SVG 优先于纯色；如果同时设置图片和 SVG，图片优先。

## 拖动与缩放

- 按住标题栏拖动整个 Panel；
- 默认开启四角缩放：左上、右上、左下、右下；
- 关闭缩放：

```vox
panel.setResizable(false);
```

- 鼠标悬停到角上会切换为对应的缩放光标；
- 标题栏会切换为移动光标；
- 关闭按钮会切换为手型光标。

新增的光标常量：

```vox
window.CURSOR_SIZE_NWSE
window.CURSOR_SIZE_NESW
window.CURSOR_SIZE_ALL
```

## 显示、隐藏、位置和大小

```vox
panel.show();
panel.hide();

panel.setPosition(120, 80);
panel.setSize(480, 320);

int x = panel.getX();
int y = panel.getY();
int w = panel.getWidth();
int h = panel.getHeight();

bool visible = panel.isVisible();
```

最小尺寸为 `160 x 100`。

## 关闭回调

```vox
panel.onClose(() => {
    Debug.log("panel closed");
});

panel.close();   // 也可以从代码主动关闭
```

点击右上角 `x` 或调用 `close()` 都会隐藏 Panel，并执行一次已注册的回调。

## 可以添加的控件

目前支持：

- `Button`
- `Input`
- `Checkbox`
- `Select`
- `Label`
- `ColorPicker`
- `ProgressBar`
- `Slider`
- `Switch`
- `ListBox`

`MessageBox` / `SystemMessageBox` 是静态弹窗工具，不是可放入 Panel 的实例控件；`ListItem` 是列表数据，不是独立控件。

## 方法一览

| 方法 | 说明 |
|---|---|
| `add(ref Button/Input/... item)` | 添加一个控件，使用 Panel 相对坐标 |
| `childCount()` | 子控件数量 |
| `clear()` | 清空子控件 |
| `setTitle(string)` | 设置标题 |
| `setTitleColor(Color)` | 标题栏颜色 |
| `setBodyColor(Color)` | 内容区颜色 |
| `setBorderColor(Color)` | 边框颜色 |
| `setTitleTextColor(Color)` | 标题文字颜色 |
| `setCloseColor(Color)` | 关闭按钮颜色 |
| `setTitleImage(Image)` / `setTitleSvg(SVG)` | 标题栏图片/SVG |
| `setBodyImage(Image)` / `setBodySvg(SVG)` | 内容区图片/SVG |
| `setTitleFont(Font)` | 标题字体 |
| `setResizable(bool)` | 开关四角缩放 |
| `show()` / `hide()` | 显示 / 隐藏 |
| `close()` | 关闭并触发回调 |
| `setPosition(x, y)` | 移动 Panel |
| `setSize(w, h)` | 调整 Panel 大小 |
| `onClose(any)` | 注册关闭回调 |
| `update(Window)` | 处理拖动、缩放、关闭，并调用子控件 `update` |
| `draw(Window)` | 绘制 Panel 和子控件 |

## 注意

1. Panel 本身不是裁剪区域，子控件如果超出内容区仍然可能画到外面。
2. `Panel.update` 会调用子控件的 `update`；有些控件（例如 `Input`）的 `update` 自带绘制，再调用 `Panel.draw` 可能出现同一帧绘制两次。对这类控件可以按项目需要调整调用方式。
3. 添加控件时必须使用 `ref`，并保证 Panel 存活期间原控件也存活。
4. 子控件坐标是相对的，不要再手动加上 Panel 的 `x/y`。
5. Panel 内部使用一个模块级当前 canvas 上下文，多个 Panel 顺序绘制时不要跨线程同时使用。
