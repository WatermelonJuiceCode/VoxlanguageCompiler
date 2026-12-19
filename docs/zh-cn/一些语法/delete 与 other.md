# delete 与 other

## delete self / self._del_()

定义 `_del_` 的类现在支持在方法中立即结束对象：

```vox
class Node {
    public int id;

    public self _init_(int id) { self.id = id; }

    public void _del_() {
        Debug.log("deleted ", self.id);
    }

    public void kill() {
        delete self;
        Debug.log("after delete");
    }
}
```

`delete self;` 会立即调用该对象的 `_del_`（默认资源清理），但只调用一次。后续自动析构不会再执行第二次清理，因此：

```vox
public void kill() {
    delete self;
    self._del_(); // 安全：已经清理过，直接返回
}
```

`self._del_()` 也可以直接调用，和 `delete self;` 使用同一个一次性清理守卫。

## delete 变量

对有 `_del_` 的类，也可以 delete 一个变量、字段或列表元素：

```vox
Node n = new Node(7);
delete n;

// 此引用已置空；再次访问会报 NullReferenceException
Debug.log(n.id);
```

- `delete obj;` 会立即执行一次 `_del_`，并把该处共享引用 `reset()` 为 null；
- 其他别名（例如列表里的另一份 shared_ptr）不会自动从列表里删除；
- 如果你用列表管理所有对象，仍需要在管理代码里移除列表元素，或者使用下面的 `dead` 标记模式；
- `delete self;` 无法重置调用方的 shared_ptr，只负责立即执行 `_del_` 并标记对象已销毁；内存会在最后一个引用释放时回收。

`delete` 的目标必须是定义了 `_del_` 的类。没有 `_del_` 的普通值类型无法手动 delete，编译器会给出 Vox 的 `TypeException`，而不是漏成 C++ 错误。

## delete 后的变量

`delete n;` 只是把 `n` 当前保存的引用清空，不会清除变量名在当前作用域中的声明。

### 可以重新赋值

```vox
Node n = new Node(1);
delete n;
n = new Node(2);   // 合法：复用变量名，指向新对象
Debug.log(n.id);   // 2
```

### 不能在同一作用域重新声明

```vox
Node n = new Node(1);
delete n;
Node n = new Node(2);   // 编译错误
```

```text
NameException: variable 'n' is already declared in this scope
```

同一个作用域中不能重复使用 `Node n = ...` 声明；可以复用变量名做赋值，或者换一个变量名，或者进入新的作用域再声明。`delete` 不会自动让变量名“可重新声明”。

## 每个类都必须写 `_del_` 吗？

不必须。`_del_` 是可选的析构函数，只在需要手动管理资源或需要引用语义时定义。

### 不定义 `_del_`

普通类按值语义使用，赋值给变量或复制时是对象值的复制，离开作用域后由 C++ 自动回收；不需要也不允许 `delete` 这种类。

```vox
class Position {
    public int x = 0;
    public int y = 0;
}
```

这类类不需要 `_del_`，普通字段、数据类和大部分轻量对象都不需要写空的 `_del_`。

### 定义 `_del_` 的情况

定义 `_del_` 会让类成为共享引用类型（底层是 `shared_ptr`）：复制变量只是复制同一对象的引用，最后一个引用消失时自动调用一次 `_del_`。常见情况：

- 持有需要释放的外部资源：文件句柄、图片/窗口资源、网络连接、原生句柄、手动分配的内存；
- 需要从全局列表、信号订阅、事件监听中注销自己；
- 需要“最后一个使用者离开时”做清理；
- 需要多个变量共享同一个对象，修改一个变量看到的对象也改变（引用语义）。

如果只是普通数据、字段都能自动析构，不需要 `_del_`；不要为了“看起来完整”而写空的 `_del_`，因为这会改变类的值/引用语义。

### `_del_` 的 body 应该写什么

`_del_` 必须是 `void`、无参数，只负责**释放本对象拥有的资源**，并且要能安全地重复调用/在已经清理过时直接返回（编译器已经提供一次性守卫）：

```vox
class Resource {
    private int handle = 0;

    public self _init_() {
        self.handle = openResource();   // 示意：打开外部资源
    }

    public void _del_() {
        if (self.handle == 0) return;   // 允许在已清理时直接返回
        closeResource(self.handle);     // 只关闭本对象自己的资源
        self.handle = 0;                // 清理后把句柄置为无效
    }
}
```

建议：

- 在 `_del_` 中关闭/释放自己拥有的句柄和资源；
- 清理后把字段设为 `null`/`0`，避免后续重复释放；
- 如果需要从列表中移除，建议在业务代码中按索引 `list.remove(i)` 移除；不要在 `_del_` 里假定 `list.remove(self)` 一定可用；
- 不要 `delete` 不属于自己的对象，不要在 `_del_` 里递归 `delete self`（一次性守卫会阻止重复清理，但也没有必要）；
- 不要在 `_del_` 中抛异常；析构期间的异常很难安全处理；
- 资源释放交给 `_del_` 后，不需要在每次手动调用 `_del_` 后再次手动清理。

## delete obj.field 和 delete list[i]

`delete` 的目标可以是变量、字段、列表元素或它们的嵌套形式：

```vox
delete n;                 // 变量
delete holder.node;       // 字段
delete bullets[0];        // List / FinalList 元素
delete holder.items[0].node;
```

### List<T> 元素

