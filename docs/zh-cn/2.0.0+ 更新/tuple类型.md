# `tuple` 类型

## `tuple` 是什么？

`tuple`（元组）是 Vox 中用于**将多个不同类型的数据打包在一起**的定长容器。

如果把 `List<T>` 比作“同类型、可变长”的数组，那么 `tuple` 就是**“不同类型、定长”的轻量级结构体**。你可以把它看作是一个匿名的、不需要提前声明 `class` 的临时数据结构。

在 Vox 中，`tuple` 类型映射到底层的 `std::tuple`。因为所有元素的类型和数量在**编译期**就已经完全确定，所以它比 `any` 甚至比 `List` 都要**轻量且高效**，没有任何堆分配（除非元素本身在堆上）。

## 如何使用 `tuple`？

在 Vox 里，创建一个 `tuple` 极其简单——只需要用逗号分隔并用圆括号括起来即可：

```vox
using Code;

// 直接将不同类型的数据打包
tuple<int, string, bool> playerInfo = (100, "Alice", true);

// 自动类型推导
tuple<double, string> position = (10.5, "Boss");
Debug.log(position); 
// 输出: [10.5, Boss] （为了美观，底层输出时用 [] 包裹了元组）
```

如果你只需要一个元素，记得**必须加逗号**：`(42, )`。否则 `(42)` 就只是一个普通的括号表达式。

tuple的语法有点特殊，你除了可以写`tuple<T>`这种泛型，你还可以用方括号`tuple[T]`，这样你就不用按Shift了

## `tuple` 的访问与操作

### 1. 下标访问（编译期常量）
你可以像数组一样通过下标访问 `tuple` 中的元素，**但下标必须是常量整数**（不能是变量）：

```vox
tuple[int, string, bool] t = (100, "Alice", true);

Debug.log(t[0]); // 100
Debug.log(t[1]); // Alice

// int idx = 1;
// Debug.log(t[idx]); // ✗ 编译报错，只能用常量字面量
```

> **为什么不能是变量？**  
> 因为底层生成的是 `std::get<0>(t)` 和 `std::get<1>(t)`，C++ 需要在编译期就确定你要访问哪个位置的元素，这样返回的类型才能确定（`t[0]` 是 `int&`，`t[1]` 是 `string&`）。

### 2. 长度获取 `.size()`
不需要写 `len(t)` 或者 `t.length`。直接调用 `.size()`，它的值在编译期就会被替换为一个常量：

```vox
Debug.log(t.size()); // 3
```

### 3. 打印与转字符串
`tuple` 完美支持 `Debug.log` 和字符串强转：

```vox
Debug.log((1, "hello", true)); 
// 输出: [1, hello, true]

string s = (string)(1, 2.5, "x");
Debug.log(s);
// 输出: [1, 2.5, x]
```

## `tuple` 与 `List` 的相互转换

因为 `tuple` 是定长的，但有时你就是想把它变成可以遍历、可以 `add` 的 `List`，Vox 提供了一个非常暴力的**强转机制**（前提是元组里的元素类型能兼容 `List` 的元素类型）：

```vox
tuple[int, int, int] t = (1, 2, 3);

// 强转为 List<int>
List<int> lst = (List<int>)t; 
Debug.log(lst); // [1, 2, 3]

// 甚至转为 List<any>
List<any> anyLst = (List<any>)t; 
```

这相当于在编译期展开了一次循环，把 `std::tuple` 里的元素一个一个 `add` 到了 `List` 中。

## 容易踩的坑

### ❌ 不能用 `foreach` 遍历
`tuple` 的元素类型可以完全不同，所以它**不支持 `foreach`**。`foreach (x in t)` 会报错，因为你没法给异构的元素统一指定一个类型（除非你把它强转为 `List<any>`）。

### ❌ 长度不可变
`tuple` 的长度在编译期就被写死在类型里（`tuple<int, string>` 的二进制布局和 `tuple<int, string, bool>` 完全不同）。你**不能**对元组执行 `.add()` 或 `.remove()`。

### ❌ 元素类型必须严格对应
```vox
tuple[int, string] t = ("hello", 100); // ✗ 编译报错！类型不匹配
```

## `tuple` 是如何实现的？

在底层，Vox 的 `tuple` 被 1:1 映射为 `std::tuple`：

```cpp
// Vox 里的: tuple<int, string> t = (1, "a");
// 生成为 C++:
std::tuple<int, vox::String> t = std::make_tuple(1, vox::String("a"));
```

- **下标访问 `t[0]`** 被生成为了 `std::get<0>(t)`。
- **长度 `.size()`** 被生成为了 `vox_tuple_size(t)`（底层返回 `sizeof...(Args)`）。
- **打印 `.toString()`** 会遍历元组里的每一个元素，用 `vox_str` 将它们逐个转为字符串，中间用 `, ` 拼接，最后套上一层 `[]` 以保持跟 `List` 的视觉统一。

### 它的优势与代价

- **优势**：完美契合高并发/序列化场景（如 `async` 返回多个值，或者从数据库读出一行多列数据）；它没有任何运行时的类型擦除和指针跳转，所有内存都是一块连续的栈内存，极快。
- **代价**：极度死板。任何对元素的位置、类型的修改，都必须重新声明类型；它不是动态数组，无法应对未知长度的数据。

## 总结：何时用 `tuple`，何时用 `List` / `any`？

| 场景 | 推荐类型 |
| :--- | :--- |
| 一组**同类型**的数据，数量不定 | `List<int>` / `List<string>` |
| 一组**不同类型**的数据，但数量固定且明确 | `tuple<int, string, bool>` |
| 临时从函数返回多个不同数据 | `return (1, "Success")` |
| 完全未知/动态的数据，需要各种强转和瞎搞 | `any` |

`tuple` 是 Vox 面向数据编程的一把“手术刀”，精确、轻量。只要你清楚自己手里有几个值、分别是什么类型，它就是最高效、最优雅的选择。