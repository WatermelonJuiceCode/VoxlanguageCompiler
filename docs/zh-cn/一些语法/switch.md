# `switch` 语句 —— 智能匹配与类型派发

## `switch` 是什么？

`switch` 是 Vox 中用于**多分支选择**的语法，但它不像传统 C/C++ 那样“只能比整数、必须写 `break`”。Vox 的 `switch` 融合了 **模式匹配**、**类型检测** 和 **条件守卫**，它在底层是一套**极其高效的条件派发树**。

## 如何使用？

最基础的 `switch` 长得和 C 系语言一样：

```vox
using Code;

int score = 85;

switch (score) {
    case 100: Debug.log("满分！");
    case 90:  Debug.log("优秀");
    case 60:  Debug.log("及格");
    default:  Debug.log("其他");
}
```

但 Vox 的 `switch` 真正的威力在于 **`when` 守卫子句**。它让一个 `switch` 同时承载了“等值判断”和“条件判断”两种能力。

---

## 三大核心特性

### 特性 1：`when` 条件守卫

每个 `case` 后面都可以加一个 `when ...` 子句。只有当 **`switch` 的值匹配 `case`，且 `when` 条件为真** 时，才会执行这个分支。

```vox
any today = "Wednesday";
int xiaoMingAge = 18;

switch (today) {
    case "Monday" when xiaoMingAge == 12: 
        Debug.log("Yes");                      
        // 只有 today == "Monday" 且 xiaoMingAge == 12 才执行
}
```

### 特性 2：`when` 类型判断

这是 Vox `switch` 的杀手级特性。`when` 后面如果跟的是**类型名**（`int`、`string`、`SomeClass` 等），它会自动变成 `is` 类型检测。特别适合处理 `any` 变量。

```vox
any userInput = 42;

switch (userInput) {
    case userInput when int: 
        Debug.log("用户输入的是整数");       // 只有当 userInput 的值类型是 int 时才执行
    case userInput when string:
        Debug.log("用户输入的是字符串");
    case userInput when List<int>:
        Debug.log("用户输入是整数列表");
}
```

`when` 也可以判断 `VoxObject`（判断值是否为内置基础类型），并支持直接写 `case 类型:` 的简写（等价于用类型对 `switch` 的值做 `is` 检测，不再先做 `==` 比较）：

```vox
any value = 42;

switch (value.value) {
    case VoxObject:
        Debug.log("built-in value");
    case value.value when int:
        Debug.log("int");
}
```

### 特性 3：`when` 组合条件

`when` 后面支持用 `&&` / `||` 组合**类型判断**和**普通表达式**：

```vox
switch (today) {
    case "Wednesday" when string && xiaoMingAge == 18:
        Debug.log("Let's go!");  
        // today == "Wednesday" && today 是字符串 && xiaoMingAge == 18
}
```

---

## 完整示例：三种能力一起上

```vox
using Code;

void classify(any value, int age) {
    switch (value) {
        case 0: 
            Debug.log("零值");
        case 1 when age < 18: 
            Debug.log("1，而且是未成年人");
        case 1 when age >= 18: 
            Debug.log("1，但已成年");
        case value when int && age >= 18: 
            Debug.log("其他整数，成年人");
        case value when string && age < 18: 
            Debug.log("未成年人输入的字符串");
        case value when List<int>: 
            Debug.log("整数列表");
        default when age == 0:
            Debug.log("年龄为 0");
        default:
            Debug.log("其他所有情况");
    }
}
```

## `default when ...`：兜底中的兜底

`default` 也可以带 `when` 守卫。它会在**所有 `case` 都不匹配**时，进一步检查 `when` 条件：

```vox
switch (score) {
    case 100: Debug.log("满分");
    case 90:  Debug.log("优秀");
    default when score >= 60: Debug.log("及格");    // 非 100/90，但 >= 60
    default: Debug.log("不及格");                    // 以上都不满足
}
```

---

## 不需要 `break`

传统的 C 系 `switch` 有一个让人抓狂的特性：**case 穿透（fallthrough）**，你必须手动在每块末尾写 `break;`，否则会一路滑下去执行下一个 case。

**Vox 的 `switch` 没有 `break` 这个概念。** 每个 `case` 之间是完全独立的，一旦命中就执行完该块、直接跳出。这从根上消除了“忘记写 break 导致逻辑错乱”的经典 bug。

---

## 底层是如何实现的？

虽然 Vox 的 `switch` 看起来功能极其强大，但底层并没有生成 `switch-case`（因为 C++ 的 `switch` 不支持字符串和类型判断）。Vox 编译器把它**降级成了一串 if/else if**。

### 1. 生成的结构

`Parser::parseSwitch` 生成 `SwitchNode`，每个分支是 `SwitchCase { value, whenCond, body }`。

`SwitchNode::toC()` 生成大致是这样的结构：

```cpp
{
    auto _vox_switch_val = <expr>;
    if (vox_truthy(_vox_switch_val == <case1.value>) && vox_truthy(<case1.whenCond>)) {
        <case1.body>
    }
    else if (vox_truthy(_vox_switch_val == <case2.value>) && vox_truthy(<case2.whenCond>)) {
        <case2.body>
    }
    // ...
    else if (vox_truthy(<defaultCase.whenCond>)) {
        <default.body>
    }
    else {
        <default.body>
    }
}
```

