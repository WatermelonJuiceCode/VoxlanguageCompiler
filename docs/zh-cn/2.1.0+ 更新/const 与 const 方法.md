# `const` 与 `const` 方法

> 对应 Vox 2.1.0。这个版本让 `const` 从“只检查直接赋值”升级为“检查常见的间接修改”，并正式支持 `const` 方法。

## 1. 为什么需要这次更新

旧版的 `const` 主要检查：

- `const` 变量不能重新赋值；
- `const` 变量不能直接 `x[0] = ...` / `obj.field = ...`；
- 但某些方法（例如容器的 `add`）仍然能修改内容；
- 自定义类的方法没有 `const` 概念，`const` 对象也无法表达“只读调用”。

这会让 `const` 看起来“几乎没用”。2.1.0 增加了两层保护：

1. **内置容器的写方法检查**；
2. **方法级 `const` 限定**：只读方法必须显式标记，`const` 对象只能调用这些方法。

---

## 2. 变量级 `const` 仍然保留

```vox
const int answer = 42;

answer = 0;        // ❌ cannot assign to const variable
```

```vox
const List<int> xs = [1, 2];

xs[0] = 9;         // ❌ cannot assign to const variable
xs.add(3);         // ❌ cannot call mutating method 'add' on a const value
```

`add` / `remove` / `clear` / `insert` / `append` / `push` / `sort` 等常见写方法都会被拦截。

---

## 3. 方法 `const` 的写法

在参数列表后面写 `const`：

```vox
class Box {
    public int x = 0;

    public int get() const {
        return self.x;
    }

    public void set(int v) {
        self.x = v;
    }
}
```

- `get()` 标记为 `const`：它承诺不修改 `self`；
- `set()` 没有标记：它是可写方法；
- 构造函数 `_init_`、析构函数 `_del_` **不能**声明为 `const`。

---

## 4. `const` 对象只能调用 `const` 方法

```vox
const Box b = new Box();

Debug.log(b.get());   // ✅ get 是 const 方法
b.set(2);             // ❌ cannot call non-const method 'set' on a const Box
```

错误信息会提示：

```text
cannot call non-const method 'set' on a const Box
— mark the method as 'const' if it does not modify self
```

对于内置容器，读方法（`size`、`indexOf`、`get` 等）放行，写方法拦截。

---

## 5. `const` 方法内部不能修改 `self`

```vox
class Box {
    public int x = 0;

    public void bad() const {
        self.x = 1;       // ❌ cannot assign to 'x' inside a const method
    }
}
```

也不能调用非 `const` 方法：

```vox
class Box {
    public void set(int v) { ... }

    public void bad() const {
        self.set(1);      // ❌ cannot call non-const method 'set' on a const Box
    }
}
```

`const` 方法可以：

- 读取 `self` 的字段；
- 调用其他 `const` 方法；
- 修改局部变量；
- 调用不依赖 `self` 的普通函数。

---

## 6. 和 C++ `const` 的关系

C++ 的 `const` 是**浅层 const**：`const std::vector` 不能 `push_back`，但不保证元素内部对象永远不被修改。Vox 的 `const` 也一样：

- 它保证的是“**这个绑定不能被重新赋值**”；
- `const` 方法提供“**这个方法承诺不修改 self**”的约定；
- 它不是运行时锁，也不是深度不可变对象。

所以：

```vox
const Box b = new Box();
```

不会让 `b` 指向的对象变成“物理只读内存”；它只是让 Vox 编译器拒绝不合规的写入和调用。

---

## 7. 已知边界

1. **不是深度 const**：自定义方法如果通过全局变量、外部资源或 `any` 修改状态，编译器无法完全追踪。
2. **需要显式标注**：自定义类的方法如果不写 `const`，`const` 对象就不能调用它；这是有意的，避免“看起来只读、实际会改”。
3. **`any` / 强制转换可以绕过**：编译期检查不是安全沙箱。
4. **继承方法**：子类/基类的 `const` 方法最好保持签名一致；如果遇到 `const` 对象调用基类方法被误拦，请反馈具体例子。

---

## 8. 迁移建议

- 所有不修改 `self` 的 getter / 查询方法，加上 `const`：
  ```vox
  public int size() const { return self.items.size(); }
  ```
- 会修改字段的方法保持非 `const`：
  ```vox
  public void clear() { self.items.clear(); }
  ```
- 导出只读对象时，优先返回 `const` 引用或 `FinalList` / `FinalDict`，不要直接暴露可写 `List` / `Dict`。
- 不要把 `const` 当作安全边界；它只是编译期的约定和错误预防。

---

## 9. 验证

```vox
class Box {
    public int x = 0;
    public int get() const { return self.x; }
    public void set(int v) { self.x = v; }
}

const Box b = new Box();
Debug.log(b.get());   // ✅
b.set(1);             // ❌ Vox 编译期错误
```