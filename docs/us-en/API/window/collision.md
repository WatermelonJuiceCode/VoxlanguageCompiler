# Collision (window/collision.v)

`Code.window.collision` is a standalone 2D collision detection module. It has moved out of the `Code.window` core and is **not** exposed by `using Code.window;` alone.

You must import it explicitly:

```vox
using Code;
using Code.window;
using Code.window.collision;
```

> Call collision functions through `collision.`, for example `collision.isCollisionPointRect(...)`.
> `window.isCollision...` no longer exists.

---

## 1. Quick Start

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

All functions return `bool`. Rectangle `x, y` is the top-left corner; `y` grows downward.

---

## 2. Points, Rectangles, Circles and Ellipses

### `collision.isCollisionPointRect(px, py, rx, ry, rw, rh)`

Whether a point is inside a rectangle, **including its edges**.

### `collision.isCollisionRectRect(x1, y1, w1, h1, x2, y2, w2, h2)`

Whether two rectangles overlap. Edge/corner contact alone is **not** an overlap.

### `collision.isCollisionRectRectTouching(x1, y1, w1, h1, x2, y2, w2, h2)`

Whether two rectangles overlap or touch at an edge/corner.

### `collision.isCollisionPointCircle(px, py, cx, cy, r)`

Whether a point is inside or on a circle. Parameters are `double`; integers work too.

### `collision.isCollisionCircleCircle(x1, y1, r1, x2, y2, r2)`

Whether two circles overlap or touch.

### `collision.isCollisionCircleRect(cx, cy, r, rx, ry, rw, rh)`

Whether a circle overlaps or touches a rectangle. Negative widths/heights are normalized.

### `collision.isCollisionRectCircle(rx, ry, rw, rh, cx, cy, r)`

Same as `isCollisionCircleRect`, with the rectangle passed first.

### `collision.isCollisionPointEllipse(px, py, cx, cy, rx, ry)`

Whether a point is inside or on an axis-aligned ellipse, including its boundary.

### `collision.isCollisionRectInsideRect(x1, y1, w1, h1, x2, y2, w2, h2)`

Whether the first rectangle is completely inside the second (edge contact counts).

### `collision.isCollisionCircleInsideCircle(x1, y1, r1, x2, y2, r2)`

Whether the first circle is completely inside the second (internal tangency counts).

---

## 3. Segments / Lines

> “Line” functions check finite line segments; `LineLine`, `PointLine`, `LineRect` and `LineCircle` are aliases of their `Segment*` counterparts.

### `collision.isCollisionPointSegment(px, py, ax, ay, bx, by, tolerance=0.0)`

Whether a point is within `tolerance` distance of a segment. `tolerance` is the allowed thickness around the segment; default `0.0`.

### `collision.isCollisionPointLine(px, py, ax, ay, bx, by, tolerance=0.0)`

Alias of `isCollisionPointSegment`.

### `collision.isCollisionSegmentSegment(ax, ay, bx, by, cx, cy, dx, dy)`

Whether two segments intersect or touch, including endpoint contact and collinear overlap.

### `collision.isCollisionLineLine(ax, ay, bx, by, cx, cy, dx, dy)`

Alias of `isCollisionSegmentSegment`.

### `collision.isCollisionSegmentRect(ax, ay, bx, by, rx, ry, rw, rh)`

Whether a segment intersects or touches a rectangle; a segment fully inside the rectangle returns `true`.

### `collision.isCollisionLineRect(ax, ay, bx, by, rx, ry, rw, rh)`

Alias of `isCollisionSegmentRect`.

### `collision.isCollisionSegmentCircle(ax, ay, bx, by, cx, cy, r)`

Whether a segment intersects or touches a circle.

### `collision.isCollisionLineCircle(ax, ay, bx, by, cx, cy, r)`

Alias of `isCollisionSegmentCircle`.

---

## 4. Triangles

### `collision.isCollisionPointTriangle(px, py, ax, ay, bx, by, cx, cy)`

Whether a point is inside or on a triangle. Degenerate triangles (a segment) work too.

### `collision.isCollisionTriangleTriangle(ax, ay, bx, by, cx, cy, dx, dy, ex, ey, fx, fy)`

Whether two triangles overlap or touch.

### `collision.isCollisionTriangleRect(ax, ay, bx, by, cx, cy, rx, ry, rw, rh)`

Whether a triangle intersects or touches a rectangle; includes a triangle inside the rectangle and a rectangle inside the triangle.

### `collision.isCollisionTriangleCircle(ax, ay, bx, by, cx, cy, ccx, ccy, r)`

Whether a triangle intersects or touches a circle; includes the circle center inside the triangle and the triangle fully inside the circle.

---

## 5. Capsules

A capsule is a thick segment: a segment skeleton with semicircular ends.

### `collision.isCollisionPointCapsule(px, py, ax, ay, bx, by, r)`

Whether a point is inside a capsule.

### `collision.isCollisionCapsuleCircle(ax, ay, bx, by, r, cx, cy, cr)`

Whether a capsule and a circle overlap or touch; equivalent to checking the skeleton segment against a circle of radius `r + cr`.

---

## 6. Boundary Rules

| Test | Result on touching / boundary |
|---|---|
| `isCollisionPointRect` | A point on an edge is `true` |
| `isCollisionRectRect` | Edge/corner contact is not overlap → `false` |
| `isCollisionRectRectTouching` | Edge/corner contact is `true` |
| `isCollisionCircleCircle` | Tangency is `true` |
| `isCollisionCircleRect` / `RectCircle` | Tangency is `true` |
| `isCollisionPointCircle` / `PointEllipse` | Boundary is `true` |
| `isCollisionPointSegment` / `PointLine` | Distance to segment ≤ `tolerance` is `true` |
| Segment, triangle and circle tests | Contact counts as `true` |

The integer legacy functions `isCollisionPointRect`, `isCollisionRectRect` and `isCollisionCircleCircle` are still available, but must now be called through the `collision.` namespace.
