# UI Components（window/ui.v）

`Code.window.ui` provides a set of self‑rendered modern UI components: themes, buttons, input boxes, checkboxes, dropdown boxes, labels, color pickers, message boxes, progress bars, sliders, switches and list controls.

```
using Code;
using Code.window;
using Code.window.ui;
```

> 
> All components are accessed via `ui.`, e.g. `ui.Button`, `ui.UITheme`, `ui.MessageBox`.
> Component coordinates are window pixel coordinates, normally placed between `canvas.fill(...)` and `canvas.update()`.

## 1. Minimal Example

```
using Code;
using Code.window;
using Code.window.ui;
window.Window canvas = window.init(width=800, height=600, title="UI Demo");
ui.Button btn = new ui.Button(40, 40, 160, 44, "Click Me");
ui.Input input = new ui.Input(40, 110, 300, 40, "Enter your name...");
ui.Checkbox checkbox = new ui.Checkbox(40, 170, "Agree to terms");
ui.Slider slider = new ui.Slider(40, 230, 300, max=100);
while (!canvas.shouldClose()) {
    if (window.message(window.QUIT)) break;
    canvas.fill(window.RGB(30, 30, 30));
    btn.draw(canvas);
    if (btn.isClicked(canvas)) {
        Debug.log("Button clicked");
    }
    input.update(canvas);              // Input: update handles input and draws
    checkbox.update(canvas);           // Checkbox: update toggles state and draws
    slider.update(canvas);             // Slider: update processes dragging
    slider.draw(canvas);               //         then perform drawing
    canvas.update();
}
```

> 
> Per‑frame invocation patterns differ per component. Some components perform drawing inside `update()`, others require separate `update()` + `draw()`. Each component documents its calling convention.

## 2. `ui.UITheme`

### 2.1 Fields

| Field | Type | Description |
| --- | --- | --- |
| `normalBg` | `Color` | Normal background |
| `hoverBg` | `Color` | Hover background |
| `activeBg` | `Color` | Pressed / active background |
| `disabledBg` | `Color` | Disabled background |
| `textColor` | `Color` | Text color |
| `disabledTextColor` | `Color` | Disabled‑state text color |
| `borderColor` | `Color` | Border color |
| `focusBorderColor` | `Color` | Focus border color |
| `selectionBg` | `Color` | Selection background (input / list) |
| `borderRadius` | `int` | Corner radius |

### 2.2 Constructors & Presets

```
ui.UITheme t1 = new ui.UITheme();                 // Default dark theme
ui.UITheme t2 = new ui.UITheme(
    normalBg, hoverBg, activeBg, textColor, borderRadius=6
);
ui.UITheme light = ui.UITheme.light();
ui.UITheme dark = ui.UITheme.dark();
ui.UITheme modern = ui.UITheme.modernDark();
```

Module global `ui.defaultUITheme` (default dark) is used when components have no explicit theme assigned.

```
btn.setTheme(ui.UITheme.modernDark());
```

## 3. `ui.Button`

### 3.1 Fields

| Field | Type | Description |
| --- | --- | --- |
| `x, y, w, h` | `int` | Position and dimensions |
| `text` | `string` | Button caption |
| `enabled` | `bool` | Enable‑state; grays out and blocks interaction when false |
| `bgImage` | `Image` | Background image; takes precedence over solid color |
| `bgSvg` | `SVG` | Background SVG; active when `bgImage` is empty |
| `theme` | `UITheme` | Component theme |
| `font` | `Font` | Text font |

### 3.2 Constructor

```
ui.Button btn = new ui.Button(x=0, y=0, width=120, height=40,
                              text="", enabled=true);
```

### 3.3 Methods

