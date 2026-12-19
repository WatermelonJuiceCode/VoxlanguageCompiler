# Collision 碰撞检测（window/collision.v）

`Code.window.collision` 是独立的二维碰撞检测模块。它已经从 `Code.window` 核心中移出，**不会**随 `using Code.window;` 自动暴露。

必须显式导入：

```vox
using Code;
using Code.window;
using Code.window.collision;
```

> 碰撞函数通过 `collision.` 访问，例如 `collision.isCollisionPointRect(...)`。
> 不要用 `window.isCollision...`，核心模块里已经没有这些函数。

---

## 1. 快速上手

```vox
using Code;
using Code.window;
using Code.window.collision;

if (collision.isCollisionRectRect(
        player.x, player.y, player.w, player.h,
        rock.x, rock.y, rock.w, rock.h)) {
    Debug.log("hit!");
}
```

全部函数返回 `bool`。矩形坐标 `x, y` 是左上角，`y` 向下增长。

---

## 2. 点、矩形、圆、椭圆

### `collision.isCollisionPointRect(px, py, rx, ry, rw, rh)`

点是否在矩形内，**包含边界**。

```vox
collision.isCollisionPointRect(5, 5, 0, 0, 10, 10); // true
```

### `collision.isCollisionRectRect(x1, y1, w1, h1, x2, y2, w2, h2)`

两个矩形是否重叠。只接触边或角不算重叠。

```vox
collision.isCollisionRectRect(0, 0, 10, 10, 10, 0, 10, 10); // false
```

### `collision.isCollisionRectRectTouching(x1, y1, w1, h1, x2, y2, w2, h2)`

两个矩形是否重叠或**接触**（边、角接触也算）。

```vox
collision.isCollisionRectRectTouching(0, 0, 10, 10, 10, 0, 10, 10); // true
```

### `collision.isCollisionPointCircle(px, py, cx, cy, r)`

点是否在圆内或圆周上。参数为 `double`，整数可自动传入。

```vox
collision.isCollisionPointCircle(3, 4, 0, 0, 5); // true
```

### `collision.isCollisionCircleCircle(x1, y1, r1, x2, y2, r2)`

两个圆是否重叠或相切。

```vox
collision.isCollisionCircleCircle(0, 0, 5, 10, 0, 5); // true
```

### `collision.isCollisionCircleRect(cx, cy, r, rx, ry, rw, rh)`

圆与矩形是否重叠或接触。负数宽高会自动规范化。

```vox
collision.isCollisionCircleRect(10, 5, 2, 0, 0, 10, 10); // true
```

### `collision.isCollisionRectCircle(rx, ry, rw, rh, cx, cy, r)`

和 `isCollisionCircleRect` 相同，只是矩形参数在前。

### `collision.isCollisionPointEllipse(px, py, cx, cy, rx, ry)`

点是否在轴对齐椭圆内或边界上，包含边界。

```vox
collision.isCollisionPointEllipse(5, 0, 0, 0, 10, 5); // true
```

### `collision.isCollisionRectInsideRect(x1, y1, w1, h1, x2, y2, w2, h2)`

第一个矩形是否完全在第二个矩形内（边贴边也算）。

### `collision.isCollisionCircleInsideCircle(x1, y1, r1, x2, y2, r2)`

第一个圆是否完全在第二个圆内（内切也算）。

---

## 3. 线段 / 直线

> 这里的 “Line” 函数实际上检测的是有限线段；`LineLine`、`PointLine`、`LineRect`、`LineCircle` 是 `Segment*` 的别名，方便按线来理解。

### `collision.isCollisionPointSegment(px, py, ax, ay, bx, by, tolerance=0.0)`

点是否在线段 `tolerance` 距离内。`tolerance` 是线段两侧允许的厚度，默认 `0.0`。

```vox
collision.isCollisionPointSegment(5, 1, 0, 0, 10, 0, 1); // true
collision.isCollisionPointSegment(5, 1, 0, 0, 10, 0);    // false
```

