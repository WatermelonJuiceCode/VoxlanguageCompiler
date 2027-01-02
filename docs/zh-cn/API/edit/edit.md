# 输入校验（edit.v）

`Code.edit` 是一组给变量和参数用的「校验器」。它们不负责收集输入，而是在赋值或传参的那一刻检查值是否合法：越界、为 null、太长、太短、不在允许列表里，都会抛出一个带说明的 `ValueException`。最常见的写法是配合 Vox 的 `->` 约束表达式使用。

```vox
using Code;
using Code.edit;
```

---

## 1. 最小示例

```vox
using Code;
using Code.edit;

int score -> edit.Range[0, 100] = 60;
score = 80;                        // 通过
Debug.log(score);                  // 80

string name -> edit.NonNull & edit.MinSize[2] & edit.MaxSize[10] = "Vox";
Debug.log(name);                   // Vox
```

把 `score` 改成 `101`，或把 `name` 改成 `"V"`，都会在赋值处抛出 `ValueException`。

---

## 2. 约束表达式语法

```vox
T name -> 校验器[参数...] = 默认值;
```

- `校验器` 可以是 `edit.Range`、`edit.MaxSize` 等，也可以是自己写的类。
- `[...]` 里写的是**构造参数**，不需要重复写被校验的变量；编译器会自动把变量的当前值作为第一个参数传进去。
- 用 `&` 可以串联多个校验器，从左到右依次执行，任何一个不通过就抛异常。
- 可以用在局部变量、全局变量、字段和函数参数上。

```vox
void setLevel(int level -> edit.Range[1, 5]) {
    Debug.log(level);
}

string mode -> edit.Equal["r", "w"] & edit.Literal["r", "w"] = "r";
```

---

## 3. 内置校验器

| 类 | 构造参数 | 检查内容 | 失败时 |
|---|---|---|---|
| `Range` | `number, minNumber, maxNumber` | `minNumber <= number <= maxNumber` | 抛出 `ValueException` |
| `NonNull` | `text` | 不是 null | 抛出 `ValueException` |
| `MaxSize` | `text, maxNumber` | 字节长度 `<= maxNumber` | 抛出 `ValueException` |
| `MinSize` | `text, minNumber` | 字节长度 `>= minNumber` | 抛出 `ValueException` |
| `Equal` | `text, *string goalTexts` | 等于列表中的任意一个 | 抛出 `ValueException` |
| `Equal` | `num, *int64 goalNums` | 等于列表中的任意一个 | 抛出 `ValueException` |
| `Equal` | `num, *double goalNums` | 等于列表中的任意一个 | 抛出 `ValueException` |
| `Literal` | `text, *string IDETexts` | 永远通过（占位） | 不会失败 |
| `LiteralArguments` | `variable, *Dict<string, string> arguments` | 永远通过（占位） | 不会失败 |
| `IDE` | — | 所有校验器的基类 | — |

> 表中的 `first` 参数（`number` / `text` / `num`）就是被约束的变量本身，写约束表达式时**不要**手动传入。

### 3.1 `edit.Range`

```vox
int age -> edit.Range[0, 150] = 18;

age = 30;    // 通过
age = -1;    // ValueException
age = 999;   // ValueException
```

- 上下界都包含在允许范围内。
- 只接受一个数字，适合 `int` / `int64` 这类整数。
- 参数可以是负数，例如 `edit.Range[-10, 10]`。

### 3.2 `edit.NonNull`

```vox
string id -> edit.NonNull = "abc";
```

- 只拒绝 `null`，**空字符串 `""` 是允许的**。
- 想同时拒绝空串，可以组合 `edit.MinSize[1]`。

### 3.3 `edit.MaxSize` / `edit.MinSize`

```vox
string username -> edit.MinSize[3] & edit.MaxSize[16] = "vox";
```

- 长度来自 `string.size()`，即**字节数**。一个中文字符通常占 3 个字节，所以 `edit.MaxSize[10]` 大约只能放下 3 个汉字。
- 只有上界或下界时，可以单独使用。
- `MinSize` 的异常提示沿用了 `MaxSize` 的句式（“is greater than ...”），需要精确文案时请自己捕获并重新抛出。

### 3.4 `edit.Equal`

```vox
string mode -> edit.Equal["r", "w"] = "r";

// int / int64 都可以直接用于整数重载
void setLevel(int64 level -> edit.Equal[1, 2, 3]) {
    Debug.log(string(level));
}
setLevel(1);

// double 重载支持小数候选值
double ratio -> edit.Equal[0.5, 1.5, 2.5] = 0.5;
ratio = 1.5;
```

- 有 `string`、`int64`、`int`、`double` 重载；通常由变量的静态类型选择。
- `double` 的候选值支持小数（如 `0.5`、`1.5`）；`int` 与 `int64` 变量重新赋整数字面量也不会产生重载二义性。
- 允许列表为空时，任何值都不通过。
- 字符串比较是精确匹配，区分大小写，也不会自动 `trim()`。

### 3.5 `edit.Literal` / `edit.LiteralArguments`

```vox
string mode -> edit.Literal["r", "w"] & edit.Equal["r", "w"] = "r";
```

- `Literal` 本身**不做任何检查**，只用来在 schema 中标记「这个字段期望的字面量」，也就是给**IDE 看的**。
- 真正限制取值的是同一行的 `Equal`；两者常常一起出现。
- `LiteralArguments` 是带类型参数表的占位符，同样接受任何输入，同样是给**IDE 看的**。
- 不要用它们做安全校验；它们不会拦截任何值。

---

## 4. 自定义校验器

继承 `edit.IDE`，写一个满足「第一个参数是变量值，其余是方括号参数」的构造器即可：

```vox
using Code;
using Code.edit;

class Even(edit.IDE) {
    self _init_(int num) {
        if (num % 2 != 0) {
            raise ValueException("must be even");
        }
    }
}

int n -> Even = 4;   // 通过
n = 5;               // ValueException: must be even
```

- 校验失败时直接 `raise ValueException(...)`，异常会从赋值/调用处冒出来。
- 构造器里可以做任意检查，但要保持快速；它在每次赋值时都会执行。

---

## 5. 直接 new 出来用

这些类也可以当作一次性检查器手动构造：

```vox
edit.Range range = new edit.Range(5, 0, 10);      // 通过
edit.MaxSize limit = new edit.MaxSize("hi", 3);   // 通过
```

第一个参数是待检查的值，后面依次是约束参数。构造出来的对象本身没有后续用途，检查发生在构造阶段；不合法时会在 `new` 那一行抛 `ValueException`。

---

## 6. 说明与限制

- **运行时检查**：约束在赋值、传参、字段写入时执行，不是编译期常量折叠；性能敏感的热循环里不要放很长的 `Equal` 列表。
- **长度按字节算**：`MaxSize` / `MinSize` 统计 UTF-8 字节数，不是 Unicode 字符数。要按字符数限制，需要自己用其他方式统计。
- **`NonNull` 不拒绝空串**：它只检查 `null`；空串是否合法由业务决定。
- **异常类型是 `ValueException`**：需要友好提示时用 `try` / `catch` 捕获，再转换成自己的错误信息。
- **`Literal` 和 `LiteralArguments` 永远通过**：它们只是 schema 占位符以及给 IDE 看，不要误以为能限制输入。
- **校验器不修改变量**：它们只读取并检查，不会把值裁剪到范围内，也不会自动 `trim()`。