| Method | Description |
| --- | --- |
| `setFont(Font)` | Assign font |
| `setImage(Image)` | Assign background image |
| `setSvg(SVG)` | Assign background SVG |
| `setEnabled(bool)` | Toggle enabled status |
| `setTheme(UITheme)` | Assign theme |
| `click()` | Simulate a programmatic click; next `isClicked` returns true |
| `isHovered(Window)` | Test mouse hover state |
| `isPressed(Window)` | Test pressed state (hover + left mouse held) |
| `isClicked(Window)` | Detect click edge for this frame; also triggered by `click()` |
| `draw(Window)` | Draw button |

```
btn.draw(canvas);
if (btn.isClicked(canvas)) {
    // click‑handling logic
}
```

## 4. `ui.Input`

### 4.1 Fields

| Field | Type | Description |
| --- | --- | --- |
| `x, y, w, h` | `int` | Position and dimensions |
| `text` | `string` | Editable text content (read‑write) |
| `placeholder` | `string` | Placeholder hint text |
| `isFocused` | `bool` | Keyboard focus status (set on mouse click) |
| `isPassword` | `bool` | Password mode; renders content as dots |
| `isMultiLine` | `bool` | Multiline editing mode |
| `isReadOnly` | `bool` | Global read‑only flag |
| `readOnlyStart` / `readOnlyEnd` | `int` | Partial read‑only range; `-1` means no restriction |
| `cursorIndex` | `int` | Caret character index |
| `selectAnchor` | `int` | Selection anchor position |
| `scrollOffset` / `scrollY` | `int` | Horizontal / vertical scroll offset |
| `lineHeight` | `int` | Line height |
| `blinkSpeed` | `int` | Caret blink rate; `0` disables blinking |
| `cursorWidth` | `int` | Caret pixel width |
| `cursorColor` | `Color` | Caret color |
| `cursorImage` / `cursorSvg` | `Image` / `SVG` | Custom caret graphic |
| `allowSelectAll` | `bool` | Enable Ctrl+A select‑all |
| `allowUndoRedo` | `bool` | Enable Ctrl+Z / Ctrl+Y undo‑redo |
| `tabSpaces` | `int` | Number of spaces inserted for Tab key |
| `theme` / `font` | `UITheme` / `Font` | Appearance configuration |

### 4.2 Constructor

```
ui.Input input = new ui.Input(
    x=0, y=0, width=200, height=40,
    placeholder="Please enter content...",
    isMultiLine=false,
    allowSelectAll=true,
    allowUndoRedo=true,
    tabSpaces=4
);
```

### 4.3 Methods

| Method | Description |
| --- | --- |
| `update(Window)` | **Process input and render; invoke once per frame** |
| `draw(Window)` | Render only; normally not called manually |
| `setFont(Font)` | Assign font and adjust derived `lineHeight` |
| `setPassword(bool)` | Toggle password mode |
| `setReadOnly(bool)` | Toggle global read‑only |
| `setReadOnlyRange(start, end, ro=true)` | Define partial read‑only segment; `ro=false` clears restriction |
| `isPosReadOnly(pos)` / `isRangeReadOnly(start, end)` | Query read‑only status for position / span |
| `setTheme(UITheme)` | Assign theme |
| `setBlinkSpeed(int)` | Set caret blink speed; negative values clamped to `0` |
| `setCursorImage(Image)` / `setCursorSvg(SVG)` | Assign custom caret graphic |
| `getText()` / `setText(string)` | Read / write text content |
| `getCursorPos()` / `setCursorPos(int)` | Read / write caret index |
| `insertAt(int index, string text)` | Insert string at character offset |
| `hasSelection()` | Check for active text selection |
| `getSelectionStart()` / `getSelectionEnd()` | Retrieve selection bounds |
| `selectAll()` | Select entire content |
| `undo()` / `redo()` | Perform undo / redo operation |
| `deleteSelection()` | Erase currently selected range |

Built‑in shortcuts when focused: arrow keys, Home / End, Shift+arrow for selection, Ctrl+A, Ctrl+C/X/V, Ctrl+Z/Y; Enter for line‑break in multiline; Tab inserts `tabSpaces` spaces.

