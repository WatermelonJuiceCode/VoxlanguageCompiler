# `weak` 弱引用 —— 斩断内存泄漏的利刃

## 引言：为什么我们需要 `weak`？

在传统的 C++ 开发中，内存泄漏（Memory Leak）是每个程序员的噩梦。Vox 虽然没有庞大的 GC（垃圾回收）（详情请看：[为什么不使用GC](<../一些问题/为什么不使用GC.md>)），但底层依靠 C++ 极其优秀的**引用计数（`std::shared_ptr`）**，实现了“对象不再被使用就立刻回收”的完美闭环。

但是，引用计数有一个极其致命的死穴：**循环引用（Circular Reference）**。

如果对象 A 强引用了对象 B，对象 B 又强引用了对象 A，它们的引用计数永远都是 1。哪怕主程序早就把 A 和 B 抛弃了，内存也永远无法被释放。

**`weak` 关键字，就是 Vox 用来斩断这层死锁的终极利刃！**

---

## 不使用 `weak` 会怎么样？（灾难现场）

让我们假设你在用 Vox 写一个父子节点的场景：

```vox
using Code;

class Child {
    public string name = "Child";
    public Parent parent = null; // ★ 强引用父节点
}

class Parent {
    public string name = "Parent";
    public Child child = null;   // ★ 强引用子节点
}


Parent p = new Parent();
Child c = new Child();

// 互相引用
p.child = c;
c.parent = p;

// 此时，即使你把主变量清空：
p = null;
c = null;

// ❌ 灾难发生：Parent 和 Child 的引用计数依然互锁为 1，内存彻底泄漏！
// 它们永远无法触发析构，永远留在内存里。
```

---

## 如何使用 `weak`？

在 Vox 中，使用 `weak` 简单到令人发指。你只需要在声明类字段或变量时，在前面加上 `weak` 关键字，底层就会自动将其变成<b>“不增加引用计数的观察者”</b>。

```vox
class Child {
    public string name = "Child";
    // ★ 核心：使用 weak 声明父节点
    public weak Parent parent = null; 
}
```

**完整测试用例：**
```vox
using Code;

class Node {
    public string name = "Node";
}

class Container {
    public weak Node child = null; // ★ 弱引用
}


Container c = new Container();
Node n = new Node();

c.child = n; 

if (c.child != null) {
    Debug.log("存在: ", c.child.name); 
}

n = null; // 销毁唯一的强引用

// ✅ 成功输出：因为 child 只是弱引用，n 被销毁后，child 自动感知到了！
if (c.child == null) {
    Debug.log("对象已被安全销毁，没有野指针！");
}
```

---

## 什么时候使用 `weak`？

记住一条黄金法则：**“如果 A 拥有 B，A 用强引用；如果 B 只是记住 A，B 用弱引用。”**

1. **父子双向绑定**：父节点强引用子节点（因为父要管子），子节点弱引用父节点（子不应该决定父的生死）。
2. **循环链表 / 双向链表**：`next` 用强引用，`prev` 用弱引用。
3. **观察者模式 / 监听器**：被观察者持有观察者的引用时，通常应该用弱引用，防止被观察者死赖着内存不放。

---

## 底层是如何实现的？（硬核魔法）

在 Vox 语法极简的背后，是底层 C++20 极其硬核的**自动解包**与**内存重载**。

### 1. 自动替换为 `std::weak_ptr`
当 Vox 编译器看到 `weak Node child` 时，`mapTypeToC` 会自动把它翻译为底层的 `std::weak_ptr<Node>`。

同时，为了防止把栈对象塞进智能指针报错，Vox 会自动把这个 `Node` 类注册进“有子类”的集合，强制让 `Node` 的生命周期交给 `std::shared_ptr` 管理。

### 2. 自动加锁（免去 C++ 的繁琐）
在 C++ 中，`std::weak_ptr` 不能直接用 `->` 访问成员，必须先调 `.lock()`。
为了不让 Vox 用户忍受这种繁琐，我们在编译器层面做了劫持：

当你在 Vox 里写下：
```vox
c.child.name
```
Vox 编译器会自动生成底层的 C++ 代码：
```cpp
c.child.lock().get()->name
```
`lock()` 会安全地将弱引用提升为强引用，如果对象早就死了，`lock()` 返回空，`.get()` 返回 `nullptr`，直接安全拦截，彻底杜绝野指针。

### 3. 智能判空
为了配合 `weak` 的判空，Vox 在底层的 `vox_truthy` 和 `vox_is_null` 里专门为 `std::weak_ptr` 做了特化：

```cpp
// 如果是 weak_ptr，检查它是否过期（对象是否被销毁）
if constexpr (VoxIsWeakPtr<U>::value) {
    return v.expired();
}
```

当你在 Vox 里写下 `if (c.child != null)` 时，底层实际执行的是 `!c.child.expired()`，极其精准且安全。

---

## 总结

在加入了 `weak` 之后，Vox 语言的内存管理模型已经彻底闭环：
- **没有 GC 的卡顿**。
- **没有堆内存的泄漏**。
- **没有 C++ 的野指针和繁琐语法**。

仅仅通过多加一个单词，你就掌控了媲美 Rust 和 Swift 的高级内存安全！Vox 的设计哲学也再一次得到了完美印证：**把极简留给开发者，把硬核留给编译器。**