### 2. `when int` 是怎么变成 `is` 检查的？

当 `when` 后面跟着一个类型名时，`Parser` 会把它识别为 `IsNode`：

```cpp
if (isType) {
    std::string typeName = parseTypeName();
    whenCond = std::make_shared<IsNode>(expr, typeName, current().line);
    // ...
}
```

而 `IsNode::toC()` 底层会生成 `vox::vox_is_type(expr, "int")`，也就是走 `Any` 的运行时类型擦除机制。

### 3. 为什么不用真正的 `switch`？

因为 Vox 的 `switch` 需要支持：

- 字符串比较（C++ `switch` 不支持）
- 类型检测（`is int` / `is SomeClass`）
- 复杂的 `when` 守卫表达式

这些用 C++ 原生 `switch` 一个都做不了，所以生成 `if/else if` 链是唯一正确的选择。代价是**跳转表优化**用不上（C++ 编译器在密集整数 `case` 下会做跳转表优化），但对于绝大多数场景，`if/else if` 链的性能已经绰绰有余。

---

## 什么时候该用 `switch`？

| 场景 | 推荐 |
|---|---|
| **`any` 变量的类型派发** | ⭐⭐⭐ `switch` + `when Type` 是绝配 |
| **等值判断（数字 / 字符串）** | ⭐⭐⭐ 比 `if (x == a) else if (x == b)` 更好看 |
| **多条件组合判断** | ⭐⭐ `when` 可以串 `&&` / `||` |
| **密集整数（状态机、协议解析）** | ⭐⭐ 可以考虑用 `if/else if` 手写，或借助查表 |
| **需要穿透（fallthrough）** | ❌ Vox 不支持穿透，需要显式写多个 `case` 共享逻辑 |

### 典型场景 1：类型派发

```vox
void render(any obj) {
    switch (obj) {
        case obj when Button: 
            (Button)obj.draw();
        case obj when Label:
            (Label)obj.draw();
        case obj when Image:
            (Image)obj.draw();
        default:
            Debug.log("未知 UI 组件");
    }
}
```

### 典型场景 2：HTTP 状态码

```vox
switch (statusCode) {
    case 200 when jsonBody != null:
        parseJson(jsonBody);
    case 200:
        Debug.log("成功但无内容");
    case 404:
        Debug.log("页面不存在");
    case statusCode when statusCode >= 500:
        Debug.log("服务器错误: " + string(statusCode));
    default:
        Debug.log("未知状态码: " + string(statusCode));
}
```

### 典型场景 3：状态机

```vox
@reactive string state = "idle";

switch (state) {
    case "idle" when hasInput:
        state = "running";
    case "running" when isFinished:
        state = "done";
    case "done":
        state = "idle";
}
```

---

## 底层降级后你可能忽略的坑

因为底层是 `if/else if` 链，所以有几条规则需要牢记：

### 坑 1：`case` 后面的 `value` 可以是任意表达式

```vox
int base = 100;
switch (score) {
    case base + 10: Debug.log("110");
    case base - 10: Debug.log("90");
}
```

这在传统 `switch` 里是错的（`case` 必须是编译期常量），但 Vox 完全没问题——它就是一个普通的 `==` 比较。

### 坑 2：`when` 里的 `expr` 是 `switch (expr)` 的原值

```vox
switch (today) {
    case "Monday" when today == "Monday":  
    // ↑ 这里的 today 不是重新求值，是引用 switch 表达式本身的值
}
```

所以 `when` 里可以放心使用 `expr` 的类型判断（`when int` 等价于 `when is int`），也可以引用外部变量。

### 坑 3：`default` 不一定是最后的兜底

因为 `default` 也可以带 `when`，所以**`default` 之后理论上还能跟 `case`**：

```vox
switch (x) {
    case 1:        Debug.log("1");
    default when x > 100: Debug.log("大于 100");
    case 2:        Debug.log("2");    // 这里的 case 2 依然有效！
}
```

底层生成时，`case 2` 会插在 `default` 的 `if` 之后、`else` 之前，逻辑完全正确。但**强烈不建议这么写**，读代码的人会头大。

### 坑 4：和 `any` 配合时性能会轻微下降

`when int` 底层是 `vox::vox_is_type(expr, "int")`，涉及 `Any` 的类型擦除比较（`typeid` 比对）。这比原生 `if (x == 5)` 要贵一些，但通常在可接受范围内。

---

## 总结

Vox 的 `switch` 是个**轻量级模式匹配器**：

- **`case value`** → 等值比较
- **`case value when expr`** → 等值 + 守卫
- **`case value when Type`** → 等值 + 类型检测
- **`case value when Type && expr`** → 等值 + 类型 + 守卫组合
- **`default when expr`** → 兜底条件
- **`default`** → 终极兜底

它不像 Rust 那样有解构（`Some(x)` / 元组展开），也不像 Python 3.10 那样有完整的模式匹配。但对于 `any` 的类型派发、常见状态机、多条件选择，它已经足够优雅、足够强大。

而且这一切都不需要写 `break`——**忘记写 break 是一场噩梦，而 Vox 里永远不会有这个噩梦**。
