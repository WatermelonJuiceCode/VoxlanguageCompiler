# 类继承、多继承与 `self`、`super`

本文按 Vox 2.5.0 编译器当前的实际行为说明。Vox 现在支持**多个用户类基类**，也支持类与 `interface` 混用。

## 1. 基本继承与多继承

```vox
using Code;

class Father {
    public void say() { Debug.log("I am father"); }
}

class Mother {
    public void say() { Debug.log("I am mother"); }
}

class Son(Father, Mother) {
    public void fatherSay() {
        super(Father).say();
        super(Mother).say();
    }
}

Son s = new Son();
s.fatherSay(); // I am father / I am mother
```

- `class Child(Base)`：单继承。
- `class Child(Father, Mother)`：多继承，基类按括号中顺序书写，逗号分隔。
- 原来的 `interface` 用法仍然保留，接口方法不能写实现。
- 用户类的所有直接基类都会参与类型兼容，例如 `Father f = new Son();` 和 `Mother m = new Son();` 都可以。
- 一个类不能重复继承同一个直接基类。

## 2. `self` 的规则

- `self` 只能在类的方法内使用，指向当前对象本身。
- 在当前类的方法中，`self` 的成员查找范围是**当前类自己声明的字段和方法**（包含自己的 `private`）。当前编译器不会把父类成员自动并入 `self` 的成员表。
- 在 `Child` 的方法里，`Base` 中声明、但 `Child` 没有重新声明的成员（字段或方法），不能写 `self.baseMethod()`；会报：

  ```text
  NameException: class 'Child' has no member named 'baseMethod'
  ```

  请用 `super.baseMethod()`（单继承）或 `super(Base).baseMethod()`（明确指定直接基类）。
- 通过 `self` 调用的可覆盖方法按**运行时对象**动态分派。例如 `Base.who()` 内使用 `self.name()`，实际对象是 `Child` 时会调用 `Child.name()`。
- 字段不是虚成员：同名字段按声明位置解析。`Child` 自己声明了同名字段时，`Child` 里的 `self.field` 是 `Child` 的字段，`super.field` / `super(Base).field` 才是基类的字段。`self` 看不起子类才新增的成员（父类方法中不能写 `self.childOnly`）。
- `self` 不是父类别名，也不会自动把父类成员加入查找范围。

## 3. `super` 的规则

### 单继承

只有一个用户类基类时，可以写 `super.member`：

```vox
class Base {
    public int pub = 1;
    public string name() { return "Base"; }
}
class Child(Base) {
    public void show() {
        Debug.log(super.pub); // 读父类字段
        // super.pub = 5;     // 写父类字段也可以
        Debug.log(super.name()); // 显式调用 Base 的实现
    }
}
```

- `super.member` 访问**直接父类自己声明**的成员；字段可读可写，方法可调用。
- `super.name()` 是非虚的父类实现调用：即使 `Child` 覆盖了 `name()`，它仍调用 `Base.name()`。
- `super.who()` 进入父类实现后，父类方法内部的 `self.name()` 仍然是虚调用，可以分派到子类的覆盖版本。
- `super` 可以当作父类类型表达式使用：在子类方法里 `Base b = super;` 是合法的（表示同一个当前对象）。

### 多继承：必须指定直接父类

有**多个用户类基类**时，直接写 `super.say()` 会有歧义，编译器会直接报：

```text
SyntaxException: 'super' is ambiguous: class 'Son' has multiple base classes; use super(BaseName).member
```

必须写成：

```vox
super(Father).say(); // 调用 Father 自己声明的 say
super(Mother).say(); // 调用 Mother 自己声明的 say
```

规则：

- `super(Base).member` 中的 `Base` 必须是当前类**直接声明继承的父类**；不是直接基类（例如祖父类，或没有列在括号中的类）会报：

  ```text
  NameException: super(Base): 'Base' is not a direct base class of 'Son'
  ```

- 括号里指定的直接基类可以访问自己的字段和方法；`super(Father).say()` 只调用 `Father` 的 `say`，不会被 `Mother` 的 `say` 干扰。
- 即使只有一个用户类基类，也可以显式写 `super(Base).member`，等价于 `super.member`。
- 接口本身不能作为 `super(IFoo)` 的方法实现目标。
- 不能链式写 `super.super.xxx` 或 `super(A).super(B)`；只支持“当前类 → 直接基类”。
- 目前 `super(Base).member` 的成员检查只看 `Base` 自己声明的成员。若成员只在祖父类声明、直接父类没有重声明，则当前编译器会报 `base class 'Base' has no member named '...'`；应在直接父类中提供方法转发，或通过父类/祖父类类型的变量调用。

### `super` 的可见性

- 可以访问直接父类的可访问成员；父类 `private` 成员不能通过 `super` 直接访问，请用父类的公开方法。当前这条错误可能由生成 C++ 的 private 检查报出。
- `super` 选择的是指定父类的实现，不会因为运行时对象是子类而改成调用子类覆盖版本；但该方法内部通过 `self` 发出的虚调用仍会分派。

## 4. 菱形继承与 C++ 虚继承

当同一个祖先类沿多条路径被重复继承时，编译器会自动使用 C++ 的**虚继承**：

```vox
class Root {
    public int count = 0;
    public void inc() { self.count = self.count + 1; }
    public int get() { return self.count; }
}
class Left(Root) {
    public void incLeft() { super.inc(); }
    public int leftCount() { return super.get(); }
}
class Right(Root) {
    public void incRight() { super.inc(); }
    public int rightCount() { return super.get(); }
}
class Diamond(Left, Right) {
    public void touch() {
        super(Left).incLeft();
        super(Right).incRight();
        Debug.log(super(Left).leftCount(), super(Right).rightCount()); // 2 2
    }
}
```