### `collision.isCollisionPointLine(px, py, ax, ay, bx, by, tolerance=0.0)`

`isCollisionPointSegment` 的别名。

### `collision.isCollisionSegmentSegment(ax, ay, bx, by, cx, cy, dx, dy)`

两条线段是否相交或接触，包含端点接触和共线重叠。

```vox
collision.isCollisionSegmentSegment(0, 0, 10, 10, 0, 10, 10, 0); // true
```

### `collision.isCollisionLineLine(ax, ay, bx, by, cx, cy, dx, dy)`

`isCollisionSegmentSegment` 的别名。

### `collision.isCollisionSegmentRect(ax, ay, bx, by, rx, ry, rw, rh)`

线段是否与矩形相交或接触（线段完全在矩形内也返回 `true`）。

### `collision.isCollisionLineRect(ax, ay, bx, by, rx, ry, rw, rh)`

`isCollisionSegmentRect` 的别名。

### `collision.isCollisionSegmentCircle(ax, ay, bx, by, cx, cy, r)`

线段是否与圆相交或接触。

```vox
collision.isCollisionSegmentCircle(0, 5, 20, 5, 5, 5, 2); // true
```

### `collision.isCollisionLineCircle(ax, ay, bx, by, cx, cy, r)`

`isCollisionSegmentCircle` 的别名。

---

## 4. 三角形

### `collision.isCollisionPointTriangle(px, py, ax, ay, bx, by, cx, cy)`

点是否在三角形内或边界上。退化成线段的三角形也能检测。

### `collision.isCollisionTriangleTriangle(ax, ay, bx, by, cx, cy, dx, dy, ex, ey, fx, fy)`

两个三角形是否重叠或接触。

### `collision.isCollisionTriangleRect(ax, ay, bx, by, cx, cy, rx, ry, rw, rh)`

三角形是否与矩形相交或接触；包含“三角形在矩形内”和“矩形在三角形内”的情况。

### `collision.isCollisionTriangleCircle(ax, ay, bx, by, cx, cy, ccx, ccy, r)`

三角形是否与圆相交或接触，包含圆心在三角形内、三角形完全在圆内等情况。

```vox
// 三角形 (0,0)-(20,0)-(0,20) 与圆心 (5,5)、半径 1 的圆
collision.isCollisionTriangleCircle(0, 0, 20, 0, 0, 20, 5, 5, 1); // true
```

---

## 5. 胶囊体（Capsule）

胶囊体可以理解为“以线段为骨架、两端为半圆的粗线”。

### `collision.isCollisionPointCapsule(px, py, ax, ay, bx, by, r)`

点是否在胶囊体内。

```vox
collision.isCollisionPointCapsule(5, 2, 0, 0, 10, 0, 2); // true
```

### `collision.isCollisionCapsuleCircle(ax, ay, bx, by, r, cx, cy, cr)`

胶囊体与圆是否重叠或接触；等价于检测骨架线段与半径为 `r + cr` 的圆。

---

## 6. 边界规则汇总

| 情况 | 边界/接触时 |
|---|---|
| `isCollisionPointRect` | 点在边上算 `true` |
| `isCollisionRectRect` | 边/角接触不算重叠，返回 `false` |
| `isCollisionRectRectTouching` | 边/角接触算 `true` |
| `isCollisionCircleCircle` | 相切算 `true` |
| `isCollisionCircleRect` / `RectCircle` | 相切算 `true` |
| `isCollisionPointCircle` / `PointEllipse` | 边界算 `true` |
| `isCollisionPointSegment` / `PointLine` | 到线段距离 ≤ `tolerance` 算 `true` |
| 线段、三角形、圆相关函数 | 接触即算 `true` |

需要整数版本的旧接口已全部保留：`isCollisionPointRect`、`isCollisionRectRect`、`isCollisionCircleCircle` 仍可用，只是现在必须通过 `collision.` 命名空间调用。