```
input.update(canvas);
if (input.isFocused) {
    Debug.log("Current content: " + input.text);
}
```

## 5. `ui.Checkbox`

| Field | Type | Description |
| --- | --- | --- |
| `x, y` | `int` | Position |
| `size` | `int` | Checkbox side length (default 22) |
| `label` | `string` | Text label |
| `checked` | `bool` | Checked state |
| `theme` / `font` | `UITheme` / `Font` | Appearance |

```
ui.Checkbox cb = new ui.Checkbox(20, 20, "Agree to terms", false);
cb.update(canvas);                       // Toggles checked state and draws
if (cb.isChecked()) { /* ... */ }
cb.setChecked(true);                     // Programmatic state assignment
```

| Method | Description |
| --- | --- |
| `isChecked()` / `setChecked(bool)` | Read / write checked status |
| `setFont` / `setTheme` | Modify appearance |
| `update(Window)` | Process mouse input and draw; call once per frame |
| `draw(Window)` | Render only |

## 6. `ui.Select` (Dropdown Box)

| Field | Type | Description |
| --- | --- | --- |
| `x, y, w, h` | `int` | Position and dimensions |
| `options` | `List<string>` | Option text list |
| `selectedIndex` | `int` | Index of currently selected entry |
| `isOpen` | `bool` | Drop‑down expansion state |
| `theme` / `font` | `UITheme` / `Font` | Appearance |

```
ui.Select sel = new ui.Select(20, 20, 180, 40);
sel.addOption("Low");
sel.addOption("Medium");
sel.addOption("High");
sel.update(canvas);                      // Handle expansion / selection and draw
string cur = sel.getSelected();
```

| Method | Description |
| --- | --- |
| `addOption(string)` | Append new dropdown entry |
| `getSelected()` | Return text of active selection; empty string if no options |
| `setFont` / `setTheme` | Modify appearance |
| `update(Window)` | Process interaction and draw; call once per frame |
| `draw(Window)` | Render only |

## 7. `ui.Label` (Text Display)

| Field | Type | Description |
| --- | --- | --- |
| `x, y, w, h` | `int` | Bounding rectangle |
| `text` | `string` | Displayed text |
| `fontSize` | `int` | Font size |
| `color` | `Color` | Text color |
| `textAlign` | `int` | 0 = left‑align, 1 = center, 2 = right‑align |
| `maxLines` | `int` | Maximum wrapped line count |
| `visible` | `bool` | Visibility toggle |
| `theme` / `font` | `UITheme` / `Font` | Appearance |
| `accessibilityLabel` | `string` | Accessibility hint string |
| `id` | `string` | Custom identifier tag |

```
ui.Label title = new ui.Label(20, 20, 300, 32, "Settings");
title.textAlign = 1;          // Center alignment
title.draw(canvas);
```

| Method | Description |
| --- | --- |
| `setText(string)` | Replace displayed text |
| `setTextSize(int)` / `setFontSize(int)` | Adjust font size |
| `draw(Window)` | Render label |

## 8. `ui.ColorPicker`

| Field | Type | Description |
| --- | --- | --- |
| `x, y, w, h` | `int` | Position and dimensions |
| `onlyWindow` | `bool` | `true`: compact button that opens advanced picker popup; `false`: inline palette widget |
| `selectedColor` | `Color` | Current chosen color |
| `presetColors` | `List<Color>` | Preset swatch list |
| `cols` | `int` | Column count for preset swatches (default 8) |
| `cellSize` | `int` | Swatch tile pixel size |
| `padding` | `int` | Inner spacing |
| `theme` / `font` | `UITheme` / `Font` | Appearance |

```
ui.ColorPicker picker = new ui.ColorPicker(20, 20, 260, false);
picker.update(canvas);             // Process interaction and draw
window.Color c = picker.getColor();
// Compact‑mode: button opens separate advanced window
ui.ColorPicker compact = new ui.ColorPicker(20, 300, 260, true);
compact.update(canvas);
```

