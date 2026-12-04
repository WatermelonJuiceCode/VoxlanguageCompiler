# Set<T>（Code.set）

`Set<T>` 是 [Lib/Code/set.v](Lib/Code/set.v) 中用 Vox 泛型类实现的集合。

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

> 只写 `using Code.set;` 时使用 `set.Set<int>`。

## 创建

```vox
Set<int> a;
Set<string> b;
Set<any> c;

// 目标类型推导 / diamond / 显式泛型
Set<int> d = new Set();
Set<int> e = new Set<>();
Set<int> f = new Set<int>();
```

直接声明即可，也可以使用 `new Set()`、`new Set<>()` 或 `new Set<int>()`。

## 成员

| 方法 | 返回 | 说明 |
|---|---|---|
| `add(T value)` | `void` | 添加值，重复忽略 |
| `addAll(List<T> values)` | `void` | 批量添加 |
| `remove(T value)` | `void` | 删除值，不存在时忽略 |
| `contains(T value)` | `bool` | 成员查询，平均 O(1) |
| `has(T value)` | `bool` | `contains` 别名 |
| `size()` | `int` | 元素数量 |
| `empty()` / `isEmpty()` | `bool` | 是否为空 |
| `clear()` | `void` | 清空 |
| `toList()` / `values()` | `List<T>` | 按插入顺序导出 |
| `unionWith(Set<T> other)` | `Set<T>` | 并集 |
| `intersection(Set<T> other)` | `Set<T>` | 交集 |
| `difference(Set<T> other)` | `Set<T>` | 差集 |
| `toString()` | `string` | `Set(...)` 形式 |

## 遍历

```vox
Set<int> s;
s.add(1);
s.add(2);

foreach (int x; x in s.toList()) {
    Debug.log(x);
}
```

## Set<any>

```vox
Set<any> mixed;
mixed.add(1);
mixed.add("1");
mixed.add(true);
```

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

`union` 是 C++ 关键字，所以方法叫 `unionWith`。

## 实现与复杂度

- `List<T> _values`：保存元素，保持插入顺序；
- `Dict<string, int> _index`：`typeof(value) + ":" + string(value)` → 位置；
- `contains` / `add` 平均 O(1)；
- `remove` 后更新后续索引，O(n)。

## 注意

- 没有初始化列表构造，使用 `add` / `addAll`。
- 自定义类型的相等性由 `typeof + string` 决定；两个 `toString()` 相同的对象会被视为同一个元素。
- 泛型类目前没有 `where` 约束、特化或显式 `new`。
