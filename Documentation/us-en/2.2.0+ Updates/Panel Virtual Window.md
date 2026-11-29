# Panel: Virtual Window

2.2.0 adds `Panel` to `Code.window.ui`. It is a draggable, resizable, closable virtual window that can contain existing UI widgets.

## Minimal Example

```vox
using Code;
using Code.window;
using Code.window.ui;

window.Window canvas = window.init(900, 600, "Panel Demo");

ui.Button button = new ui.Button(16, 16, 120, 36, "Click");
ui.Panel panel = new ui.Panel(80, 60, 360, 260, "Toolbox");

panel.add(ref button);

panel.onClose(() => {
    Debug.log("panel closed");
});

while (!canvas.shouldClose()) {
    if (window.message(window.QUIT)) break;

    canvas.fill(RGB(30, 30, 30));

    panel.update(canvas);   // drag, resize, close
    panel.draw(canvas);     // panel and children

    if (button.isClicked(canvas)) {
        Debug.log("clicked");
    }

    canvas.update();
}
```

> `Panel.add` takes a `ref` argument. Use `panel.add(ref button)` so the panel operates on the original widget, not a copy.

## Relative Coordinates

A child's original `x/y` becomes its position **relative to the panel content area**. Children move with the panel.

The content-area origin is:

```text
(panel.x + 4, panel.y + 30 + 4)
```

The title bar is 30 pixels tall.

## Appearance

Defaults:

- title bar: blue `RGB(0, 122, 204)`
- body: light gray `RGB(238, 238, 238)`
- title text: white

Replace colors, images or SVG backgrounds:

```vox
panel.setTitleColor(RGB(40, 90, 160));
panel.setBodyColor(RGB(248, 248, 248));
panel.setTitleTextColor(RGB(255, 255, 255));

panel.setTitleImage(myTitleImage);
panel.setTitleSvg(myTitleSvg);
panel.setBodyImage(myBodyImage);
panel.setBodySvg(myBodySvg);
```

Images/SVG take precedence over solid colors; if both are set, the image wins.

## Dragging and Resizing

- Drag the title bar to move the panel;
- four-corner resizing is enabled by default: top-left, top-right, bottom-left, bottom-right;
- disable it with:

```vox
panel.setResizable(false);
```

- hovering a corner changes the cursor to the matching resize cursor;
- the title bar uses a move cursor;
- the close button uses a hand cursor.

New cursor constants:

```vox
window.CURSOR_SIZE_NWSE
window.CURSOR_SIZE_NESW
window.CURSOR_SIZE_ALL
```

## Show, Hide, Position and Size

```vox
panel.show();
panel.hide();

panel.setPosition(120, 80);
panel.setSize(480, 320);

int x = panel.getX();
int y = panel.getY();
int w = panel.getWidth();
int h = panel.getHeight();

bool visible = panel.isVisible();
```

The minimum size is `160 x 100`.

## Close Callback

```vox
panel.onClose(() => {
    Debug.log("panel closed");
});

panel.close();   // also closes from code
```

Clicking the top-right `x` or calling `close()` hides the panel and runs the registered callback once.

## Supported Widgets

Currently supported:

- `Button`
- `Input`
- `Checkbox`
- `Select`
- `Label`
- `ColorPicker`
- `ProgressBar`
- `Slider`
- `Switch`
- `ListBox`

`MessageBox` / `SystemMessageBox` are static dialog helpers, not instance widgets; `ListItem` is list data, not a standalone widget.

## Methods

| Method | Description |
|---|---|
| `add(ref Button/Input/... item)` | Add a widget using panel-relative coordinates |
| `childCount()` | Number of children |
| `clear()` | Remove all children |
| `setTitle(string)` | Set the title |
| `setTitleColor(Color)` | Title bar color |
| `setBodyColor(Color)` | Body color |
| `setBorderColor(Color)` | Border color |
| `setTitleTextColor(Color)` | Title text color |
| `setCloseColor(Color)` | Close button color |
| `setTitleImage(Image)` / `setTitleSvg(SVG)` | Title bar image/SVG |
| `setBodyImage(Image)` / `setBodySvg(SVG)` | Body image/SVG |
| `setTitleFont(Font)` | Title font |
| `setResizable(bool)` | Enable/disable corner resizing |
| `show()` / `hide()` | Show / hide |
| `close()` | Close and run the callback |
| `setPosition(x, y)` | Move the panel |
| `setSize(w, h)` | Resize the panel |
| `onClose(any)` | Register a close callback |
| `update(Window)` | Handle drag/resize/close and call child `update` |
| `draw(Window)` | Draw the panel and children |

## Notes

1. Panel is not a clipping region; children may still draw outside its body.
2. `Panel.update` calls child `update`. Some widgets (`Input`, for example) draw inside `update`, so calling `Panel.draw` afterwards may draw them twice in one frame; adjust per project if needed.
3. Widgets must be added with `ref`, and both the widget and panel must stay alive.
4. Child coordinates are relative; do not add `panel.x/y` manually.
5. Panel uses a module-level current canvas context; draw panels sequentially, not concurrently from multiple threads.
