# Struct Field Defaults (Optional Constructor Arguments)

Since 2.3.0, a `struct` field's default value is also used as the default for the
auto-generated constructor parameter. Fields with defaults can be omitted in `new`.

## Example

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
Rect a = new Rect();                              // all defaults
Rect b = new Rect(new Position(10, 20));          // override position only
Rect c = new Rect(new Position(10, 20), new Size(5, 5));
```

## Rules

- Arguments still follow field declaration order;
- Defaults must be compile-time evaluable expressions (literals, `new Position(...)`, ...);
- Once an argument is omitted, all following arguments must be omitted too;
- Fields without defaults remain required.

## Notes

- Struct defaults do not affect `class`; use `_init_` default parameters for classes;
- Default expressions are evaluated at the **call site** (e.g. `new Rect()` creates the
  default `Position` / `Size` there).
