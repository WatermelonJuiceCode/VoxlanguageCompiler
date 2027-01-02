# Point 指针与 `ref`

`Point<int> fieldPtr = ref box.value;` 是合法语法，2.5.0 起支持。`Point<T>` 是 `Code.point` 模块导出的非拥有指针类，必须先导入 `point.Point`；`ref` 在初始化器、表达式和 `Point<T>` 参数位置表示“取这个左值的地址”，不使用 `*` 或 `&`。没有导入 `point.Point` 时，`Point` 是普通类名，不会启用这些指针语法。

```vox
using Code;
from Code/point using Point; // 必须从 Code.point 导入 Point 类（同时获得 IDE 成员提示）

class Box {
    public int value = 5;
}

Box box = new Box();
Point<int> fieldPtr = ref box.value;
fieldPtr.set(9);
Debug.log(box.value); // 9
Debug.log(fieldPtr);  // 0x...
```

## 取地址的写法

`ref` 只能指向可写左值：

```vox
int a = 12;
Point<int> p = ref a;       // 变量

int a = 12;                 // 变量初始化器
Box box = new Box();        // 字段（见上）
List<int> xs = [1, 2, 3];
Point<int> elementPtr = ref xs[0]; // List 元素
```

空指针可以这样表示：

```vox
Point<int> empty;          // 默认 null
Point<int> empty2 = null;
Debug.log(empty.isNull(), empty == null);
```

`Debug.log(b)` 会打印 `0x...` 形式的地址；`b.getAddress()` 返回 `int64` 地址数值。

## 成员

| 写法 | 结果 | 说明 |
|---|---|---|
| `p.get()` | `T` | 解引用读取 |
| `p.set(value)` | — | 写入被指向的存储 |
| `p.getAddress()` | `int64` | 地址数值 |
| `p.isNull()` | `bool` | 是否为空指针 |
| `p[i]` | `T` | 按元素偏移下标访问，可读可写 |

`Point<T>` 的 `get`、`set`、`getAddress`、`isNull` 声明在 `Code.point` 的 `Point` 类里；必须导入 `point.Point` 才能使用该类型及其成员，编译器才会将它映射为指针。

## 指针运算

```vox
List<int> xs = [10, 20, 30, 40];
Point<int> p = ref xs[0];
Point<int> q = p + 2;       // 向后移动 2 个 T 元素

Debug.log(q.get());          // 30
Debug.log(p[1]);             // 20
p[1] = 21;                   // 等价于 *(p + 1) = 21
Debug.log(xs[1]);            // 21

p += 1;                      // 移动到下一个元素
Debug.log(p.get());          // 21
Debug.log(q - p);            // 1，相差的元素个数
Debug.log(p < q, p == q);    // true false

p++;                         // 后置自增，返回移动前的指针
p--;                         // 后置自减

Point<int> n = p + 1;
Debug.log(n == null, p != null, n.isNull());
```

支持：

- `p + n`、`n + p`、`p - n`：结果仍是 `Point<T>`，按 `T` 的元素大小移动
- `p - q`：两个指针相差的 `T` 元素个数（`int64`）
- `p += n`、`p -= n`、`p++`、`p--`
- `==`、`!=`、`<`、`<=`、`>`、`>=`
- `p == null`、`p != null`
- 直接作为条件：`if (p)` 为非空，`if (!p)` 为空

`Point<int> p = ref a;` 之后 `p + 1` 不会凭空构造对象；它只是地址偏移。`ref` 会记录已知范围（单个变量/字段为 1 个元素，`ref list[i]` 为列表当前大小）；越过范围的指针算术、下标和解引用空指针会抛出带 Traceback 的 Vox 异常。

## 函数参数与返回

```vox
void addOne(Point<int> p) {
    p.set(p.get() + 1);
}

int a = 5;
addOne(ref a);       // ref a 作为 Point<int> 实参
Debug.log(a);        // 6

Point<int> addressOf(ref int x) {
    return ref x;    // 返回指向 x 的 Point<int>
}

Point<int> q = addressOf(ref a);
q.set(10);
Debug.log(a);        // 10
```

不要把这里的 `ref` 和旧的 **ref 形参**混淆：

```vox
void bump(ref int x) { x += 1; }
int a = 1;
bump(ref a);         // bool/int 的 ref 形参，按旧规则传引用
```

两种写法都用 `ref`，由上下文决定：传给 `ref` 形参时是引用参数；出现在初始化器、普通表达式或 `Point<T>` 参数位置时，是取地址产生 `Point<T>`。

## 限制

- `Point<T>` 不拥有目标，也不会延长目标生命周期；目标对象销毁后指针会失效。
- `ref` 不能指向 `const` 存储。
- 解引用空指针（`get()`、`set()`、`p[i]`，或对空指针做算术）会抛 `NullReferenceException`。
- 越过 `ref` 记录的已知范围做下标、算术，或解引用末尾后一元素会抛 `IndexOutException`；对不同范围的两个指针做差会抛 `ValueException`。这些异常都带 Vox Traceback。
- 悬空指针、释放后使用、列表扩容/销毁后失效的指针仍然无法检测，属于未定义行为。
- 不能对 `Point<T>` 使用 `*` 或 `&` 运算符；使用 `ref`、`get()`、`set()` 和 `p[i]`。

相关文档：[指针 Point](<../2.5.0+ 更新/指针 Point.md>)

## 可选的漏网崩溃检查

剩余的原生未定义行为可以尝试用隐藏捕获模式排查：

```powershell
vox run main.v --point-check
```

它会捕获实际触发操作系统访问冲突的原生崩溃，并用 Vox 调用帧打印 `PointerCheckException` Traceback。这是尽力而为的调试工具：仍然可读的悬空内存不会必然崩溃，也不会被报告。完整说明见 [指针 Point](<../2.5.0+ 更新/指针 Point.md>)。
