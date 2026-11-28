# Turtle Turtle Graphics（window/turtle.v）

`Code.window.turtle` provides a "turtle pen" (`Pen`): it records the traveled path and finally draws everything onto the window via `draw`. Suitable for drawing geometric shapes, fractals and spirals, and can also act as a lightweight trajectory recorder.

```
using Code;
using Code.window;
using Code.window.turtle;
```

> 
> Access via `turtle.`: `turtle.Pen`, `turtle.PenSegment`.

## 1. Quick Start

```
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
    pen.draw(canvas);          // Draw path + pen arrow cursor
    canvas.update();
}
canvas.quit();
window.quit();
```

## 2. `turtle.Pen`

### 2.1 Constructor

```
turtle.Pen pen = new turtle.Pen(startX=100.0, startY=100.0);
```

| Parameter | Default | Description |
| --- | --- | --- |
| `startX` / `startY` | 0.0 | Initial position (window‑pixel coordinates) |

Initial state: angle `0°` (facing right), pen down, white color, thickness 2, arrow‑cursor visible.

### 2.2 Direction & Movement

Angles are measured in **degrees**. `0°` points right, `90°` points down (screen Y‑axis points downward).

| Method | Description |
| --- | --- |
| `forward(double val)` | Move forward `val` pixels along current heading |
| `backward(double val)` | Move backward (equivalent to `forward(-val)`) |
| `turnRight(double val)` | Rotate clockwise by `val` degrees |
| `turnLeft(double val)` | Rotate counter‑clockwise by `val` degrees |
| `goto(double x, double y)` | Teleport to new coordinate; records line segment if pen is down |

```
pen.forward(100);
pen.turnRight(90);
pen.forward(100);
pen.turnLeft(45);
pen.goto(400, 300);
```

### 2.3 Pen Down / Pen Up

| Method | Description |
| --- | --- |
| `penDown()` | Lower pen; subsequent movement records trajectory (enabled by default) |
| `penUp()` | Raise pen; movement leaves no trail |

```
pen.penUp();
pen.goto(100, 100);
pen.penDown();
pen.forward(200);
```

### 2.4 Appearance

| Method | Description |
| --- | --- |
| `setColor(Color)` | Set trail color |
| `setThickness(int)` | Set trail thickness |
| `setCursorColor(Color)` | Set arrow‑cursor color |
| `setCursorSize(double)` | Set arrow‑cursor size |
| `showCursor(bool)` | Toggle visibility of arrow cursor |

### 2.5 Drawing & Clearing

| Method | Description |
| --- | --- |
| `draw(Window canvas)` | Render recorded trails onto window and draw arrow cursor |
| `clear()` | Erase all stored trajectories; preserves position and heading |

```
pen.clear();
pen.draw(canvas);
```

> 
> `draw` only redraws stored historical segments and does **not** clear the screen automatically. To produce animated trails, call `canvas.fill(...)` before `pen.draw(canvas)` inside your loop.

## 3. Example: Spiral

```
turtle.Pen pen = new turtle.Pen(400, 300);
pen.setColor(window.RGB(120, 200, 255));
pen.setThickness(2);
for (int i = 0; i < 120; i++) {
    pen.forward(2 + i * 1.2);
    pen.turnRight(30);
}
// Inside main loop
canvas.fill(window.RGB(15, 15, 15));
pen.draw(canvas);
```

## 4. `turtle.PenSegment` (Trail Segment)

Internally `Pen` stores each trail segment as `PenSegment`. You may also use it standalone:

```
turtle.PenSegment seg = new turtle.PenSegment(
    x1, y1, x2, y2, window.RGB(255, 0, 0), 2
);
```

| Field | Type | Description |
| --- | --- | --- |
| `x1, y1` | `double` | Start point |
| `x2, y2` | `double` | End point |
| `color` | `Color` | Segment color |
| `thickness` | `int` | Segment thickness |

> 
> `Pen.path` is private; you cannot obtain the raw segment list directly. Record segments manually on the outside if you require custom rendering.

## 5. Notes

1. **Angle direction**: `0°` points right, `90°` points down. `turnRight` increases angle value; `turnLeft` decreases it.
2. **Path accumulation**: `forward` / `goto` append new segments when pen is down. Remember to call `clear()` after long loops, otherwise the path list keeps growing.
3. **`draw` does not clear screen**: it only draws trails; screen clearing is handled by `canvas.fill(...)`.
4. **Coordinates are window pixels**: perform coordinate conversion yourself if window resizes or scaling is needed.
5. **No built‑in multithreading**: all operations run on main thread; suitable for small‑volume per‑frame drawing.