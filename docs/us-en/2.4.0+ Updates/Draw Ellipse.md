# Draw Ellipse (2.4.0)

`window.draw` adds:

```vox
window.draw.ellipse(canvas, cx, cy, rx, ry, color, fill=true, thickness=1);
```

- `cx, cy`: ellipse center
- `rx, ry`: horizontal and vertical radii
- `fill=true` for a filled ellipse, `false` for an outline
- `thickness`: outline width

```vox
window.draw.ellipse(canvas, 200, 150, 100, 50, window.Colors.YELLOW);
window.draw.ellipse(canvas, 200, 150, 100, 50, window.Colors.RED, false, 3);
```

It is backed by an anti-aliased `vox_draw_ellipse()` runtime implementation and listed in the Draw section of `docs/us-en/API/window/window.md`.
