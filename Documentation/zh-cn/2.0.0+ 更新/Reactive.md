# `Reactive` 响应式变量

## `Reactive` 是什么？
`Reactive` 是 Vox 中一个**颠覆传统开发体验**的杀手级特性。它类似于前端框架（Vue、React）里的“响应式状态”，或者 SwiftUI 的 `@State`。
在传统编程里，如果你想让一个变量的变化去更新 UI，你得在每次修改变量后，手动调用 `updateUI()`。而在 Vox 里，你只需要声明一个 `Reactive` 变量，**只要它一变，所有监听它的逻辑都会自动触发。**

## 如何使用 `Reactive`？

在 Vox 里，声明响应式变量极其优雅。你可以用 `@reactive` 注解，也可以直接显式声明 `Reactive<T>` 泛型：

```vox
using Code;

// 方式一：语法糖（推荐）
@reactive
int progress = 0;

// 方式二：原生的泛型
Reactive<string> status = "loading";

// 1. 注册监听器（当 progress 改变时触发）
progress.onChange((newValue) => {
    Debug.log($"进度改变了！当前值: {newValue}%");
    // 这里可以直接写更新 UI 的代码，完全不需要 setInterval 轮询！
});

// 2. 修改它，自动触发回调
progress = 50;  // 输出: 进度改变了！当前值: 50%
progress = 100; // 输出: 进度改变了！当前值: 100%
```

### 为什么它能像普通变量一样参与运算？
你可能会有疑问：`progress` 现在是个 `Reactive<int>` 对象了，那我还能做 `progress = progress + 10;` 或者 `if (progress > 50)` 吗？
**完全可以！**
Vox 和底层的 C++ 完美为你抹平了差异，你可以像使用普通 `int` 一样使用它：
```vox
int nextStep = progress + 10; // 自动隐式转换为普通 int 参与运算
```

---

## `Reactive` 是如何实现的？

你在 Vox 里敲下的几行代码，在 C++ 底层引发了一场**运算符重载与闭包分发的风暴**。它没有任何垃圾回收或虚拟机的开销，全靠极致的编译期魔法。

### 1. 核心结构：带着“监听队列”的变量
在 `vox_runtime.h` 里，`Reactive<T>` 是一个非常精悍的模板类：

```cpp
template <typename T>
class Reactive {
    T _value; // 真正的数据
    std::vector<std::function<void(const T&)>> _listeners; // 监听器队列

public:
    Reactive(T initial = T{}) : _value(initial) {}
    // ...
};
```
它比普通的 `T` 多了一个 `_listeners` 数组，用来存放所有关心它的人。

### 2. 拦截赋值：`operator=`
当你在 Vox 里写 `progress = 50;` 时，底层并不是简单地修改内存，而是调用了被重载的赋值运算符：

```cpp
    Reactive& operator=(const T& newValue) {
        if (_value != newValue) { // 只有值真的变了才通知
            _value = newValue;
            for (auto& listener : _listeners) {
                listener(_value); // 遍历执行所有回调
            }
        }
        return *this;
    }
```
这就是响应式的灵魂——**“数据劫持”**。

### 3. 完美伪装：`operator T()`
如果你写了 `int x = progress + 10;`，编译器怎么知道要把 `Reactive` 当作普通 `int` 来运算？
因为我们提供了一个隐式的类型转换：

```cpp
    operator T() const { return _value; }
```
有了这行代码，C++ 在任何需要 `int` 的地方，都会自动把 `Reactive<int>` 脱壳成普通的 `int`。

### 4. 函数注册与类型推导
当你写下 `progress.onChange((val) => {...})` 时，Vox 编译器在语法分析阶段，一旦发现 `.onChange`，就会自动顺着变量名去查类型。拿到 `progress` 是 `int` 后，自动把 `(val)` 推导为 `int`。
`onChange` 会返回一个监听器句柄，用于之后 `removeChange`：
```cpp
    template <typename F>
    int onChange(F&& cb) {
        std::function<void(const T&)> wrapper = [cb = std::forward<F>(cb)](const T& val) {
            if constexpr (std::is_invocable_v<F, Any>) {
                cb(Any(val)); // 如果 Vox 推断成了 any，自动装箱
            } else {
                cb(val);      // 如果 Vox 推断成了 int，直接传原类型
            }
        };
        int id = _nextListenerId++;
        _listeners.push_back({id, std::move(wrapper)});
        return id;
    }

    void removeChange(int id) { /* 按句柄移除 */ }
    void offChange(int id)    { removeChange(id); }
    void clearChange()        { _listeners.clear(); }
```
`onChange` 是**追加**监听器，不是覆盖；调用者和自己都可以注册，互不冲突。

### 5. 传参限制与 `ref` 强引用
如果你想把响应式变量传给别的函数，**必须使用 `ref` 关键字**（或者 `Reactive<T>` 形参会自动强转引用）。
```vox
void watchProgress(ref Reactive<int> p) {
    p.onChange((val) => Debug.log($"全局监听: {val}"));
}
```
也可以直接使用 `@reactive` 参数语法（`ref` 可省略）：
```vox
void watchProgress(@reactive int p) {
    p.onChange((val) => { Debug.log($"全局监听: {val}"); });
}

watchProgress(ref progress);
```
因为如果传值，C++ 会把整个对象拷贝一份。你原本的变量改变了，拷贝的副本根本不会知道，监听器也就失效了。Vox 底层的参数生成器 `vox_gen_param` 会强制给 `Reactive<T>` 加上 `&`，保证你永远传的是引用。

> `@reactive` 参数本质上是 `Reactive<T>&`；调用时需要写 `ref progress`，因为它是引用参数。
> 如果一个函数会被多次调用，建议只在初始化时注册一次监听器，或用返回的句柄在合适时机 `removeChange(id)`，避免重复监听。

---

## 为什么不用 `any` 而用 `Reactive`？

可能有人会问：“用 `any` 不是也能装下万物吗，然后写个循环一直判断不就行了？”
`any` 是运行时的**类型擦除**（重，需要堆分配）；而 `Reactive` 是编译期的**模板特化**（极轻，零堆分配）。它只会在值改变的那一瞬间执行绑定的逻辑，完美契合了**事件驱动**（**Event-Driven**）的思想。

如果你在写游戏或者图形界面，试试抛弃 `while(true) { draw(); }` 里的轮询，改用 `Reactive`：
```vox
@reactive
int playerHp = 100;

playerHp.onChange((hp) => {
    if (hp <= 0) Debug.log("Game Over!");
    uiProgressBar.setValue(hp);
});
```
这才是现代开发该有的样子！