- 编译器检测到 `Root` 在 `Diamond` 的多条继承路径中重复出现后，会自动把通向重复祖先的继承边生成为 C++ 的 `virtual public Root`，不需要用户手写 `virtual`。
- 因此 `Diamond` 中只有**一个 `Root` 子对象**：经 `Left` 和 `Right` 两条路径修改 `Root` 的字段会看到同一个值，而不是两份副本。上例两次自增后两边的计数都是 `2`。
- 虚基类由最终派生类构造一次、析构一次，其他中间类不会各自构造一份；这是 C++ 虚继承的既有语义。
- 自动虚继承只针对重复到达的祖先；普通的单继承不会无故改成虚继承。接口本来就用虚继承。
- 菱形同时有同名方法时，仍要用 `super(Left).m()` / `super(Right).m()` 明确选边；不要依赖未限定的名字去猜是哪一个父类。
- 多继承/菱形中，`Father f = new Diamond();`、`Left l = new Diamond();` 这类向上赋值均按所有基类路径检查；不能隐式向下转型，`Diamond d = new Father();` 仍会报类型错误。

## 5. 变量类型与实际实例化类型

```vox
class Father {
    public string name() { return "Father"; }
}
class Son(Father) {
    override string name() { return "Son"; }
}

Father v = new Son();   // 可以：父类类型变量装子类对象
Debug.log(v.name());    // Son（虚方法按实际对象分派）

Son s = new Son();
// Son bad = new Father(); // TypeException: cannot assign 'Father' to 'Son'
```

- 支持向上转型；`v` 的静态类型是 `Father`，通过 `v` 只能访问 `Father` 声明范围内可见的成员，但虚方法按实际 `Son` 对象分派。
- 不支持隐式向下转型；实际是 `Father` 的对象不能赋给 `Son` 变量。需要 `Son` 专属成员时使用 `Son` 类型变量。

## 6. 接口 `interface`

`interface` 和原来的用法完全相同：

```vox
interface Shape {
    int area();
}

class Rect(Shape) {
    public int w;
    public int h;
    public int area() { return self.w * self.h; }
}
```

- 接口继承本来就是虚继承，不会因为多继承改动而失效；原有 `interface` 测试继续通过。
- 类名与接口名不能在同一命名空间里相同；编译器用包含模块路径的**全限定名**（例如 `vox_mod_a::Entity`）区分符号，完整身份不同的类/接口可以同时来自不同模块，但短名冲突必须用下一节的 alias 处理。

## 7. 导入同名 class/interface：报错与 alias 改名

如果当前文件定义、通配符导入（`using X.*;` / `from X using *;`）或指定导入（`from X using Name;`）带来的 class/interface 短名与其他来源相同，编译器会直接报重名错误，不会静默选一个。

必须在**冲突导入发生之前**使用 alias 把先来的名字改名，例如：

```vox
using Code;
from a using Entity;   // 先导入 a 的 Entity
using Entity = AEntity; // 把 a 的 Entity 改名为 AEntity，释放短名 Entity
from b using Entity;    // 再导入 b 的 Entity

AEntity a = new AEntity(); // a 的类
Entity b = new Entity();   // b 的类
Debug.log(a.who(), b.who()); // A B
```

- `using Entity = AEntity;` 在这种“被导入的类型改名”场景中，会建立 `AEntity → a.Entity` 的名，同时释放原来的短名 `Entity` 给后续导入使用。
- `from b using Entity;` 之后再写 `Entity` 指向 `b.Entity`；`AEntity` 指向 `a.Entity`。这两个全限定类型不同，但短名通过 alias 错开。
- 这条规则同样适用于通配符导入：可以先 `from a using *;`，再用 `using Entity = AEntity;` 把其中一个同名 class/interface 改名，然后 `from b using Entity;`；冲突检查会跳过被改名掉的旧短名。
- alias 必须在冲突的导入语句之前出现；不能先用两个冲突名字再事后补救。alias 的新名字也不能与已有可见名字冲突。
- `super(AEntity)` 等基类实参也会按当前可见的类型/alias 解析；括号里指定的必须是直接基类。

## 8. 当前限制与注意事项

1. 成员查找目前只直接查当前类自己声明的成员（外部 `Child` 类型也看不到只声明在 `Base` 中的成员）；用 `super(...)` 在子类方法里调用父类实现，或先赋给父类类型变量。
2. `super` 只能指定**直接**父类，不会自动越过直接父类找祖父；太深的复用请在父类提供转发方法。
3. 多继承有多个用户类基类时，`super.member` 必然报歧义；一律使用 `super(Base).member`。
4. `super(Base)` 里的 `Base` 必须是直接基类；接口不是用户类基类。`super` 不支持 `super.super`、`super(A).super(B)` 形式的链式访问。
5. 菱形自动虚继承后，重复祖先只有一个子对象；这是 C++ 虚继承语义。若代码希望两份独立祖先状态，则不能使用菱形结构，需要拆成不同类或组合成员。
6. 多继承类型的向上赋值会检查所有基类路径；向下转型仍然不被允许隐式进行。
7. 同名 class/interface 的导入必须用 alias 改名；被 alias 释放的是**短名**，类型本身仍按全限定名指向原模块的符号。
