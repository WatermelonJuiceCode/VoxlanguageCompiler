# ContextMenu 与 isHasAttr

2.2.0 新增 `ui.ContextMenu` 右键菜单，以及编译期内置函数 `isHasAttr(obj, attrName)`。

## 1. isHasAttr

```vox
class User {
    public string name = "Vox";
    private int secret = 1;
    public bool save() { return true; }
}

User u = new User();

Debug.log(isHasAttr(u, "name"));    // true  — public 字段
Debug.log(isHasAttr(u, "save"));    // true  — public 方法
Debug.log(isHasAttr(u, "secret"));  // false — private 字段
Debug.log(isHasAttr(u, "missing")); // false
```

规则：

- 只判断 **public 字段 / public 方法**；
- 返回 `bool`；
- `attrName` 必须是字符串字面量；
- 在编译期解析，没有运行时反射开销；
- 对象的静态类型必须可推断；类型未知时返回 `false`。

`isHasAttr` 不检查继承来的成员，也不把 private / protected 成员算作存在。

## 2. ContextMenu

```vox
using Code.window;
using Code.window.ui;

ui.ContextMenu menu = new ui.ContextMenu();
menu.setDirection(1);   // 1 = 向右弹出（默认），-1 = 向左

menu.add("测试", bool() => {
    Debug.log("test");
    return true;        // true 接受并关闭，false 保持打开
});

int group1 = menu.addGroup("Group1");
int group2 = menu.addGroupTo(group1, "Group2");
menu.addTo(group2, "测试", bool() => {
    return true;
});

// 每帧
if (menu.handleRightClick(canvas)) { }
menu.update(canvas);
menu.draw(canvas);

if (menu.hasSelection()) {
    List<string> path = menu.takeSelected();
    // 选择 Group1/Group2/测试 时:
    // ["Group1", "Group2", "测试"]
}
```

### 回调必须是 bool()

```vox
menu.add("错误", () => {
    Debug.log("这返回 void");
});
```

编译期报错：

```text
'ContextMenu.add' argument 2 ('action') must be 'bool()', not 'void()'
```

回调返回 `true` 表示接受选择并关闭菜单；返回 `false` 表示保持菜单打开。

### 嵌套

```vox
int file = menu.addGroup("File");
int recent = menu.addGroupTo(file, "Recent");
menu.addTo(recent, "a.txt", bool() => { return true; });
```

选择路径是完整层级：

```vox
["File", "Recent", "a.txt"]
```

直接选择根级项时路径只有一项：

```vox
["测试"]
```

### 子菜单方向

```vox
menu.setDirection(1);   // 子菜单向右
menu.setDirection(-1);  // 子菜单向左
```

菜单项右侧/左侧会显示 `>` / `<` 箭头。

### 动画

菜单打开和关闭都有淡入淡出 + 轻微上移动画，由 `update()` 推进。关闭后 `isOpen()` 返回 `false`。

## 3. 完整示例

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
