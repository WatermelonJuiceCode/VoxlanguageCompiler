# Set 集合与泛型类

2.2.0 新增了用户自定义泛型类，并在 `Code.set` 中用 Vox 本身实现了 `Set<T>`。

```vox
using Code;
using Code.set.*;

Set<int> ids;
ids.add(1);
ids.add(2);
ids.add(2);

Debug.log(ids.size());        // 2
Debug.log(ids.contains(2));   // true
```

`Set` 不再是运行时特例，也不在 `vox_runtime.h` 里；它是 [Lib/Code/set.v](Lib/Code/set.v) 中的普通 Vox 泛型类。

---

## 泛型类

Vox 现在支持：

```vox
template <typename T>
class Box {
    private T value;

    public void set(T v) {
        self.value = v;
    }

    public T get() {
        return self.value;
    }
}

Box<int> number;
number.set(42);
Debug.log(number.get());
```

- 泛型参数用 `template <typename T>` 声明；
- 实例化写 `Box<int>`；
- 支持 `List<T>`、`Dict<K, V>`、`Set<T>` 等嵌套；
- 支持 `new Box<int>()`、`new Box<>()` 和 `new Box()`（后者由目标类型推导）。

---

## Set<T> 的实现

`Set<T>` 内部用：

```vox
List<T> _values;
Dict<string, int> _index;
```

- `_values` 保存原始元素，保证 `toList()` 是有序的；
- `_index` 用 `typeof(value) + ":" + string(value)` 作为键，记录元素位置；
- `contains` / `add` 平均 O(1)；
- `remove` 后需要重建后续索引，O(n)。

## 基本用法

```vox
Set<string> tags;
tags.add("vox");
tags.add("game");
tags.add("vox");       // 重复忽略

Set<int> numbers;
numbers.add(10);
numbers.add(20);

Debug.log(tags.size());          // 2
Debug.log(tags.contains("vox")); // true

tags.remove("vox");
Debug.log(tags.size());          // 1
```

### 遍历

```vox
Set<int> s;
s.add(1);
s.add(2);

foreach (int x; x in s.toList()) {
    Debug.log(x);
}
```

`Set` 本身没有实现 `_begin_`，遍历请使用 `toList()`；顺序与插入顺序一致。

### 批量添加

```vox
List<string> names = ["vox", "game", "vox"];
Set<string> nameSet;
nameSet.addAll(names);
```

### Set<any>

泛型同样可以传 `any`：

```vox
Set<any> mixed;
mixed.add(1);
mixed.add("1");
mixed.add(true);

Debug.log(mixed.size());   // 3
```

`Set<any>` 仍然用字符串键索引，元素值本身保存在 `List<any>` 中，不会丢失类型信息。

## 集合运算

```vox
Set<int> a;
a.add(1);
a.add(2);

Set<int> b;
b.add(2);
b.add(3);

Set<int> u = a.unionWith(b);
Set<int> i = a.intersection(b);
Set<int> d = a.difference(b);
```

> 方法名是 `unionWith`，因为 `union` 是 C++ 关键字。

## API

| 方法 | 返回 | 说明 |
|---|---|---|
| `add(T value)` | `void` | 添加，重复忽略 |
| `addAll(List<T> values)` | `void` | 批量添加 |
| `remove(T value)` | `void` | 删除，不存在时忽略 |
| `contains(T value)` / `has(...)` | `bool` | 成员查询 |
| `size()` | `int` | 元素数量 |
| `empty()` / `isEmpty()` | `bool` | 是否为空 |
| `clear()` | `void` | 清空 |
| `toList()` / `values()` | `List<T>` | 按插入顺序导出 |
| `unionWith(Set<T>)` | `Set<T>` | 并集 |
| `intersection(Set<T>)` | `Set<T>` | 交集 |
| `difference(Set<T>)` | `Set<T>` | 差集 |
| `toString()` | `string` | `Set(...)` 形式 |

## 性能

| 操作 | 复杂度 |
|---|---|
| `contains` / `add` | 平均 O(1)，一次 `Dict` 查询 |
| `remove` | O(n)，需要更新后续位置索引 |
| `toList` / 遍历 | O(n) |

对频繁查询、少量删除的场景（实体 ID、访问标记、标签集合），`Set<T>` 比 `List.contains` 快很多。

## 限制

1. 支持 `Set<int> s;`、`Set<int> s = new Set();`、`Set<int> s = new Set<>();` 和 `Set<int> s = new Set<int>();`。
2. 没有初始化列表构造，请用 `add` / `addAll`。
3. `remove` 是 O(n)，大量删除场景需要考虑其他结构。
4. 泛型类目前没有 `where` 约束、特化或显式 `new`。
