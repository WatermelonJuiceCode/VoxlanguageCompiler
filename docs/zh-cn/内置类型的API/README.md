# 内置类型的 API

本目录按类型记录 Vox 内置类型的可用 API、作用、典型场景和注意事项。这里的“API”包括实例方法、属性/下标、运算符和类型转换；普通函数（如 `string(x)`、`typeof(x)`）在相关类型页中说明。

| 类型 | 说明 |
|---|---|
| [int](int.md) / [int32](int32.md) | 32 位有符号整数 |
| [int8](int8.md) / [int16](int16.md) / [int64](int64.md) | 定宽有符号整数 |
| [uint8](uint8.md) / [uint16](uint16.md) / [uint32](uint32.md) / [uint64](uint64.md) | 定宽无符号整数 |
| [byte](byte.md) | 8 位无符号字节（映射到 `uint8_t`） |
| [float](float.md) / [double](double.md) | 浮点数 |
| [bool](bool.md) | 布尔值 |
| [char](char.md) | 单字节字符 |
| [string](string.md) | UTF-8 文本，方法最丰富的内置类型 |
| [List](List.md) | 可变泛型列表 |
| [FinalList](FinalList.md) | `List` 的收尾/只读意图版本 |
| [Dict](Dict.md) | 键值映射 |
| [FinalDict](FinalDict.md) | `Dict` 的收尾/只读意图版本 |
| [tuple](tuple.md) | 固定长度、可异构的元组 |
| [any](any.md) | 类型擦除盒子，可装任意值 |
| [VoxObject](VoxObject.md) | 内置值类型的标记基类 |
| [Reactive](Reactive.md) | 带变更通知的响应式值 |
| [Task](Task.md) | 异步任务句柄 |
| [Point](Point.md) | 带范围检查的指针/视图 |
| [void](void.md) | 无返回值类型（不是可存储的值） |

## 选择建议（速查）

- 存普通整数优先 `int`；需要大范围/跨平台位宽时用 `int64`、`uint64` 等定宽类型。
- 文本一律用 `string`；需要逐字节处理编码/哈希/协议时才用 `byteSize()`、`byteAt()`、`byteSubstr()`。
- 需要动态多类型混合容器用 `List<any>` / `Dict<string, any>`；类型固定的数据优先写 `List<T>` / `Dict<K,V>`，编译期检查更安全。
- 需要回调/映射用 `List.map` / `List.each` / `List.any` / `List.all`；回调建议使用显式函数类型变量。
- 需要可变键值查找优先 `Dict`；只是读取/传递固定数据结构可考虑 `FinalList` / `FinalDict`（注意当前实现仍能调用部分变更方法，不要把它当不可变保障）。
