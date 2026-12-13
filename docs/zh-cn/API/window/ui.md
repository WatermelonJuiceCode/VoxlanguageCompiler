# UI 界面组件（window/ui.v）

`Code.window.ui` 提供一套自绘的现代 UI 组件：主题、按钮、输入框、复选框、下拉框、文本、取色器、消息框、进度条、滑条、开关、列表和 `Panel` 虚拟窗口。

```vox
using Code;
using Code.window;
using Code.window.ui;
```

> 所有组件都通过 `ui.` 访问，例如 `ui.Button`、`ui.UITheme`、`ui.MessageBox`。  
> 组件坐标默认是窗口坐标（像素），通常放在 `canvas.fill(...)` 与 `canvas.update()` 之间；加入 `ui.Panel` 后，子控件坐标相对于 Panel 内容区。

---

## 1. 最小示例

```vox
using Code;
using Code.window;
using Code.window.ui;

window.Window canvas = window.init(width=800, height=600, title="UI Demo");
ui.Button btn = new ui.Button(40, 40, 160, 44, "点我");
ui.Input input = new ui.Input(40, 110, 300, 40, "请输入名字...");
ui.Checkbox checkbox = new ui.Checkbox(40, 170, "同意条款");
ui.Slider slider = new ui.Slider(40, 230, 300, max=100);

while (!canvas.shouldClose()) {
    if (window.message(window.QUIT)) break;

    canvas.fill(window.RGB(30, 30, 30));

    btn.draw(canvas);
    if (btn.isClicked(canvas)) {
        Debug.log("按钮被点击");
    }

    input.update(canvas);              // 输入框：update 内部会处理输入并绘制
    checkbox.update(canvas);           // 复选框：update 内部会切换状态并绘制
    slider.update(canvas);             // 滑条：先 update 处理拖拽
    slider.draw(canvas);               //        再 draw 绘制

    canvas.update();
}
```

> 不同组件的“每帧调用”方式不同：有的 `update()` 内含绘制，有的需要 `update()` + `draw()`。下面的每个组件都会注明。

---

## 2. `ui.UITheme`（主题）

### 2.1 字段

| 字段 | 类型 | 说明 |
|---|---|---|
| `normalBg` | `Color` | 普通背景 |
| `hoverBg` | `Color` | 悬停背景 |
| `activeBg` | `Color` | 按下/激活背景 |
| `disabledBg` | `Color` | 禁用背景 |
| `textColor` | `Color` | 文本颜色 |
| `disabledTextColor` | `Color` | 禁用文本颜色 |
| `borderColor` | `Color` | 边框颜色 |
| `focusBorderColor` | `Color` | 聚焦边框颜色 |
| `selectionBg` | `Color` | 选中背景（输入框/列表） |
| `borderRadius` | `int` | 圆角半径 |

### 2.2 构造与预设

```vox
ui.UITheme t1 = new ui.UITheme();                 // 默认暗色
ui.UITheme t2 = new ui.UITheme(
    normalBg, hoverBg, activeBg, textColor, borderRadius=6
);

ui.UITheme light = ui.UITheme.light();
ui.UITheme dark = ui.UITheme.dark();
ui.UITheme modern = ui.UITheme.modernDark();
```

模块自带 `ui.defaultUITheme`（默认暗色），所有组件未显式设置主题时使用它。

```vox
btn.setTheme(ui.UITheme.modernDark());
```

---

## 3. `ui.Button`（按钮）

### 3.1 字段

| 字段 | 类型 | 说明 |
|---|---|---|
| `x, y, w, h` | `int` | 位置与尺寸 |
| `text` | `string` | 按钮文字 |
| `enabled` | `bool` | 是否可用（false 时灰显、不可点） |
| `bgImage` | `Image` | 背景图片（优先于纯色） |
| `bgSvg` | `SVG` | 背景 SVG（`bgImage` 为空时生效） |
| `theme` | `UITheme` | 主题 |
| `font` | `Font` | 字体 |

### 3.2 构造

```vox
ui.Button btn = new ui.Button(x=0, y=0, width=120, height=40,
                              text="", enabled=true);
```

### 3.3 方法