`List<T>` 的索引返回可修改引用。`delete bullets[i];` 会：

1. 对该元素对象执行一次 `_del_`；
2. 把列表槽位重置为 `null`；
3. 后续读取 `bullets[i]` 会得到空引用。

```vox
List<Node> xs = [new Node(1), new Node(2)];
delete xs[0];      // 输出 del 1；xs[0] 变为 null
```

### FinalList<T> 元素

`FinalList<T>` 不允许修改元素，所以 `delete finalList[i];` 无法把槽位 reset 为 null。它仍会立即调用该元素的 `_del_` 一次，元素对象被标记为已销毁；该槽位仍然保留这个引用，不要继续使用它。最后一个引用释放时析构不会再次执行 `_del_`。

### obj.field

非 const 字段可以直接重置为 null：

```vox
class Holder {
    public Node node;
}
Holder h = new Holder();
h.node = new Node(5);
delete h.node;      // 输出 del 5；h.node 变为 null
```

`delete` 仍然要求目标元素/字段的类定义了 `_del_`；普通值类型不能 delete。

## Bullet 这种类怎么写 `_del_`

`Bullet` 只有 `Position` 和 `double`，没有文件、窗口、网络、原生句柄等需要释放的资源。按值管理时不需要 `_del_`。

但如果要在 `Bullet` 里写 `delete self;`，或者需要多个变量共享同一个 `Bullet`，就必须定义 `_del_`。此时最小的 `_del_` 可以为空：

```vox
class Bullet {
    public bool dead = false;
    private Position position;
    private double speed;

    public self _init_(Position position, double speed) {
        self.position = position;
        self.speed = speed;
    }

    public void _del_() {
        // Bullet 没有外部资源需要释放。
        self.dead = true;
    }

    private void forward(double dt) {
        if (self.position.y < -30) {
            self.position.y -= self.speed * dt;
        } else {}
        if (self.position.y > 600) {   // 示例：飞出屏幕
            delete self;
        }
    }
}
```

如果子弹放在列表里，建议加一个 `dead` 字段；`delete self;` 只会调用 `_del_`，不会自动知道它在哪些列表里。由管理器按索引移除：

```vox
List<Bullet> bullets = [new Bullet(pos, 200.0)];

for (int i = bullets.size() - 1; i >= 0; i--) {
    if (bullets[i].dead) {
        bullets.remove(i);
    } else {
        bullets[i].update(canvas, dt);
    }
}
```

这样 `delete self;` 时 `_del_` 设置 `dead = true`，下一次管理循环把对应列表槽位移除；当最后一个引用离开时 C++ 析构调用 `_del_` 也会被一次性守卫拦截，不会重复清理。

## 在 `_init_` 里加入列表，在 `_del_` 里 `remove(self)`

对于共享引用类型（定义了 `_del_` 的类），把 `self` 作为参数传给函数时，编译器会自动转换为该对象的 `shared_ptr`。所以下面这种写法是合法的：

```vox
class Bullet {
    public Position position;
    private double speed;

    public self _init_(Position position, double speed) {
        self.position = position;
        self.speed = speed;
        bullets.add(self);       // self -> shared_ptr<Bullet>
    }

    public void _del_() {
        bullets.remove(self);    // self -> shared_ptr<Bullet>
    }

    public bool _eq_(Bullet other) const {
        return self.position.x == other.position.x &&
               self.position.y == other.position.y;
    }

    private void forward(double dt) {
        if (self.position.y < -30) {
            delete self;         // 触发 _del_，_del_ 中会 remove(self)
        }
    }
}

Bullet[] bullets = [];
```

- `_init_` 里构造尚未完全结束，`bullets.add(self)` 使用一个非拥有的别名加入列表；变量本身仍然是对象的所有者；
- `_del_` 里 `bullets.remove(self)` 正常按 `_eq_` 匹配并移除自己；
- `Bullet[]` 是 `List<Bullet>` 的简写；
- 全局 `bullets` 可以声明在 `class Bullet` 后面，类方法同样能访问它；
- 如果改用 `BulletManager` 管理列表，即使 `BulletManager` 和 `Bullet` 互相引用（`BulletManager` 持有 `Bullet[]`，`Bullet._init_`/`_del_` 调用 `bulletManager.add(self)`/`remove(self)`）也可以编译；编译器会把循环依赖的类方法定义放到所有类定义之后。
- 对元素类型为共享类的列表做 `foreach` 时迭代的是快照，循环体中 `bullet.update()` 触发 `delete self` → `_del_` 从原列表 `remove(self)` 是安全的；
- `delete self` 会立即执行 `_del_`，如果对象刚加入列表就在同一帧消失，检查 `forward()` 的 `if` 条件是否写反了（例如 `self.position.y < -30` 是飞出屏幕，应执行 `delete self`，而不是移动分支）。

`List.remove(value)` 需要元素类型提供 `_eq_`；如果不想写 `_eq_`，可以保存对象索引并用 `bullets.remove(index)`，或者使用前面提到的 `dead` 标记由管理循环按索引移除。

## other 只属于 Append

`other` 现在是上下文关键字：

- 在 `Append class` 的方法体内，`other` 表示被追加的宿主对象；
- 在普通类、普通函数、顶层变量中，`other` 就是普通标识符，可以用作变量名、参数名或字段名。

```vox
int other = 3;
void show(int other) { Debug.log(other); }

class Box {
    public int other = 7;
    public int get() { return self.other; }
}
```
