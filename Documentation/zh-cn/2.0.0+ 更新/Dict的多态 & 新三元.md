# `Dict` 多态与面向现代的三元表达式

## 一、`Dict` 也有多态了！

### 它是怎么“装下万物”的？
在面向对象编程中，我们常常需要把一个父类的容器，用来装各种不同的子类。在 Vox 中，`List` 早已支持了多态，现在 **`Dict` 也完全支持多态了！**  
这意味着你可以轻松实现类似“装备背包”、“角色管理器”等数据结构，而不用担心底层的“对象切片”灾难。

### 如何使用？

```vox
using Code;

class Animal {
    public string name = "";
    public void speak() { Debug.log(name + " makes a sound"); }
}

class Dog (Animal) {
    public void _init_(string n) { self.name = n; }
    public void speak() { Debug.log(name + " barks: Woof!"); }
}

class Cat (Animal) {
    public void _init_(string n) { self.name = n; }
    public void speak() { Debug.log(name + " meows: Meow!"); }
}

// 用 Dict 多态装下不同的子类
Dict<string, Animal> pets = {
    "dog": new Dog("Buddy"),
    "cat": new Cat("Whiskers")
};

// 直接调用（自动多态派发）
pets["dog"].speak(); // 输出: Buddy barks: Woof!
pets["cat"].speak(); // 输出: Whiskers meows: Meow!
```

在没有多态支持时，如果你写 `Dict<string, Animal>` 然后用它直接初始化，C++ 会发生**对象切片（Object Slicing）**，导致 `Dog` 特有的数据丢失，甚至直接编译失败。

---

### 底层是怎么做到的？

在 Vox 的 C++ 底层，`Dict<K, V>` 和 `List<T>` 一样，遇到有子类的基类（如 `Animal`）时，会自动将其映射为 **`std::shared_ptr<Animal>`**。

结合 `vox_runtime.h` 里的特化模板：
```cpp
// 在 Dict 类里
template <typename U>
auto add(const K& k, U&& v) -> std::enable_if_t<
    !std::is_same_v<std::decay_t<U>, V> &&
    std::is_base_of_v<typename vox_element_type<V>::type, std::decay_t<U>>
>
{
    _data[k] = std::make_shared<std::decay_t<U>>(std::forward<U>(v));
}
```
当你往 `Dict<string, Animal>` 里塞 `new Dog(...)` 时，Vox 编译器会聪明地生成 `std::make_shared<Dog>(...)`，这在 C++ 中会**自动向上转型**为 `std::shared_ptr<Animal>`。哪怕你塞入的是字面量 `{"dog": new Dog()}`，底层也会通过 Lambda 循环调用特化后的 `add` 方法，完美避开一切类型推导的坑。

---

## 二、面向现代的三元表达式

### 更符合人类直觉的写法

传统 C 系语言的三元表达式是 `条件 ? 结果1 : 结果2`。为了打出 `?`，你的小指还要跨过大半个键盘去按 `Shift`，而且阅读顺序是“先看判断条件，再看结果”。

在现代语言（如 Python）中，更推崇 `结果1 if 条件 else 结果2` 的写法。这种写法不仅打字更快（全是字母键），而且**符合人类脑内“先看想要什么，再决定给什么”的思维流**。

**Vox 完全支持了这种面向现代的三元表达式，并且保留了你原本的老习惯！**

### 两种写法的对比

```vox
int score = 85;

// 1. 面向现代的 Python 风格 (推荐)
string result = "Pass" if score >= 60 else "Fail";

// 2. 传统的 C 风格 (完美兼容)
string result2 = score >= 60 ? "Pass" : "Fail";
```
在 Vox 里，这两句生成的 C++ 底层代码是**完全一致**的。

---

### 嵌套与优先级

因为采用了递归下降的解析器，Vox 的三元表达式支持非常优雅的无括号嵌套。它天然是**右结合**的，和 Python 行为一致：

```vox
// 判断成绩等级
string grade = "A" if score >= 90 
               else "B" if score >= 80 
               else "C" if score >= 70 
               else "D";
```
即便你不加任何括号，它也会被解析为：
`"A" if score >= 90 else ("B" if score >= 80 else ...)`，逻辑清晰，阅读起来就像散文一样顺滑。

如果你想要增强可读性，配合括号嵌套也是完全允许的：
```vox
int x = (a if b else c) if d else e;
```

---

### 底层是怎么做到的？

为了实现这个魔法，Vox 编译器在 `Parser.h` 里做了一套极为巧妙的**语法降级**。

在 `parseExpression` 的末尾，解析器会先解析出前半部分（`结果1`），然后检查后面跟的是不是 `if` 关键字：
```cpp
// 核心逻辑
if (check(TokenType::KwIf)) {
    advance(); // 吃掉 if
    AstNodePtr condition = parseExpression(); // 解析条件
    eat(TokenType::KwElse); // 吃掉 else
    AstNodePtr elseExpr = parseExpression();  // 解析结果2
    
    // 核心：直接把 Python 语法塞进传统的 TernaryNode(条件, 结果1, 结果2) 里！
    return std::make_shared<TernaryNode>(condition, cond, elseExpr);
}
```

这意味着，不管用户用哪种写法，底层生成的 AST（抽象语法树）都是同一个 `TernaryNode`。到了 C++ 代码生成阶段，Vox 会自动处理字符串类型的二义性（比如把 `int` 和 `string` 混用的情况安全地包成 `vox::String`），最终在 C++ 端转换成干净利落的 `(cond ? a : b)`。

---

### 总结

从 `any` 的万能包装，到 `List`、`Dict` 的多态智能指针，再到现在完美的协程与语法糖。Vox 的设计哲学始终是：**“把极简留给开发者，把硬核留给编译器。”**

在这些极其现代的语法背后，是 C++20 强大的模板与运行时支撑，让你写出来的代码有着 Python 般的丝滑优雅，跑起来却有着 C++ 的原生性能！