| 方法 | 说明 |
|---|---|
| `setFont(Font)` | 设置字体 |
| `setImage(Image)` | 设置背景图片 |
| `setSvg(SVG)` | 设置背景 SVG |
| `setEnabled(bool)` | 启用/禁用 |
| `setTheme(UITheme)` | 设置主题 |
| `click()` | 代码模拟一次点击（下一次 `isClicked` 返回 true） |
| `isHovered(Window)` | 鼠标是否悬停 |
| `isPressed(Window)` | 是否被按住（悬停 + 左键按下） |
| `isClicked(Window)` | 本帧是否被点击（边沿；或 `click()` 模拟） |
| `draw(Window)` | 绘制按钮 |

```vox
btn.draw(canvas);
if (btn.isClicked(canvas)) {
    // 点击逻辑
}
```

---

## 4. `ui.Input`（输入框）

### 4.1 字段

| 字段 | 类型 | 说明 |
|---|---|---|
| `x, y, w, h` | `int` | 位置与尺寸 |
| `text` | `string` | 当前文本（可直接读写） |
| `placeholder` | `string` | 占位文字 |
| `isFocused` | `bool` | 是否获得焦点（点击后自动设置） |
| `isPassword` | `bool` | 密码模式（显示为圆点） |
| `isMultiLine` | `bool` | 多行输入 |
| `isReadOnly` | `bool` | 整体只读 |
| `readOnlyStart` / `readOnlyEnd` | `int` | 局部只读区间（-1 表示无） |
| `cursorIndex` | `int` | 光标位置（字符索引） |
| `selectAnchor` | `int` | 选区锚点 |
| `scrollOffset` / `scrollY` | `int` | 横向/纵向滚动 |
| `lineHeight` | `int` | 行高 |
| `blinkSpeed` | `int` | 光标闪烁速度（0 = 不闪） |
| `cursorWidth` | `int` | 光标宽度 |
| `cursorColor` | `Color` | 光标颜色 |
| `cursorImage` / `cursorSvg` | `Image` / `SVG` | 自定义光标 |
| `allowSelectAll` | `bool` | 是否允许 Ctrl+A |
| `allowUndoRedo` | `bool` | 是否允许 Ctrl+Z / Ctrl+Y |
| `tabSpaces` | `int` | Tab 键插入空格数 |
| `theme` / `font` | `UITheme` / `Font` | 外观 |

### 4.2 构造

```vox
ui.Input input = new ui.Input(
    x=0, y=0, width=200, height=40,
    placeholder="请输入内容...",
    isMultiLine=false,
    allowSelectAll=true,
    allowUndoRedo=true,
    tabSpaces=4
);
```

### 4.3 方法

| 方法 | 说明 |
|---|---|
| `update(Window)` | **处理输入并绘制**（每帧调用一次即可） |
| `draw(Window)` | 只绘制（通常不需要单独调用） |
| `setFont(Font)` | 设置字体，同时调整 `lineHeight` |
| `setPassword(bool)` | 密码模式 |
| `setReadOnly(bool)` | 整体只读 |
| `setReadOnlyRange(start, end, ro=true)` | 局部只读；`ro=false` 清除 |
| `isPosReadOnly(pos)` / `isRangeReadOnly(start, end)` | 查询只读状态 |
| `setTheme(UITheme)` | 主题 |
| `setBlinkSpeed(int)` | 光标闪烁速度（负数按 0 处理） |
| `setCursorImage(Image)` / `setCursorSvg(SVG)` | 自定义光标 |
| `getText()` / `setText(string)` | 读写文本 |
| `getCursorPos()` / `setCursorPos(int)` | 读写光标位置 |
| `insertAt(int index, string text)` | 在指定位置插入文本 |
| `hasSelection()` | 是否有选区 |
| `getSelectionStart()` / `getSelectionEnd()` | 选区范围 |
| `selectAll()` | 全选 |
| `undo()` / `redo()` | 撤销/重做 |
| `deleteSelection()` | 删除选区 |

内置快捷键（聚焦时）：方向键、Home/End、Shift+方向键选择、Ctrl+A 全选、Ctrl+C/X/V、Ctrl+Z/Y、多行模式下 Enter 换行、Tab（插入 `tabSpaces` 个空格）。

```vox
input.update(canvas);
if (input.isFocused) {
    Debug.log("当前内容：" + input.text);
}
```

---

## 5. `ui.Checkbox`（复选框）

| 字段 | 类型 | 说明 |
|---|---|---|
| `x, y` | `int` | 位置 |
| `size` | `int` | 勾选框边长（默认 22） |
| `label` | `string` | 标签文字 |
| `checked` | `bool` | 是否勾选 |
| `theme` / `font` | `UITheme` / `Font` | 外观 |

