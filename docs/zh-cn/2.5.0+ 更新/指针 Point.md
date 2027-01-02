# Point<T> 指针（2.5.0）

2.5.0 是底层访问更新：除了像素、帧、原始句柄与 PCM，还新增了 `Code.point` 模块中的非拥有指针类 `Point<T>`。

从 `Code.point` 导入 `Point` 后，`Point<T>` 会映射为内联 C++ 模板 `vox::VoxPoint<T>`；没有导入 `point.Point` 时，`Point` 只是普通用户/模块类名，不享有任何指针特殊语法。它保存一个原始指针和从 `ref` 得到的**已知元素范围**，没有堆分配，也没有引用计数。`get`、`set`、下标和指针运算仍是内联操作；空指针访问、越过已知范围的访问会抛出带 Vox Traceback 的异常。

## 获取指针

```vox
using Code;
from Code/point using Point; // 必须导入 Code.point 的 Point 类；它不是全局内建类型

int a = 12;
Point<int> p = ref a;

Debug.log(p.get());     // 12
Debug.log(p);           // 地址，例如 0x7ff6...
p.set(42);              // 写回 a
Debug.log(a);           // 42
```

`ref` 可以作用于变量、字段和可写下标：

```vox
struct Box { public int value = 5; }

Box box = new Box();
Point<int> fieldPtr = ref box.value;
fieldPtr.set(9);
Debug.log(box.value);   // 9

List<int> xs = [1, 2, 3];
Point<int> elementPtr = ref xs[0];
elementPtr.set(10);
Debug.log(xs[0]);       // 10
```

函数参数与返回值也可以使用 `Point<T>`：

```vox
void addOne(Point<int> p) { p.set(p.get() + 1); }
addOne(ref a);             // ref 表达式可以直接作为 Point<T> 实参

Point<int> addressOf(ref int x) { return ref x; }
Point<int> p2 = addressOf(ref a);
```

## 方法

| 写法 | 返回类型 | 说明 |
|---|---|---|
| `p.get()` | `T` | 解引用，读取目标值 |
| `p.set(value)` | `void` | 将 `value` 写入目标 |
| `p.getAddress()` | `int64` | 原始地址数值（需要做位运算或输出到日志时使用） |
| `p.isNull()` | `bool` | 是否为空指针 |
| `Debug.log(p)` | — | 输出 `0x...` 地址字符串 |
| `p[i]` | `T` | 以下标方式访问第 i 个元素，可读也可写 |

```vox
Debug.log(p);              // 0x7ff6...
Debug.log(p.getAddress()); // 对应的 int64 地址
Debug.log(p.isNull());
Point<int> empty;          // 默认为 null
Point<int> empty2 = null;
Debug.log(empty == null, empty.isNull());
```

`Point<T>` 也可以直接用在布尔条件中：非空为 `true`，空指针为 `false`。

## 运算

设 `p`、`q` 为 `Point<T>`，`n` 为整数：

| 表达式 | 结果 | 说明 |
|---|---|---|
| `p + n` / `n + p` | `Point<T>` | 向后偏移 `n` 个 `T` 元素 |
| `p - n` | `Point<T>` | 向前偏移 `n` 个 `T` 元素 |
| `p - q` | `int64` | 两个地址之间相差的元素个数 |
| `p += n` / `p -= n` | `Point<T>` | 原地移动指针 |
| `p++` / `p--` | `Point<T>` | 后置移动，返回移动前的指针 |
| `p == q`、`p != q` | `bool` | 比较地址 |
| `p < q`、`p <= q`、`p > q`、`p >= q` | `bool` | 比较地址顺序 |
| `p == null` / `p != null` | `bool` | 空指针判断 |

```vox
List<int> xs = [1, 2, 3, 4];
Point<int> p = ref xs[0];
Point<int> q = p + 2;

Debug.log(p[1]);           // 2
p[1] = 20;
Debug.log(xs[1]);          // 20

q -= 1;
Debug.log(q.get());        // 2
Debug.log(q - p);          // 1
Debug.log(p < q, p != q);  // true true
```

`get()`、`set()`、下标和指针算术都会检查空指针，并在 `ref` 记录的已知范围内检查越界：

