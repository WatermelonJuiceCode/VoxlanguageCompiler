# ContextMenu and isHasAttr

2.2.0 adds `ui.ContextMenu` and the compile-time intrinsic `isHasAttr(obj, attrName)`.

## 1. isHasAttr

```vox
class User {
    public string name = "Vox";
    private int secret = 1;
    public bool save() { return true; }
}

User u = new User();

Debug.log(isHasAttr(u, "name"));    // true  — public field
Debug.log(isHasAttr(u, "save"));    // true  — public method
Debug.log(isHasAttr(u, "secret"));  // false — private field
Debug.log(isHasAttr(u, "missing")); // false
```

Rules:

- checks **public fields / public methods** only;
- returns `bool`;
- `attrName` must be a string literal;
- resolved at compile time, with no runtime reflection overhead;
- the object's static type must be inferable; an unknown type returns `false`.

`isHasAttr` does not inspect inherited members, and private / protected members are not considered present.

## 2. ContextMenu

```vox
using Code.window;
using Code.window.ui;

ui.ContextMenu menu = new ui.ContextMenu();
menu.setDirection(1);   // 1 = open right (default), -1 = left

menu.add("test", bool() => {
    Debug.log("test");
    return true;        // true accepts and closes; false keeps it open
});

int group1 = menu.addGroup("Group1");
int group2 = menu.addGroupTo(group1, "Group2");
menu.addTo(group2, "test", bool() => {
    return true;
});

// every frame
if (menu.handleRightClick(canvas)) { }
menu.update(canvas);
menu.draw(canvas);

if (menu.hasSelection()) {
    List<string> path = menu.takeSelected();
    // selecting Group1/Group2/test:
    // ["Group1", "Group2", "test"]
}
```

### Callback Must Be bool()

```vox
menu.add("wrong", () => {
    Debug.log("returns void");
});
```

Compile error:

```text
'ContextMenu.add' argument 2 ('action') must be 'bool()', not 'void()'
```

A callback returning `true` accepts the selection and closes the menu; `false` keeps it open.

### Nesting

```vox
int file = menu.addGroup("File");
int recent = menu.addGroupTo(file, "Recent");
menu.addTo(recent, "a.txt", bool() => { return true; });
```

The selected path is the full hierarchy:

```vox
["File", "Recent", "a.txt"]
```

A root-level item returns a one-element path:

```vox
["test"]
```

### Submenu Direction

```vox
menu.setDirection(1);   // submenus to the right
menu.setDirection(-1);  // submenus to the left
```

Rows with children show a `>` / `<` arrow.

### Animation

Opening and closing use a fade + small vertical slide, advanced by `update()`. After closing, `isOpen()` returns `false`.

## 3. Complete Example

```vox
using Code;
using Code.window;
using Code.window.ui;

window.Window canvas = new window.Window(800, 600, "Context Menu");

ui.ContextMenu menu = new ui.ContextMenu();
menu.add("Hello", bool() => {
    Debug.log("Hello");
    return true;
});

int edit = menu.addGroup("Edit");
menu.addTo(edit, "Copy", bool() => {
    Debug.log("Copy");
    return true;
});
menu.addTo(edit, "Paste", bool() => {
    Debug.log("Paste");
    return true;
});

int more = menu.addGroupTo(edit, "More");
menu.addTo(more, "Nested", bool() => {
    return true;
});

while (!canvas.shouldClose()) {
    menu.handleRightClick(canvas);
    menu.update(canvas);
    menu.draw(canvas);

    if (menu.hasSelection()) {
        Debug.log(menu.takeSelected());
    }

    canvas.update();
}

canvas.close();
```