```vox
ui.Checkbox cb = new ui.Checkbox(20, 20, "同意条款", false);

cb.update(canvas);                       // 内部会切换 checked 并绘制
if (cb.isChecked()) { /* ... */ }

cb.setChecked(true);                     // 代码设置
```

| 方法 | 说明 |
|---|---|
| `isChecked()` / `setChecked(bool)` | 读写勾选状态 |
| `setFont` / `setTheme` | 外观 |
| `update(Window)` | 处理点击 + 绘制（每帧一次） |
| `draw(Window)` | 只绘制 |

---

## 6. `ui.Select`（下拉框）

| 字段 | 类型 | 说明 |
|---|---|---|
| `x, y, w, h` | `int` | 位置与尺寸 |
| `options` | `List<string>` | 所有选项 |
| `selectedIndex` | `int` | 当前选中下标 |
| `isOpen` | `bool` | 是否展开 |
| `theme` / `font` | `UITheme` / `Font` | 外观 |

```vox
ui.Select sel = new ui.Select(20, 20, 180, 40);
sel.addOption("低");
sel.addOption("中");
sel.addOption("高");

sel.update(canvas);                      // 内部处理展开/选择并绘制
string cur = sel.getSelected();
```

| 方法 | 说明 |
|---|---|
| `addOption(string)` | 追加选项 |
| `getSelected()` | 当前选中项文本（无选项时为空串） |
| `setFont` / `setTheme` | 外观 |
| `update(Window)` | 处理交互 + 绘制（每帧一次） |
| `draw(Window)` | 只绘制 |

---

## 7. `ui.Label`（文本）

| 字段 | 类型 | 说明 |
|---|---|---|
| `x, y, w, h` | `int` | 位置与尺寸 |
| `text` | `string` | 文本内容 |
| `fontSize` | `int` | 字号 |
| `color` | `Color` | 文本颜色 |
| `textAlign` | `int` | 0 = 左对齐，1 = 居中，2 = 右对齐 |
| `maxLines` | `int` | 最大行数 |
| `visible` | `bool` | 是否显示 |
| `theme` / `font` | `UITheme` / `Font` | 外观 |
| `accessibilityLabel` | `string` | 无障碍标签 |
| `id` | `string` | 自定义标识 |

```vox
ui.Label title = new ui.Label(20, 20, 300, 32, "设置");
title.textAlign = 1;          // 居中
title.draw(canvas);
```

| 方法 | 说明 |
|---|---|
| `setText(string)` | 设置文本 |
| `setTextSize(int)` / `setFontSize(int)` | 设置字号 |
| `draw(Window)` | 绘制 |

---

## 8. `ui.ColorPicker`（取色器）

| 字段 | 类型 | 说明 |
|---|---|---|
| `x, y, w, h` | `int` | 位置与尺寸 |
| `onlyWindow` | `bool` | true = 紧凑按钮，点击打开高级取色窗口；false = 内联调色板 |
| `selectedColor` | `Color` | 当前颜色 |
| `presetColors` | `List<Color>` | 预设颜色 |
| `cols` | `int` | 预设颜色列数（默认 8） |
| `cellSize` | `int` | 色块大小 |
| `padding` | `int` | 间距 |
| `theme` / `font` | `UITheme` / `Font` | 外观 |

```vox
ui.ColorPicker picker = new ui.ColorPicker(20, 20, 260, false);

picker.update(canvas);             // 内部处理交互并绘制
window.Color c = picker.getColor();

// 紧凑模式：只显示一个按钮，点击后打开高级窗口
ui.ColorPicker compact = new ui.ColorPicker(20, 300, 260, true);
compact.update(canvas);
```

| 方法 | 说明 |
|---|---|
| `getColor()` | 当前颜色 |
| `setTheme(UITheme)` | 主题 |
| `update(Window)` | 处理交互 + 绘制（每帧一次） |
| `draw(Window)` | 只绘制当前外观 |

高亮/拖拽/输入 HEX、RGB 都已在内部处理。

---

## 9. `ui.MessageBox`（应用内消息框）

静态方法，**阻塞式**弹窗（内部自己跑事件循环与重绘），返回被点击按钮的文字；如果窗口被关闭则返回空串。

