# Standalone Collision Module (2.4.0)

2.4.0 moves collision detection out of the `window` core (`_init_.v`) into `Lib/Code/window/collision.v`, module `Code.window.collision`.

Import it explicitly:

```vox
using Code.window.collision;
```

Then call through `collision.`; the old `window.isCollision...` functions are removed:

```vox
collision.isCollisionPointRect(px, py, rx, ry, rw, rh)
collision.isCollisionCircleRect(cx, cy, r, rx, ry, rw, rh)
collision.isCollisionRectCircle(rx, ry, rw, rh, cx, cy, r)
```

The original `isCollisionPointRect`, `isCollisionRectRect` and `isCollisionCircleCircle` remain, with new point/circle, circle/rectangle, ellipse, containment, touching-rectangle, segment, triangle and capsule tests. See `docs/us-en/API/window/collision.md` for the full list.

`window.ui` now explicitly imports `Code.window.collision` and uses `collision.isCollisionPointRect(...)`.