| Method | Description |
| --- | --- |
| `getColor()` | Return selected color value |
| `setTheme(UITheme)` | Assign component theme |
| `update(Window)` | Process interaction and draw; invoke per frame |
| `draw(Window)` | Render widget visuals only |

Hex / RGB input, highlighting and dragging are handled internally.

## 9. `ui.MessageBox` (In‑App Modal Message Box)

Static blocking popup; runs internal event‑loop and repaint logic. Returns text of clicked button; returns empty string if popup window closes.

```
string result = ui.MessageBox.info(
    canvas,
    "Hint",
    "File saved. Continue?",
    ["Continue", "Cancel"]
);
if (result == "Continue") { /* ... */ }
```

| Method |
| --- |
| `ui.MessageBox.info(canvas, title, msg, buttons, theme=null, posX=-1, posY=-1)` |
| `ui.MessageBox.error(...)` |
| `ui.MessageBox.warning(...)` |
| `ui.MessageBox.succeed(...)` |

Four entry points share identical modal implementation; naming only expresses semantic context. Supply custom `UITheme` to alter visuals.

- `buttons`: list of button caption strings; rendered vertically stacked.
- `theme`: uses default theme when `null` or omitted.
- `posX` / `posY`: auto‑centered when set to `-1`.
- Popup blocks main application loop; avoid recursive popup calls inside other‑UI `update` handlers.

## 10. `ui.SystemMessageBox` (OS‑Native Message Box)

Invokes operating‑system native blocking dialog (Windows `MessageBox`).

```
ui.SystemMessageBox.info(canvas, "Hint", "Operation completed", ["OK"]);
ui.SystemMessageBox.warning(canvas, "Warning", "Proceed?", ["Yes", "No"]);
ui.SystemMessageBox.error(canvas, "Error", "Load failed", ["OK"]);
```

| Member | Description |
| --- | --- |
| `TYPE_INFO` = `0x1` | Information icon constant |
| `TYPE_WARNING` = `0x2` | Warning icon constant |
| `TYPE_ERROR` = `0x10` | Error icon constant |
| `info/warning/error(canvas, title, msg, buttons)` | Native dialog; returns clicked‑button text |

## 11. `ui.ProgressBar`

| Field | Type | Description |
| --- | --- | --- |
| `x, y, w, h` | `int` | Position and dimensions |
| `value` | `float` | Progress value within range 0.0–1.0 |
| `showText` | `bool` | Toggle percentage‑text overlay |
| `vertical` | `bool` | Vertical‑orientation toggle |
| `theme` / `font` | `UITheme` / `Font` | Appearance |
| `borderRadius` | `int` | Corner radius |

```
ui.ProgressBar bar = new ui.ProgressBar(20, 20, val=0.5);
bar.draw(canvas);
ui.ProgressBar vbar = new ui.ProgressBar(20, 300, 20, 200, vertical=true);
vbar.setValue(0.75);
vbar.draw(canvas);
```

| Method | Description |
| --- | --- |
| `setValue(float)` | Assign progress value; internally clamped 0‑1 |
| `getValue()` | Read current progress |
| `setFont` / `setTheme` | Modify appearance |
| `draw(Window)` | Render progress bar; invoke per frame |

## 12. `ui.Slider`

| Field | Type | Description |
| --- | --- | --- |
| `x, y, w, h` | `int` | Position and dimensions |
| `minValue` / `maxValue` | `float` | Numeric range bounds |
| `value` | `float` | Current slider value |
| `vertical` | `bool` | Vertical‑orientation toggle |
| `theme` | `UITheme` | Component theme |

```
ui.Slider slider = new ui.Slider(20, 20, 300, max=100, val=30);
slider.update(canvas);       // Process mouse drag input
slider.draw(canvas);         // Render slider
float v = slider.getValue();
```