```vox
string result = ui.MessageBox.info(
    canvas,
    "提示",
    "文件已保存，是否继续？",
    ["继续", "取消"]
);

if (result == "继续") { /* ... */ }
```

| 方法 |
|---|
| `ui.MessageBox.info(canvas, title, msg, buttons, theme=null, posX=-1, posY=-1)` |
| `ui.MessageBox.error(...)` |
| `ui.MessageBox.warning(...)` |
| `ui.MessageBox.succeed(...)` |

四个入口使用同一套应用内模态弹窗实现，只是命名用于表达调用语境（当前都使用默认主题，差异主要体现在文案语义上）；需要区分外观时传自定义 `UITheme`。

- `buttons` 是按钮文字列表，显示为竖排按钮。
- `theme` 传 `null` 或不传时使用默认主题；传自定义 `UITheme` 可覆盖配色。
- `posX` / `posY` 为 `-1` 时自动居中。
- 弹窗期间会阻塞主循环；不要在其他 UI 的 `update` 中递归弹出。

---

## 10. `ui.SystemMessageBox`（系统原生消息框）

调用操作系统原生对话框（Windows 上是 `MessageBox`），同样是阻塞式。

```vox
ui.SystemMessageBox.info(canvas, "提示", "操作完成", ["确定"]);
ui.SystemMessageBox.warning(canvas, "警告", "确定继续？", ["是", "否"]);
ui.SystemMessageBox.error(canvas, "错误", "加载失败", ["确定"]);
```

| 成员 | 说明 |
|---|---|
| `TYPE_INFO` = `0x1` | 信息图标 |
| `TYPE_WARNING` = `0x2` | 警告图标 |
| `TYPE_ERROR` = `0x10` | 错误图标 |
| `info/warning/error(canvas, title, msg, buttons)` | 原生弹窗，返回按钮文字 |

---

## 11. `ui.ProgressBar`（进度条）

| 字段 | 类型 | 说明 |
|---|---|---|
| `x, y, w, h` | `int` | 位置与尺寸 |
| `value` | `float` | 进度，0.0–1.0 |
| `showText` | `bool` | 是否显示百分比文字 |
| `vertical` | `bool` | 是否竖向 |
| `theme` / `font` | `UITheme` / `Font` | 外观 |
| `borderRadius` | `int` | 圆角 |

```vox
ui.ProgressBar bar = new ui.ProgressBar(20, 20, val=0.5);
bar.draw(canvas);

ui.ProgressBar vbar = new ui.ProgressBar(20, 300, 20, 200, vertical=true);
vbar.setValue(0.75);
vbar.draw(canvas);
```

| 方法 | 说明 |
|---|---|
| `setValue(float)` | 设置进度（内部限制到 0–1） |
| `getValue()` | 读取进度 |
| `setFont` / `setTheme` | 外观 |
| `draw(Window)` | 绘制（每帧一次） |

---

## 12. `ui.Slider`（滑条）

| 字段 | 类型 | 说明 |
|---|---|---|
| `x, y, w, h` | `int` | 位置与尺寸 |
| `minValue` / `maxValue` | `float` | 范围 |
| `value` | `float` | 当前值 |
| `vertical` | `bool` | 是否竖向 |
| `theme` | `UITheme` | 主题 |

```vox
ui.Slider slider = new ui.Slider(20, 20, 300, max=100, val=30);

slider.update(canvas);       // 处理拖拽
slider.draw(canvas);         // 绘制
float v = slider.getValue();
```

| 方法 | 说明 |
|---|---|
| `setValue(float)` | 设置值（限制在 min–max） |
| `getValue()` | 读取值 |
| `setRange(float min, float max)` | 设置范围 |
| `setTheme(UITheme)` | 主题 |
| `update(Window)` | 处理鼠标拖拽（每帧） |
| `draw(Window)` | 绘制（每帧） |

> 拖动滑条时会自动设置全局 `ui.ui_dragging`，避免其他控件同时响应拖拽。

---

## 13. `ui.Switch`（开关）

| 字段 | 类型 | 说明 |
|---|---|---|
| `x, y, w, h` | `int` | 位置与尺寸 |
| `checked` | `bool` | 当前状态 |
| `theme` | `UITheme` | 主题 |

```vox
ui.Switch sw = new ui.Switch(20, 20, 50, false);

sw.update(canvas);      // 处理点击/拖拽和动画
sw.draw(canvas);        // 绘制
if (sw.isChecked()) { /* 开 */ }
```

