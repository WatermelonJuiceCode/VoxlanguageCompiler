# Turtle 海龟绘图（window/turtle.v）

`Code.window.turtle` 提供一支“海龟画笔”（`Pen`）：记录经过的路径，最后由 `draw` 一次性画到窗口上。适合画几何图形、分形、螺旋线，也可以当作轻量级的轨迹记录器。

```vox
using Code;
using Code.window;
using Code.window.turtle;
```

> 通过 `turtle.` 访问：`turtle.Pen`、`turtle.PenSegment`。

---

## 1. 快速上手

```vox
using Code;
using Code.window;
using Code.window.turtle;

window.Window canvas = window.init(width=800, height=600, title="Turtle");
turtle.Pen pen = new turtle.Pen(300, 300);

pen.setColor(window.RGB(255, 200, 0));
pen.setThickness(3);

for (int i = 0; i < 4; i++) {
    pen.forward(120);
    pen.turnRight(90);
}

while (!canvas.shouldClose()) {
    if (window.message(window.QUIT)) break;

    canvas.fill(window.RGB(20, 20, 20));
    pen.draw(canvas);          // 画出路径 + 画笔箭头
    canvas.update();
}

canvas.quit();
window.quit();
```

---

## 2. `turtle.Pen`

### 2.1 构造

```vox
turtle.Pen pen = new turtle.Pen(startX=100.0, startY=100.0);
```

| 参数 | 默认 | 说明 |
|---|---|---|
| `startX` / `startY` | 0.0 | 初始位置（窗口像素坐标） |

初始状态：角度 `0°`（朝右）、画笔落下、白色、粗细 2、显示箭头光标。

### 2.2 方向与移动

角度使用**度**，`0°` 朝右，`90°` 朝下（屏幕坐标 Y 轴向下）。

| 方法 | 说明 |
|---|---|
| `forward(double val)` | 沿当前方向前进 `val` 像素 |
| `backward(double val)` | 后退（等价于 `forward(-val)`） |
| `turnRight(double val)` | 顺时针转 `val` 度 |
| `turnLeft(double val)` | 逆时针转 `val` 度 |
| `goto(double x, double y)` | 直接移动到新坐标（落笔时会记录线段） |

```vox
pen.forward(100);
pen.turnRight(90);
pen.forward(100);
pen.turnLeft(45);
pen.goto(400, 300);
```

### 2.3 落笔 / 抬笔

| 方法 | 说明 |
|---|---|
| `penDown()` | 落下画笔，之后的移动会记录轨迹（默认已落下） |
| `penUp()` | 抬起画笔，移动不留下轨迹 |

```vox
pen.penUp();
pen.goto(100, 100);
pen.penDown();
pen.forward(200);
```

### 2.4 外观

| 方法 | 说明 |
|---|---|
| `setColor(Color)` | 轨迹颜色 |
| `setThickness(int)` | 轨迹粗细 |
| `setCursorColor(Color)` | 箭头光标颜色 |
| `setCursorSize(double)` | 箭头光标大小 |
| `showCursor(bool)` | 是否显示箭头光标 |

### 2.5 绘制与清理

| 方法 | 说明 |
|---|---|
| `draw(Window canvas)` | 把已有轨迹画到窗口，并绘制箭头光标 |
| `clear()` | 清空所有轨迹（不改变当前位置/方向） |

```vox
pen.clear();
pen.draw(canvas);
```

> `draw` 每帧只是重画历史线段，不会自动清屏；要得到“动画轨迹”，在循环里先 `canvas.fill(...)` 再 `pen.draw(canvas)`。

---

## 3. 示例：螺旋线

```vox
turtle.Pen pen = new turtle.Pen(400, 300);
pen.setColor(window.RGB(120, 200, 255));
pen.setThickness(2);

for (int i = 0; i < 120; i++) {
    pen.forward(2 + i * 1.2);
    pen.turnRight(30);
}

// 在主循环里
canvas.fill(window.RGB(15, 15, 15));
pen.draw(canvas);
```

---

## 4. `turtle.PenSegment`（轨迹线段）

`Pen` 内部用 `PenSegment` 保存每一段轨迹。它也可以单独使用：

```vox
turtle.PenSegment seg = new turtle.PenSegment(
    x1, y1, x2, y2, window.RGB(255, 0, 0), 2
);
```

| 字段 | 类型 | 说明 |
|---|---|---|
| `x1, y1` | `double` | 起点 |
| `x2, y2` | `double` | 终点 |
| `color` | `Color` | 颜色 |
| `thickness` | `int` | 粗细 |

> `Pen.path` 是私有的，不能直接拿到线段列表；如果需要自定义渲染，请自己在外部记录线段。

---

## 5. 注意事项

1. **角度方向**：`0°` 向右、`90°` 向下；`turnRight` 增加角度，`turnLeft` 减少角度。
2. **路径会累积**：`forward`/`goto` 在落笔状态下会不断添加线段；长循环后记得 `clear()`，否则路径列表会一直增长。
3. **`draw` 不负责清屏**：它只画轨迹；清屏由 `canvas.fill(...)` 负责。
4. **坐标是窗口像素**：窗口大小变化或需要缩放时，请自行换算海龟坐标。
5. **没有自动多线程**：所有操作都在主线程，适合每帧少量绘制。
