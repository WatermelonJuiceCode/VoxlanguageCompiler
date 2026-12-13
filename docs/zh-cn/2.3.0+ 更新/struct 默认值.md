# struct 字段默认值（构造参数可省略）

从 2.3.0 起，`struct` 字段的默认值不仅用于字段初始化，也会成为**自动生成的构造函数参数的默认值**。
有默认值的字段在 `new` 时可以省略。

## 示例

```vox
struct Position {
    int x = 0;
    int y = 0;
}

struct Size {
    int width = 1;
    int height = 1;
}

struct Rect {
    Position position = new Position(0, 0);
    Size size = new Size(100, 100);
    bool visible = true;
}
```

```vox
Rect a = new Rect();                              // 全部用默认值
Rect b = new Rect(new Position(10, 20));          // 只覆盖 position
Rect c = new Rect(new Position(10, 20), new Size(5, 5));
```

## 规则

- 参数顺序仍然是字段声明顺序；
- 默认值只能是编译期可求值的表达式（如字面量、`new Position(...)`）；
- 参数一旦开始省略，后面的参数也必须省略（不能跳着传）；
- 没有默认值的字段仍然是必需参数。

## 注意

- `struct` 的默认值不会影响 `class`；`class` 请用 `_init_` 的默认参数；
- 默认值表达式在**调用点**求值（例如 `new Rect()` 会在调用处创建默认的 `Position`/`Size`）。