| 方法 | 说明 |
|---|---|
| `setChecked(bool)` / `isChecked()` | 读写状态 |
| `toggle()` | 切换 |
| `setTheme` | 主题 |
| `update(Window)` | 处理交互与动画（每帧） |
| `draw(Window)` | 绘制（每帧） |

---

## 14. 列表：`ui.ListItem` 与 `ui.ListBox`

### 14.1 `ListItem`

| 字段 | 类型 | 说明 |
|---|---|---|
| `text` | `string` | 文本 |
| `iconImage` | `Image?` | 图标（可空） |
| `iconSvg` | `SVG?` | 图标（可空） |
| `selected` | `bool` | 是否选中 |
| `selectable` | `bool` | 是否允许选中 |

```vox
ui.ListItem item = new ui.ListItem("第一项", null, null, true);
item.selected = true;
```

### 14.2 `ListBox`

| 字段 | 类型 | 说明 |
|---|---|---|
| `x, y, w, h` | `int` | 位置与尺寸 |
| `theme` / `font` | `UITheme` / `Font` | 外观 |
| `items` | `List<ListItem>` | 列表项 |
| `enableShiftSelect` | `bool` | Shift 连选 |
| `enableAltSelect` | `bool` | Alt 点选（多选） |

```vox
ui.ListBox list = new ui.ListBox(20, 20, 260, 320, true, true);
list.addItem("苹果");
list.addItem("香蕉", bananaImage);

list.update(canvas);        // 处理点击/滚动
list.draw(canvas);          // 绘制

foreach (ui.ListItem item; item in list.getSelectedItems()) {
    Debug.log(item.text);
}
```

| 方法 | 说明 |
|---|---|
| `setMultiSelect(shift, alt)` | 设置多选方式 |
| `addItem(text, img=null, svg=null, selectable=true)` | 添加项 |
| `getSelectedItems()` | 选中项（`FinalList<ListItem>`） |
| `getSelectedTexts()` | 选中项文本（`FinalList<string>`） |
| `update(Window)` | 处理点击、键盘、滚轮（每帧） |
| `draw(Window)` | 绘制（每帧） |

> 列表内容超出高度时自动出现滚动条，滚轮可滚动。

---

## 15. `ui.Panel`（虚拟窗口）

`Panel` 是一个可以拖动、四角缩放、关闭的虚拟窗口，内部可以放任意受支持的 UI 控件。子控件使用 Panel 内容区的相对坐标。

```vox
ui.Button btn = new ui.Button(16, 16, 120, 36, "OK");
ui.Panel panel = new ui.Panel(80, 60, 360, 260, "Toolbox");

panel.add(ref btn);

panel.onClose(() => {
    Debug.log("closed");
});

while (!canvas.shouldClose()) {
    canvas.fill(RGB(30, 30, 30));
    panel.update(canvas);
    panel.draw(canvas);
    if (btn.isClicked(canvas)) {
        Debug.log("clicked");
    }
    canvas.update();
}
```

> `add` 需要 `ref`：`panel.add(ref btn)`。这样 Panel 移动的是原控件，而不是副本。

### 15.1 外观

| 方法 | 说明 |
|---|---|
| `setTitle(string)` | 标题文字 |
| `setTitleColor(Color)` | 标题栏纯色，默认蓝色 |
| `setBodyColor(Color)` | 内容区纯色，默认亮灰色 |
| `setBorderColor(Color)` | 边框颜色 |
| `setTitleTextColor(Color)` | 标题文字颜色 |
| `setCloseColor(Color)` | 关闭按钮颜色 |
| `setTitleImage(Image)` / `setTitleSvg(SVG)` | 标题栏图片/SVG |
| `setBodyImage(Image)` / `setBodySvg(SVG)` | 内容区图片/SVG |
| `setTitleFont(Font)` | 标题字体 |

图片/SVG 优先于纯色；图片和 SVG 同时存在时图片优先。

### 15.2 显示、位置与大小

| 方法 | 说明 |
|---|---|
| `show()` / `hide()` | 显示 / 隐藏 |
| `close()` | 关闭并触发回调 |
| `setPosition(x, y)` | 移动 Panel |
| `setSize(w, h)` | 调整大小，最小 `160 x 100` |
| `getX()` / `getY()` / `getWidth()` / `getHeight()` | 读取位置和大小 |
| `isVisible()` | 是否可见 |
| `onClose(any)` | 注册关闭回调 |

