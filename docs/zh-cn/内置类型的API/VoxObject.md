# VoxObject

内置值类型的标记基类（marker base）。**不是可实例化的普通容器，也不是 `any` 的别名**。

## API / 用法
- `x is VoxObject`：值是否为内置值类型（所有基础数值、bool、char、string、List/FinalList、Dict/FinalDict、tuple、T?、Reactive、Task、Point 等内置类型为真；普通用户类默认为假，显式继承 `VoxObject` 或有继承链的用户类为真）。
- `any.value is VoxObject` / `List<any>[i] is VoxObject`：检查盒子实际值的运行时类别。
- `switch (x) { case VoxObject: ... }`、`when VoxObject`：类型守卫/分支判断。
- `class MyType(VoxObject)`：显式声明用户类属于内置值标记体系；未显式继承的普通类不满足 `is VoxObject`。
- 没有实例方法、构造函数或字段 API；不要 `new VoxObject()`（它不是用来创建值的类）。

## 注意事项
- `VoxObject` 是类型层面标记，不是 `any` 的基类；`any` 本身不属于 VoxObject，盒内实际值是否为内置类型要看 `x.value` / `is VoxObject` 的运行时判断。
- `typeof(x)` 返回字符串（如 `"int"`），不能 `typeof(x) == VoxObject`；用 `x is VoxObject`。
- 内置类型的 `is VoxObject` 为 true 不代表可以当基类调用方法；它只提供统一类别标记，具体 API 仍看各类型页。
- 详见 [VoxObject 与 any.value](../2.5.0+ 更新/VoxObject%20与%20any.value.md)。
