# `VoxObject` 与 `any.value`

## `VoxObject` 内置类型标记

Vox 的内置值类型现在统一视为继承自内置标记类型 `VoxObject`：

```vox
using Code;

int a = 1;
string s = "vox";
List<int> xs = [1, 2];

Debug.log(a is VoxObject);   // true
Debug.log(s is VoxObject);   // true
Debug.log(xs is VoxObject);  // true
```

### 覆盖范围

`is VoxObject` 为 `true` 的类型：

- `bool`、`char`
- `int`、`int8`、`int16`、`int32`、`int64`
- `uint8`、`uint16`、`uint32`、`uint64`、`byte`
- `float`、`double`
- `string`
- `List<T>`、`FinalList<T>`、`Dict<K, V>`、`FinalDict<K, V>`
- `tuple<...>`
- `T?`（当 `T` 本身是上述内置类型时）、`Reactive<T>`、`Task<T>`、`Point<T>`

`any` **本身不属于** `VoxObject`。但 `any` 是一个类型擦除盒子，`any` 值的 `is VoxObject` 会检查盒子中实际值的内置类型：

```vox
any builtin = 42;
any object = new MyClass();

Debug.log(builtin is VoxObject); // true（盒子里是 int）
Debug.log(object is VoxObject);  // false（盒子里是用户类）
```

自定义用户类**默认不是** `VoxObject`；需要显式继承才会成为 `VoxObject`：

```vox
class MyObject(VoxObject) {
    public int value = 1;
}
class Child(MyObject) {}

Debug.log(new MyObject() is VoxObject); // true
Debug.log(new Child() is VoxObject);    // true（随基类继承）
Debug.log(new PlainClass() is VoxObject); // false
```

枚举、函数/ lambda 和 `null`/未初始化的 `any` 不是 `VoxObject`。

`VoxObject` 是类型检测标记，也可以作为类型擦除的变量类型使用（其存储等价于 `any`）：

```vox
VoxObject value = 42;
Debug.log(value is VoxObject); // true
```

## `any.value`

`any` 现在提供 `.value` 属性，用来访问盒子里实际装的值。读取 `x.value` 与读取 `x` 相同；写入 `x.value = ...` 会替换 `x` 里装的值：

```vox
any x = 42;
Debug.log(x.value);                 // 42
Debug.log(x.value is VoxObject);    // true
x.value = "hello";
Debug.log(x.value);                 // hello
Debug.log(x.value is string);       // true
```

`any` 的列表也可以用 `is VoxObject` 判断某一项是否为内置类型：

```vox
List<any> values = [1, "text", new MyClass()];
Debug.log(values[0] is VoxObject); // true
Debug.log(values[1] is VoxObject); // true
Debug.log(values[2] is VoxObject); // false
```

`typeof()` 返回的是**运行时类型名字符串**（如 `"int"`），不是类型对象，因此不能写 `typeof(x) == VoxObject`；请使用 `x is VoxObject`（或 `typeof(x) == "int"` 判断具体类型）。

## `switch` 中的类型匹配

`VoxObject` 可以用于 `when` 类型守卫，也支持直接写 `case 类型:`：

```vox
any x = 42;

switch (x.value) {
    case VoxObject:
        Debug.log("内置类型");
    case x.value when int:
        Debug.log("具体是 int");
}
```

## 对象地址文本

没有可用 `_string_` / `toString()` 的通用对象地址文本由 `<object at ...>` 改为：

```text
<Vox object at 000000...>
```

用户类的 `<ClassName object at ...>` 保持不变。