### 15.3 拖动与缩放

- 按住标题栏拖动；
- 默认开启四角缩放，鼠标移到左上/右上/左下/右下会切换缩放光标；
- 关闭缩放：

```vox
panel.setResizable(false);
```

新增光标：

```vox
window.CURSOR_SIZE_NWSE
window.CURSOR_SIZE_NESW
window.CURSOR_SIZE_ALL
```

### 15.4 子控件

```vox
ui.Button b = new ui.Button(10, 10, 100, 32, "Button");
ui.Input i = new ui.Input(10, 50, 160, 32);
ui.Slider s = new ui.Slider(10, 90, 160);

panel.add(ref b);
panel.add(ref i);
panel.add(ref s);
```

支持：`Button`、`Input`、`Checkbox`、`Select`、`Label`、`ColorPicker`、`ProgressBar`、`Slider`、`Switch`、`ListBox`。

- 子控件 `x/y` 是相对 Panel 内容区的坐标；
- Panel 移动/缩放时子控件自动跟随；
- `childCount()` 返回数量，`clear()` 清空；
- `MessageBox` / `SystemMessageBox` 是静态工具，`ListItem` 是数据，不是独立可添加控件。

### 15.5 注意

1. Panel 不是裁剪区域，子控件超出内容区仍可能绘制到外面。
2. `Panel.update` 会调用子控件 `update`；`Input` 等控件的 `update` 自带绘制，随后再 `Panel.draw` 可能重复绘制一次。
3. 添加控件必须用 `ref`，并保证控件、Panel 生命周期覆盖使用期间。
4. 子控件坐标已经相对化，不要再手动加 `panel.x/y`。

---


## 16. `ui.ContextMenu`（右键菜单）

带淡入淡出动画和任意层级子菜单的右键菜单。每个叶子项必须绑定一个 **返回 `bool` 的回调**；传错回调类型会在编译期报错。

```vox
using Code.window.*;
using Code.window.ui;   // ContextMenu 在 ui 模块
using Code.window;

ui.ContextMenu menu = new ui.ContextMenu();
menu.setDirection(1);    // 1 右（默认），-1 左

menu.add("直接选择", bool() => {
    Debug.log("test");
    return true;         // true = 接受并关闭；false = 保持打开
});

int group1 = menu.addGroup("Group1");
int group2 = menu.addGroupTo(group1, "Group2");
menu.addTo(group2, "test", bool() => {
    return true;
});

// 每帧
if (menu.handleRightClick(canvas)) { }
menu.update(canvas);
menu.draw(canvas);

if (menu.hasSelection()) {
    List<string> path = menu.takeSelected();
    // 直接选择: ["直接选择"]
    // 嵌套选择: ["Group1", "Group2", "test"]
}
```

| 方法 | 说明 |
|---|---|
| `add(label, bool() action)` | 添加根级叶子项 |
| `addGroup(label)` | 添加根级分组，返回分组 id |
| `addTo(parentId, label, bool() action)` | 往指定分组添加叶子项 |
| `addGroupTo(parentId, label)` | 往指定分组添加子分组 |
| `addSeparator()` | 添加分隔线 |
| `setDirection(1 / -1)` | 子菜单向右 / 向左弹出 |
| `openAt(x, y)` / `openAtMouse(canvas)` | 在指定位置 / 鼠标位置打开 |
| `handleRightClick(canvas)` | 右键打开/关闭的便捷方法 |
| `update(canvas)` / `draw(canvas)` | 每帧更新和绘制 |
| `hasSelection()` / `getSelected()` / `takeSelected()` | 获取完整路径 `List<string>` |
| `setTheme` / `setFont` / `setWidth` / `setRowHeight` | 外观设置 |

叶子回调返回 `true` 时菜单关闭并记录选择；返回 `false` 时菜单保持打开。分组只负责打开子菜单，不触发回调。


## 17. 常见注意事项

