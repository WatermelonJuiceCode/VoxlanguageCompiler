# `FinalList` 与 `FinalDict`

> Vox 2.1.0。`FinalList` / `FinalDict` 现在真正收紧了“元素不可改写”的语义，同时保留 `add` 供构造期和标准库使用。

## 1. 为什么叫“最终”，以前却不最终？

以前的 `FinalList` / `FinalDict` 只是：

- 不暴露 `remove` / `clear` / `insert`；
- 但仍然通过 `using List::operator[]` 返回可写引用。

所以下面这样能绕过：

```vox
FinalList<int> xs = [1, 2];
xs[0] = 9;          // 旧版：可以，虽然叫 Final
```

这显然和名字不符。2.1.0 改成：

- `operator[]` / `at()` 返回 **const 引用**；
- 对 `FinalList` / `FinalDict` 的元素赋值会在 **Vox 编译期**被拒绝；
- 普通读取、遍历、`size`、`indexOf`、`join` 等不受影响。

---

## 2. 现在的规则

### 2.1 读取没问题

```vox
FinalList<int> xs = [1, 2];
Debug.log(xs[0]);       // ✅ 1
Debug.log(xs.size());   // ✅ 2

FinalDict<string, int> d = {"a": 1};
Debug.log(d["a"]);      // ✅ 1
Debug.log(d.size());    // ✅ 1
```

### 2.2 改写元素会被拦截

```vox
FinalList<int> xs = [1, 2];
xs[0] = 9;              // ❌ cannot assign to an element of FinalList
```

```vox
FinalDict<string, int> d = {"a": 1};
d["a"] = 9;             // ❌ cannot assign to an element of FinalDict
```

错误信息会提示使用可变的 `List` / `Dict`，或者重新构造一个 `FinalList` / `FinalDict`。

### 2.3 `add` 仍然保留

这是有意保留的：

```vox
FinalList<int> xs = [];
xs.add(1);
xs.add(2);              // ✅ 构造/收集仍然可用

FinalDict<string, int> d = {};
d.add("a", 1);          // ✅
```

原因很现实：标准库大量使用 `FinalList` 作为“先收集、再返回”的返回类型（如 `range`、`File.lines`、`csv.parse`）。如果直接删掉 `add`，这些库会立刻崩掉。

所以当前语义是：

> **可以构造/追加，但不能改写已有元素。**

---

## 3. 和普通 `List` / `Dict` 的分工

| 需求 | 使用 |
|---|---|
| 后续还要增删改 | `List<T>` / `Dict<K,V>` |
| 只读返回、快照、配置、解析结果 | `FinalList<T>` / `FinalDict<K,V>` |
| 需要在构造后完全禁止 `add` | 目前还没有单独的 builder/freeze API，可先不把 `add` 暴露给调用方 |

推荐：

```vox
// 内部可变
List<string> lines = [];
lines.add("a");
lines.add("b");

// 对外只读快照
FinalList<string> snapshot = lines;
return snapshot;
```

`List` → `FinalList` 的转换会复制元素，调用方拿到的是只读视图。

---

## 4. 不变的部分

- `FinalList` 仍然支持 `indexOf` / `contains` / `size` / `empty` / `join` / 切片；
- `FinalDict` 仍然支持 `contains` / `get` / `keys` / `values` / `size` / `empty`；
- 仍然没有 `remove` / `clear` / `insert`；
- `add` 保留，作为构造期入口；
- 元素本身如果是可变对象，仍可能通过对象自己的方法修改内部状态——这次收紧的是“容器不能替换元素”。

---

## 5. 已知限制

1. **不是深度不可变**：`FinalList<Box>` 中 `Box` 自己的方法仍可能修改 `Box` 的内部字段；容器只保证“不能替换这个元素”。
2. **`add` 仍是可变入口**：保留它是为了标准库兼容；如果要求严格不可变，建议后续加 builder 或 `freeze()`。
3. **没有运行时锁**：这是编译期只读视图，不是线程安全容器。
4. **`FinalDict` 的 `add` 仍可覆盖已有 key**：`d.add("a", 2)` 会改写值；`add` 的语义是构造/设置，不是严格一次性插入。

---

## 6. 迁移建议

- 如果代码里对 `FinalList` / `FinalDict` 元素赋值：

  ```vox
  FinalList<int> xs = ...;
  xs[0] = 9;
  ```

  改成先转成可变容器：

  ```vox
  List<int> temp = xs;
  temp[0] = 9;
  FinalList<int> result = temp;
  ```

- 如果函数只需要读，返回 `FinalList` / `FinalDict`，不要返回 `List` / `Dict`。
- 如果调用方确实需要修改，返回 `List` / `Dict` 的副本。
- 不要在 `FinalList` 上期待 `remove` / `clear`；用 `List`。

---

## 7. 验证

```vox
FinalList<int> xs = [1, 2];

xs.add(3);       // ✅
Debug.log(xs[0]); // ✅
xs[0] = 9;       // ❌ Vox 编译期错误

FinalDict<string, int> d = {"a": 1};

d.add("b", 2);   // ✅
Debug.log(d["a"]); // ✅
d["a"] = 9;      // ❌ Vox 编译期错误
```

`test-104.v` 全量通过：`ALL PASS: 208 tests`。

## 容器转字符串

`List` / `FinalList` / `Dict` / `FinalDict` 都实现了 `_string_()`，可以直接转换：

```vox
List<int> a = [1, 2, 3];
FinalList<string> b = ["x", "y"];
Dict<string, int> c = {};
FinalDict<string, int> d = {};

Debug.log((string)a);   // [1, 2, 3]
Debug.log((string)b);   // [x, y]
Debug.log((string)c);   // {key: value, ...}
Debug.log((string)d);
```

嵌套容器也会递归展开；元素本身有 `_string_()` 时优先使用它。