| Method | Description |
| --- | --- |
| `setValue(float)` | Assign value; clamped between min‑max |
| `getValue()` | Read current slider value |
| `setRange(float min, float max)` | Modify value bounds |
| `setTheme(UITheme)` | Assign theme |
| `update(Window)` | Process mouse dragging; invoke per frame |
| `draw(Window)` | Render slider visuals; invoke per frame |

> 
> Global `ui.ui_dragging` flag is set during slider drag to suppress concurrent drag responses on other widgets.

## 13. `ui.Switch`

| Field | Type | Description |
| --- | --- | --- |
| `x, y, w, h` | `int` | Position and dimensions |
| `checked` | `bool` | On‑off toggle state |
| `theme` | `UITheme` | Appearance theme |

```
ui.Switch sw = new ui.Switch(20, 20, 50, false);
sw.update(canvas);      // Process click / drag and animation
sw.draw(canvas);        // Render switch widget
if (sw.isChecked()) { /* ON state */ }
```

| Method | Description |
| --- | --- |
| `setChecked(bool)` / `isChecked()` | Write / read toggle state |
| `toggle()` | Flip current state |
| `setTheme` | Assign theme |
| `update(Window)` | Process interaction and animation; invoke per frame |
| `draw(Window)` | Render widget; invoke per frame |

## 14. List Controls: `ui.ListItem` and `ui.ListBox`

### 14.1 `ListItem`

| Field | Type | Description |
| --- | --- | --- |
| `text` | `string` | Item display text |
| `iconImage` | `Image?` | Icon image (nullable) |
| `iconSvg` | `SVG?` | Icon SVG (nullable) |
| `selected` | `bool` | Selection state |
| `selectable` | `bool` | Allow item to receive selection |

```
ui.ListItem item = new ui.ListItem("Item One", null, null, true);
item.selected = true;
```

### 14.2 `ListBox`

| Field | Type | Description |
| --- | --- | --- |
| `x, y, w, h` | `int` | Position and dimensions |
| `theme` / `font` | `UITheme` / `Font` | Appearance |
| `items` | `List<ListItem>` | Collection of list entries |
| `enableShiftSelect` | `bool` | Enable Shift‑multi‑selection |
| `enableAltSelect` | `bool` | Enable Alt‑toggle multi‑selection |

```
ui.ListBox list = new ui.ListBox(20, 20, 260, 320, true, true);
list.addItem("Apple");
list.addItem("Banana", bananaImage);
list.update(canvas);        // Process click / scroll input
list.draw(canvas);          // Render list widget
foreach (ui.ListItem item; item in list.getSelectedItems()) {
    Debug.log(item.text);
}
```

| Method | Description |
| --- | --- |
| `setMultiSelect(shift, alt)` | Configure multi‑selection behaviour |
| `addItem(text, img=null, svg=null, selectable=true)` | Append new list entry |
| `getSelectedItems()` | Return selected entries as `FinalList<ListItem>` |
| `getSelectedTexts()` | Return selected‑entry text as `FinalList<string>` |
| `update(Window)` | Process mouse, keyboard and scroll input; per‑frame call |
| `draw(Window)` | Render list widget; per‑frame call |

> 
> Vertical scrollbar appears automatically when content exceeds widget height; mouse‑wheel scroll supported.

## 15. General Notes

1. **Invocation frequency**: every `update` / `draw` should execute once per frame.
2. **Call ordering**: invoke `update` before `draw` within single frame (`Button` exception: no `update`, call `draw` directly).
3. **Input focus**: `isFocused` becomes true only after clicking input widget; ensure focus exists for keyboard input.
4. **Theme sharing**: one `UITheme` instance may be referenced by multiple components; modifying theme object mutates appearance of all referencing widgets.
5. **MessageBox blocks execution**: main loop pauses during popup; never invoke from `draw()` paths.
6. **Coordinate system**: all widgets use window‑pixel coordinates; perform layout recalculation manually on window resize.
7. **List‑item icons**: either `ListItem.iconImage` or `iconSvg` may be populated; `iconImage` takes priority if both assigned.