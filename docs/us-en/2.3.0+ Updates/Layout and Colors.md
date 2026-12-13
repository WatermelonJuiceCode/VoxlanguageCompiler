# Layout and Colors

The `window` module now provides:

- `Rect`: rectangles for layout, hit-testing, insets and offsets
- `Layout`: linear layout (vertical/horizontal, nesting, padding, gap, align)
- `Colors`: 100+ RGB / RGBA presets

All available through `using Code.window.*;`.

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
r.inset(10);
r.inset(10, 20, 10, 20);        // left, top, right, bottom
r.offset(dx, dy);
```

## Layout

```vox
Layout root = new Layout(canvas);        // current window size
// or: new Layout(x, y, width, height)

root.setPadding(10);
root.setPadding(16, 8);                  // horizontal / vertical
root.setPadding(10, 10, 20, 10);         // left, top, right, bottom
root.setGap(8);
root.setAlign(Layout.ALIGN_START);       // START / CENTER / END / STRETCH
```

### Vertical

```vox
Layout root = new Layout(canvas);
root.setPadding(10);
root.setGap(8);

Rect title = root.nextFill(32);          // full width, height 32
Rect body  = root.next(300, 200);        // 300 x 200
Rect rest  = root.nextRemaining();       // eat the remaining height
```

### Horizontal

```vox
Layout header = root.row(64);            // full-width band inside a vertical layout
header.setGap(12);

Rect logo  = header.next(64, 64);
Rect title = header.next(300, 64);
Rect close = header.next(32, 32, Layout.ALIGN_END);
```

### Nesting

```vox
Layout root = new Layout(canvas);
root.setPadding(12);

Layout header = root.row(56);
Layout body   = root.row(root.remaining());

Layout left  = body.column(240);
Layout right = body.column(body.remaining());
```

| Method | Description |
|---|---|
| `next(w, h)` | allocate a rect along the current direction |
| `next(w, h, align)` | allocate with cross-axis alignment |
| `nextFill(size)` | fill cross axis (width for vertical / height for horizontal) |
| `nextRemaining()` | take all remaining main-axis space |
| `spacer(size)` | skip space (without gap) |
| `sub(w, h)` | reserve a rect and return a child layout |
| `row(height)` | full-width band (horizontal child layout) |
| `column(width)` | full-height band (vertical child layout) |
| `reset()` | reset the cursor |
| `contentWidth()/contentHeight()` | size after padding |
| `remaining()` | remaining main-axis size |

## Colors

```vox
canvas.fill(Colors.DARK_BG);
window.draw.text(canvas, "Vox Engine", x, y, Colors.TEXT);
window.draw.rect(canvas, x, y, w, h, Colors.PANEL);
```

Groups:

- Basic: `BLACK / WHITE / RED / GREEN / LIME / BLUE / YELLOW / CYAN / MAGENTA / ORANGE / PURPLE / PINK / BROWN / GRAY / SILVER / MAROON / OLIVE / NAVY / TEAL / ...`
- Shades: `DARK_RED / LIGHT_BLUE / DEEP_SKY_BLUE / ROYAL_BLUE / MIDNIGHT_BLUE / ...`
- Green / orange-red-yellow / purple-pink / cyan-teal / grays (see source)
- Translucent: `CLEAR / BLACK_25 / BLACK_50 / BLACK_75 / WHITE_50 / RED_50 / SHADOW / OVERLAY / FROST ...`
- UI theme: `BG / BACKGROUND / SURFACE / PANEL / BORDER / TEXT / TEXT_MUTED / PRIMARY / SUCCESS / WARNING / DANGER / INFO / LINK / HOVER / PRESSED ...`

Helpers:

```vox
Colors.rgb(64, 160, 255);
Colors.rgba(0, 0, 0, 128);
Colors.hex(0x40A0FF);
```

> Note: `Colors` fields are `static Color` (not `const`, because `constexpr Color` is not valid
> in C++), so they are mutable. Use `new Color(...)` / `Colors.rgb(...)` when you need a copy.
>
> `TRANSPARENT` and `ERROR` are macros in Windows headers, so they are named `CLEAR` and `DANGER`
> (`ERROR_COLOR` is kept as an alias).
