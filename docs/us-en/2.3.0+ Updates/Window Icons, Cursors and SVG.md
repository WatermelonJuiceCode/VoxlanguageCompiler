# Window Icons, Cursors and SVG Scaling

## Window Icon

`iconPath` on `window.init(...)` / `new window.Window(...)` is now honored:

```vox
window.Window canvas = window.init(
    title="Vox Engine",
    iconPath="../resources/icons/Vox Logo.ico"
);

// Change at runtime
canvas.setIcon("../resources/images/Vox Logo.png");
```

- `.ico` uses Win32 `LoadImageW` + `WM_SETICON` (large and small icons);
- `.png` / `.jpg` etc. are decoded with stb_image and applied via `SDL_SetWindowIcon`;
- relative paths resolve from the `.v` source directory;
- new `Window.setIcon(string)`.

## Cursors

The `Cursor` constants are clearer than raw integers:

```vox
window.setCursor(window.Cursor.HAND);
window.setCursor(window.Cursor.IBEAM);
window.setCursor(window.Cursor.ARROW);
```

Convenience helpers are also available:

```vox
window.setCursorArrow();
window.setCursorIBeam();
window.setCursorHand();
window.setCursorCross();
window.setCursorSizeNWSE();
window.setCursorSizeNESW();
window.setCursorSizeAll();
```

The old `CURSOR_*` constants remain.

## Lossless SVG Scaling

The old parser tessellated every curve into 12 fixed segments at load time, so scaling the point list produced fixed-resolution graininess. Now:

- `<path>` keeps its original `d` data;
- curves are re-tessellated at draw time for the target pixel size (cached per scale);
- minimum 16, maximum 512 segments;
- fills use 4× vertical supersampling;
- thick strokes use per-pixel distance coverage;
- `<g fill="...">` / `<g stroke="...">` are inherited by children.

```vox
window.draw.svg(canvas, icon, 20, 20, 30, 30);
window.draw.svg(canvas, icon, 80, 20, 120, 120);   // re-tessellated for 120px
```

The same SVG stays smooth at 30px, 120px and 500px.

## UI Base Class and UIManager

All `window.ui` widgets inherit from `window.ui.UI`:

```vox
ui.UI ui = new ui.Button(10, 10, 120, 40, "OK");
ui.UIManager manager = new ui.UIManager();
manager.add(new ui.Button(...), new ui.Slider(...));
manager.addAll(new ui.Button(...), new ui.Checkbox(...));
manager.setPosition(0, canvas.getWidth() - 50, 10);
manager.draw(canvas);
manager.update(canvas);
```

`UI` provides `setPosition` / `getX` / `getY` / `setVisible` / `containsPoint`; `UIManager` handles batch draw/update/visibility/hit-testing.

> `UIManager.add` stores a copy of the widget. To move it from the loop, use `manager.setPosition(index, x, y)`, or declare the widget as a shared `UI` object before adding it.