1. **调用频率**：所有 `update` / `draw` 都应每帧调用一次。
2. **顺序**：同一帧内先 `update` 再 `draw`；`Button`、`Label`、`ProgressBar` 的 `update` 是空操作，可以直接 `draw`。
3. **输入框焦点**：点击输入框后 `isFocused` 才会为 true；需要键盘输入时确保它已获得焦点。
4. **主题共享**：`UITheme` 可以被多个组件共享；修改主题对象会影响所有引用它的组件。
5. **MessageBox 会阻塞**：弹窗期间主循环暂停；不要在 `draw` 中调用它。
6. **坐标**：普通组件使用窗口像素坐标；加入 `ui.Panel` 后，子控件使用 Panel 内容区的相对坐标。
7. **列表项图标**：`ListItem.iconImage` / `iconSvg` 可以只设置一个，两者都设置时优先图片。

---

## 15. 公共基类 `ui.UI` 与 `ui.UIManager`

所有 UI 组件（`Button`、`Input`、`Checkbox`、`Select`、`Label`、`ColorPicker`、`MessageBox`、`SystemMessageBox`、`ProgressBar`、`Slider`、`Switch`、`ListBox`、`Panel`、`ContextMenu`）都继承 `ui.UI`。

`UI` 提供：

| 成员 | 说明 |
|---|---|
| `x` / `y` / `w` / `h` | 位置与尺寸 |
| `visible` / `enabled` | 显隐与启用 |
| `setPosition(x, y)` / `getX()` / `getY()` | 定位 |
| `setSize(w, h)` / `getWidth()` / `getHeight()` | 尺寸 |
| `setVisible(bool)` / `isVisible()` / `show()` / `hide()` | 显隐 |
| `containsPoint(x, y)` | 命中测试 |
| `draw(Window)` / `update(Window)` | 子类覆盖的绘制/更新 |

`UIManager` 统一管理一组组件：

```vox
ui.UIManager manager = new ui.UIManager();
manager.add(new ui.Button(10, 10, 120, 40, "OK"));
manager.add(new ui.Slider(...), new ui.Checkbox(...));
manager.addAll(new ui.Button(...), new ui.Slider(...));

manager.setPosition(0, canvas.getWidth() - 50, 10);
manager.setVisible(0, true);
manager.draw(canvas);
manager.update(canvas);

int n = manager.count();
ui.UI item = manager.get(0);
```

| 方法 | 说明 |
|---|---|
| `add(*UI)` / `addAll(*UI)` | 添加一个或多个组件 |
| `get(index)` | 按索引取组件 |
| `setPosition(index, x, y)` / `setVisible(index, bool)` | 修改已添加组件 |
| `setVisibleAll(bool)` | 全部显隐 |
| `draw(Window)` / `update(Window)` | 批量绘制/更新 |
| `hitTest(x, y)` | 返回最上层命中的组件 |
| `count()` / `isEmpty()` / `clear()` | 数量与清空 |

> `add` 会保存组件副本；循环中移动组件请用 `manager.setPosition(...)`，或先声明为 `UI` 共享对象再加入。


---

## 18. `ui.FileDialog`（文件/文件夹选择器）

系统原生文件或文件夹选择框，和 `ui.SystemMessageBox` 同属系统级 UI。

```vox
using Code;
using Code.window.*;
using Code.window.ui;

ui.FileDialog dialog = new ui.FileDialog(
    false,
    ["*.v", "*.vox"],
    "选择 Vox 文件"
);

File file = dialog.open();
if (file.path() != "") {
    Debug.log(file.path());
}
```

选择文件夹：

```vox
ui.FileDialog dialog = new ui.FileDialog(true, [], "选择项目文件夹");
File folder = dialog.open();
```

### 构造

```vox
new ui.FileDialog(bool isFolder, List<string> extensions, string title="Open")
```

| 参数 | 类型 | 说明 |
|---|---|---|
| `isFolder` | `bool` | `false` 选文件，`true` 选文件夹 |
| `extensions` | `List<string>` | 文件过滤，如 `["*.v", "*.vox"]`；空列表表示全部 |
| `title` | `string` | 对话框标题，默认 `Open` |

文件夹模式会忽略 `extensions`。

### 方法

| 方法 | 返回 | 说明 |
|---|---|---|
| `open()` | `File` | 打开原生对话框并返回选中的文件或文件夹 |

用户取消时返回：

```vox
new File("")
```

可用 `file.path() == ""` 判断取消。

### 字段

| 字段 | 类型 | 说明 |
|---|---|---|
| `isFolder` | `bool` | 当前选择模式 |
| `extensions` | `List<string>` | 当前过滤器 |
| `title` | `string` | 当前标题 |

注意：`open()` 是阻塞式调用，应放在按钮点击或明确的用户操作里，不要每帧调用。