- 解引用空指针，或通过空指针做加法、下标访问，抛 `NullReferenceException`。
- 越过已知范围做下标、加法/减法，或解引用末尾后一元素，抛 `IndexOutException`。允许生成指向末尾后一元素的一次性指针用于比较，但解引用它会报错。
- 对不同范围的指针做差，抛 `ValueException`。

这些异常和其他 Vox 运行时异常一样附带完整 Traceback 和精确的表达式 span。所有通过 `ref` 得到的指针都知道自己的范围：单个变量/字段是 1 个元素，`ref list[i]` 是列表当前大小。

检查不能发现悬空指针、释放后使用、列表扩容/销毁后失效的指针，也不能发现绕过 `ref` 的非法地址；这些仍然是未定义行为。

## 生命周期与并发

- `Point<T>` 是非拥有指针：不会释放目标，也不会延长目标生命周期。
- 目标对象的生命周期必须长于 `Point`，不要返回指向已销毁局部变量、已扩容列表元素或已 `quit()` 对象的指针。
- `Point` 可以被复制；复制的是同一个地址，不是副本数据。
- 指针本身不是线程同步工具；跨线程写入同一个目标需要调用者自行同步。
- 不能通过 `ref` 指向 `const` 存储；如果目标只读，会得到 Vox 编译错误。

## 为什么映射到运行时模板

Vox 目前没有能够任意访问原始地址的一等内存原语。若只用 Vox 类包裹，要保存地址就必须依赖闭包/委托或每步调用外部函数，既无法保持别名语义，也会增加开销。因此这里的实现选择：

- `Point` 是 `Code.point` 模块中的类；只有导入 `point.Point` 后才启用指针映射与 `ref` 地址表达式语法；
- C++ 侧由内联 `vox::VoxPoint<T>` 模板直接保存 `T*`；
- `get` / `set` / 运算都不经过堆分配、引用计数或 `std::function`。

## 完整示例

```vox
using Code;
from Code/point using Point;

int a = 12;
Point<int> b = ref a;

Debug.log(b.get());           // 12
Debug.log(b);                 // 0x...
b.set(21);
Debug.log(b.get() + 1);       // 22
Debug.log(b[0]);              // 21
Debug.log(b.isNull());        // false
Debug.log(b == null);         // false
```

相关文档：[GUI 底层访问](GUI%20底层访问.md)

## IDE 成员
`Lib/Code/point.v` 的 Vox 类型壳现在声明了 `get()`、`set(value)`、`getAddress()` 和 `isNull()`，IDE 的自动补全与类型检查可以看到这些成员；运行时仍由内联的 `vox::VoxPoint<T>` 模板提供实际行为。

语法专题：[Point 指针与 ref](<../一些语法/Point 指针与 ref.md>)
## 可选的指针深度检查：`vox run --point-check`

空指针和已知范围的越界已经由普通运行时异常覆盖。对仍可能漏掉的原生未定义行为（悬空指针、释放后使用、`List` 扩容/销毁后失效、伪造地址），可以显式启用：

```powershell
vox run main.v --point-check
```

这个模式会：

- 在隐藏的捕获子进程中运行程序，stdout / stderr 结束后回放；stdin 不接交互输入
- 安装原生崩溃处理器：Windows 捕获 access violation / in-page error，POSIX 捕获 `SIGSEGV` / `SIGBUS`
- 发生原生访问冲突时，用当前的 Vox 调用帧输出 `PointerCheckException` Traceback，指向出错的 Vox 语句
- 保留正常退出码；普通 Vox 异常仍按原方式输出，不会被误报为原生指针错误

```text
Traceback:
  File <main.v> line 11, in <top-level>
    Debug.log(p.get());
    ^^^^^^^^^^^^^^^^^^
PointerCheckException: suspected invalid pointer access (native access violation, read, fault address 0x...)
```

与 `--hot` 同时使用时，hot host 保持正常的实时输出（不捕获/回放）；如果宿主发生原生指针崩溃，`--point-check` 会在宿主退出后打印 `PointerCheckException` Traceback。

`--point-check` 是**尽力而为**的排查工具，不是 sanitizer：只有悬空地址真的触发操作系统访问错误时才能捕获；如果那片内存仍然可读，程序可能继续运行或静默读错。正常运行时不会安装这个处理器，也没有检查模式的开销。GUI、大型程序或需要交互输入的程序建议只在复现崩溃时启用。
