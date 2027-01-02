# `using` 类型别名与重命名

`using` 现在除了导入模块，还可用于类型别名。

## 为已有类型改名（原名失效）

```vox
using int = Int;

Int x = 42;       // 可以
int y = 1;        // NameException: type name 'int' is no longer available after 'using' rename
```

`using OriginName = Alias;` 把已有的 `OriginName` 类型重命名为 `Alias`：

- `Alias` 成为可用的类型名。
- `OriginName` 之后不能再作为类型名使用，编译器会报带源码位置的 `NameException`。
- 可用于内置类型和用户类。重命名后所有接下来解析的类型（变量、字段、参数、返回值、泛型参数、`is`、`new` 等）都使用新名字。
- 这是**编译期**替换，不产生运行时代码，也没有额外开销。
- `typeof()` 仍返回底层的真实类型名（例如 `Int` 的变量仍得到 `"int"`）。

```vox
using string = Text;
using MyBox = Box;

Text name = "Vox";
MyBox box = new MyBox();
```

对类重命名后，`new Alias(...)` 也可用：

```vox
class OriginName {
    public int value = 1;
}

using OriginName = Alias;
Alias a = new Alias();
Debug.log(a.value); // 1
```

## 普通别名

如果左侧不是已有类型，也可以采用常见的方向（左侧是新名字，右侧是已有类型）：

```vox
using MyInt = int;
using IntList = List<int>;

MyInt n = 7;
IntList xs = [1, 2, 3];
```

这种写法保留原类型名可用；`using OriginName = Alias;`（左侧是已存在类型）则按上一节做重命名并隐藏原名。

## 与模块 `using` 的区别

```vox
using Code;           // 导入模块，仍保持原行为
using Code.window;    // 导入模块
```

只有当 `using` 语句中含有 `=`（且后面跟类型名）时才会被解析为类型别名；模块导入语法不受影响。
