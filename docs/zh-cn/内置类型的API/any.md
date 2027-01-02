# any

类型擦除的动态值盒子：可以装内置值、用户类实例、容器、函数等。`any` 本身**不是** `VoxObject`；`any` 值是否为内置类型用 `x is VoxObject` 检查，实际类型名用 `typeof(x)` / `x.typeName()`。

## 核心 API
| API | 说明 |
|---|---|
| `x.value` | 读取盒中实际值（读 `x.value` 与读 `x` 等价）；可写：`x.value = ...` 替换盒内值，亦可用于 `is`/`switch` 类型判断 |
| `x.toString()` | 转文本（使用实际值的文本形式） |
| `x.typeName()` | 运行时类型名字符串，如 `"int"`、`"string"`、用户类名 |
| `x.isNull()` | 盒内是否为空/空引用 |
| `x.truthy()` | 按 Vox 真值规则判断实际值 |
| `x.read(name)` | 运行时读取公开字段/属性；不存在按实现报错 |
| `x.write(name, value)` | 运行时写公开字段/属性 |
| `x.call(name, args...)` | 运行时按名字调用方法/成员函数；参数数量可变 |
| `x.destroy()` | 释放/销毁盒子持有的对象（按实际对象生命周期规则） |

## 动态转发方法
`any` 还提供动态分发接口，按实际值执行对应操作：
- 字符串系列：`toUpper`、`toLower`、`trim`、`trimStart`、`trimEnd`、`startsWith`、`endsWith`、`contains`、`indexOf`、`lastIndexOf`、`replace`、`split`、`charCount`、`charAt`、`byteSize`、`byteAt`、`padLeft`、`padRight`、`repeat`、`reverse`、`codeAt`、`format`、`insert`、`erase`。
- 容器系列：`size`、`empty`、`contains`、`keys`、`values`、`at`、`get`、`add`、`join`。
- 数值系列：`add`、`sub`、`mul`、`div`、`mod`、`neg`（也支持运算符/复合运算的 Any 版本）。

调用前建议用 `x is 类型` 或 `typeof(x)` 判断；对错误实际类型调用动态方法会抛运行时异常。

## 转换与类型判断
- `(T)x` / `try_cast<T>(x)` 一类转换：转换失败会抛异常/返回空（具体按所用转换语法）。
- `x is int`、`x is string`、`x is SomeClass`、`x is VoxObject`；`switch` 中可与 `case 类型:` / `when 类型` 配合。
- `any` 可放入 `List<any>` / `Dict<string, any>` 等容器；`List<any>[i]` 读取后仍是 `any`，需要具体类型时再转换或 `switch` 分发。
- `any.value` 写入不会改变变量本身类型，而是替换盒中值；`typeof()` 返回字符串，不可与 `VoxObject` 比较。

## 场景与注意事项
- 只有在多类型混合/反射/动态调用场景才用 `any`；能确定类型时用具体类型或 `List<T>`，获得编译期检查。
- 读 `x.value`/`x` 后在具体运算前确认实际类型；`any` 内部的字符串/数值运算可能走动态分发，失败更晚（运行时）而非编译期。
- `any` 可为空盒；访问字段/方法前用 `isNull()`/`truthy()` 或类型判断保护。
- 详见 [any 类型](../一些语法/any类型.md) 与 [VoxObject 与 any.value](../2.5.0+ 更新/VoxObject%20与%20any.value.md)。
