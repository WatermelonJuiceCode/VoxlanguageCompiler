# Layout 排版与 Colors 颜色预设

`window` 模块新增了：

- `Rect`：矩形（布局、命中测试、内缩/偏移）
- `Layout`：线性排版（垂直/水平、嵌套、padding、gap、align）
- `Colors`：一百多个 RGB / RGBA 预设颜色

三者都在 `using Code.window.*;` 的作用域里。

## Rect

```vox
Rect r = new Rect(10, 10, 200, 80);
r.right();        // x + width
r.bottom();       // y + height
r.centerX();      // x + width / 2
r.centerY();
r.isEmpty();
r.contains(mouseX, mouseY);
r.intersects(otherRect);
r.inset(10);                    // 四边各内缩 10
r.inset(10, 20, 10, 20);        // left, top, right, bottom
r.offset(dx, dy);
```

## Layout

```vox
Layout root = new Layout(canvas);        // 用窗口当前大小
// 或者：new Layout(x, y, width, height)

root.setPadding(10);                     // 四边 10
root.setPadding(16, 8);                  // 水平 16 / 垂直 8
root.setPadding(10, 10, 20, 10);         // left, top, right, bottom
root.setGap(8);                          // 两个 item 之间的间距
root.setAlign(Layout.ALIGN_START);       // START / CENTER / END / STRETCH
```

### 垂直布局

```vox
Layout root = new Layout(canvas);
root.setPadding(10);
root.setGap(8);

Rect title = root.nextFill(32);          // 占满宽度，高度 32
Rect body  = root.next(300, 200);        // 宽 300、高 200
Rect rest  = root.nextRemaining();       // 吃掉剩余高度
```

### 水平布局

```vox
Layout header = root.row(64);            // 在垂直布局里占一条整宽横带
header.setGap(12);

Rect logo  = header.next(64, 64);
Rect title = header.next(300, 64);
Rect close = header.next(32, 32, Layout.ALIGN_END);
```

### 嵌套

```vox
Layout root = new Layout(canvas);
root.setPadding(12);

Layout header = root.row(56);
Layout body   = root.row(root.remaining());   // 剩余区域

Layout left  = body.column(240);              // 左栏 240 宽
Layout right = body.column(body.remaining()); // 右栏吃掉剩余宽度
```

常用方法：

| 方法 | 说明 |
|---|---|
| `next(w, h)` | 按当前方向分配一个矩形 |
| `next(w, h, align)` | 指定交叉轴对齐 |
| `nextFill(size)` | 垂直布局占满宽度 / 水平布局占满高度 |
| `nextRemaining()` | 吃掉主轴剩余空间 |
| `spacer(size)` | 空出一段距离（不加 gap） |
| `sub(w, h)` | 预留区域并返回子布局 |
| `row(height)` | 垂直布局里的整宽横带（水平子布局） |
| `column(width)` | 水平布局里的整高竖带（垂直子布局） |
| `reset()` | 游标回到起点 |
| `contentWidth()/contentHeight()` | 去掉 padding 后的内容尺寸 |
| `remaining()` | 主轴剩余尺寸 |

## Colors

```vox
canvas.fill(Colors.DARK_BG);
window.draw.text(canvas, "Vox Engine", x, y, Colors.TEXT);

window.draw.rect(canvas, x, y, w, h, Colors.PANEL);
window.draw.rect(canvas, x, y, w, h, Colors.PRIMARY_50);
```

提供的分类：

- 基础：`BLACK / WHITE / RED / GREEN / LIME / BLUE / YELLOW / CYAN / MAGENTA / ORANGE / PURPLE / PINK / BROWN / GRAY / SILVER / MAROON / OLIVE / NAVY / TEAL / ...`
- 深浅：`DARK_RED / LIGHT_BLUE / DEEP_SKY_BLUE / ROYAL_BLUE / MIDNIGHT_BLUE / ...`
- 绿色系、橙/红/黄、紫/粉、青/蓝绿、灰阶（见源码）
- 半透明：`CLEAR / BLACK_25 / BLACK_50 / BLACK_75 / WHITE_50 / RED_50 / SHADOW / OVERLAY / FROST ...`
- UI 主题：`BG / BACKGROUND / SURFACE / PANEL / BORDER / TEXT / TEXT_MUTED / PRIMARY / SUCCESS / WARNING / DANGER / INFO / LINK / HOVER / PRESSED ...`

辅助构造：

```vox
Colors.rgb(64, 160, 255);
Colors.rgba(0, 0, 0, 128);
Colors.hex(0x40A0FF);
```

> 注意：`Colors` 的字段是 `static Color`（不是 `const`，因为 C++ 里 `constexpr Color` 不合法），
> 可以被修改；需要独立副本时用 `new Color(...)` 或 `Colors.rgb(...)`。
>
> `TRANSPARENT` 和 `ERROR` 在 Windows 头文件里是宏，所以分别叫 `CLEAR` 和 `DANGER`
> （`ERROR_COLOR` 也保留了一份）。
