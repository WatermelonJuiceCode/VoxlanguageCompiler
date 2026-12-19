# Draw 绘制椭圆（2.4.0）

`window.draw` 新增：

```vox
window.draw.ellipse(canvas, cx, cy, rx, ry, color, fill=true, thickness=1);
```

- `cx, cy`：椭圆中心
- `rx, ry`：水平和垂直半径
- `fill=true` 实心填充，`false` 空心描边
- `thickness`：描边线宽

```vox
window.draw.ellipse(canvas, 200, 150, 100, 50, window.Colors.YELLOW);
window.draw.ellipse(canvas, 200, 150, 100, 50, window.Colors.RED, false, 3);
```

底层由 `vox_draw_ellipse()` 实现，带抗锯齿，并已在 API 文档 `docs/zh-cn/API/window/window.md` 的 Draw 部分列出。
