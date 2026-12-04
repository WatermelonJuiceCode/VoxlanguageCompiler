# `namespace` 命名空间

## `namespace` 是什么？

其实`namespace`从1.0.0开始就有了，只不过是个“被编译器忽略的废弃关键字”，但1.8.0！那“重光反照”了！

`namespace`（命名空间）是 Vox 中用于**组织和隔离代码**、**防止命名冲突**的容器。

当你的项目越来越大，或者引入了多个第三方库时，你很容易遇到“重名”问题——比如你自己写了一个 `class File`，标准库也有一个 `File`。把它们装在各自的 `namespace` 里，就像给它们加了不同的姓氏（比如 `my.File` 和 `io.File`），互不干扰。

---

## 如何使用 `namespace`？

在 Vox 中，定义命名空间非常直接，用 `namespace <名字> { ... }` 即可：

```vox
using Code;

namespace s22 {
    int x = 10;
    string func() { return "Hello World!"; }
    
    class A {
        public int v = -1;
    }
    
    // 命名空间可以嵌套
    namespace s2 {
        int x = 10000;
    }
    
    // 信号也可以放在命名空间里
    signal e(string text);
}
```

### 1. 访问命名空间成员
与某些语言（如 C++ 用 `::`）不同，**Vox 统一使用点号 `.` 来访问命名空间里的成员**：

```vox
// 访问变量
Debug.log(s22.x); // 10

// 调用函数
Debug.log(s22.func()); // Hello World!

// 实例化类
s22.A a22 = new s22.A();
Debug.log(a22.v); // -1

// 跨层级访问（多级命名空间）
Debug.log(s22.s2.x); // 10000
```

> **注意**：访问 `s22.A` 时，`A` 也是大写的（符合类名规则），所以你既可以 `s22.A a = new s22.A()`，也可以 `s22.A a = s22.A()`（不推荐，最好带 `new` 标明实例化）。

---

## 🌟 信号（Signal）在命名空间中的妙用

把信号放在命名空间里，可以完美解决“全局信号重名”的问题。这也是 Vox 标准库内部组织方式的一个缩影。

你可以订阅某个命名空间里的信号，甚至可以从外部触发它：

```vox
int pass = 0;

// 订阅：监听 s22 命名空间里的 e 信号
void func22(string text) : s22.e {
    pass++;
    Debug.log(text);
}

// 触发：像调用函数一样触发它
s22.e("Hello"); 
// 结果输出: Hello，并且 pass 会变成 1
```

---

## 命名空间里能放什么？

几乎所有顶层允许的声明都可以放进 `namespace`，包括：

| 声明类型 | 是否支持 | 示例 |
| :--- | :--- | :--- |
| 变量 | ✅ | `int x = 10;` |
| 函数 | ✅ | `string func() { ... }` |
| 类 / 结构体 | ✅ | `class A { ... }` |
| 接口 / 抽象类 | ✅ | `abstract class B { ... }` |
| 信号 | ✅ | `signal e(string text);` |
| 嵌套 namespace | ✅ | `namespace s2 { ... }` |
| 枚举 | ✅ | `enum Color { Red, Green }` |

---

## 底层是如何实现的？

在生成 C++ 代码时，Vox 的 `namespace` 会 **1:1 映射到 C++ 的 `namespace`**：

```cpp
// Vox 源码
namespace s22 {
    int x = 10;
    string func() { return "Hello World!"; }
    namespace s2 {
        int x = 10000;
    }
}

// 生成 C++ 代码（伪码）
namespace s22 {
    inline int x = 10; // 全局变量
    inline vox::String func() { return "Hello World!"; }
    
    namespace s2 {
        inline int x = 10000;
    }
}
// Vox 的 s22.s2.x 会在生成时变成 s22::s2::x
```

**跨命名空间访问的 C++ 转换**：
你在 Vox 里写的 `s22.s2.x`，在底层被替换成了 C++ 的 `s22::s2::x`，完美利用了 C++ 原生的符号解析机制。

**信号的特殊处理**：
命名空间内的 `signal e(string text);` 会生成 C++ 的 `inline vox::Signal<vox::String> e;`。订阅逻辑 `void func22(...) : s22.e` 则会生成在 `main` 函数（或静态初始化块）中的 `.connect(...)` 注册。

---

## ⚠️ 容易踩的坑

### 1. 保留字与系统命名空间
为了防止你的代码把编译器底层弄崩，Vox 禁止用户声明以下保留的命名空间名（会在编译期直接报错）：

* `vox` （Vox 运行时的核心，比如 `vox::Any`、`vox::String`）
* `std` （C++ 标准库，添加东西属于未定义行为）
* 以 `vox_mod_` 开头的名字（这是编译器内部用来区分 `using` 模块生成的命名空间）

```vox
namespace vox { } // ✗ 编译报错: 'vox' is a reserved name
namespace std { } // ✗ 编译报错
```

### 2. `namespace` 与 `using` 的区别
* **`namespace`** 是你**自己手写**用来装东西的盒子。外部访问必须加前缀（`s22.x`）。
* **`using`** 是 Vox 的**模块引入**机制（如 `using Code;`），它会自动把别人写好的模块（底层也是一个 `namespace`）里的内容“铺平”到当前作用域，不需要你写前缀就能直接用 `Debug.log`。

### 3. 不要在 namespace 里放顶层执行语句
`namespace` 内部**只能放声明**（变量、函数、类等），不能直接写执行语句：

```vox
namespace s22 {
    int x = 10;          // ✓ 声明并初始化变量（允许）
    
    Debug.log("init");   // ✗ 报错！不能放执行语句
    x = 20;              // ✗ 报错！不能放赋值语句
}
```

### 4. 跨模块的 namespace 引用
如果你写了两个不同的文件，都有 `namespace my_utils { }`，在 Vox 里它们是**互相独立**的。Vox 不支持像 C++ 那样“在不同文件里打开同一个 namespace 并往里塞东西”。
你可以通过 `using` 导入文件，但同一名称的 namespace 会在合并时产生命名冲突（因为编译器会分别给它们分配命名空间，或者直接报错）。组织跨文件代码，请善用 Vox 的模块系统（`using`）。