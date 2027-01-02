# Dict<K, V>

键值映射（关联容器）。默认键类型需可比较（用 `std::map`）；具备 `_hash_()` 魔法的键使用哈希容器（`std::unordered_map`），因此**不能依赖遍历顺序**。

## API
| API | 作用 / 返回 |
|---|---|
| `add(k, v)` | 插入或覆盖键 k 的值；返回 void |
| `remove(k)` | 删除键 k；不存在时静默不做事 |
| `clear()` | 清空 |
| `contains(k)` | 是否存在键 k |
| `indexOf(k)` | k 在当前遍历顺序中的下标；不存在 `-1`（顺序不可依赖） |
| `size()` / `empty()` | 元素数 / 是否为空 |
| `keys()` | 当前顺序的 `List<K>` |
| `values()` | 当前顺序的 `List<V>` |
| `get(k, default)` | 存在返回对应值，否则返回 default（不抛异常） |
| `at(k)` / `dict[k]` | 返回可读写的值引用；键不存在抛 `IndexException` |
| `toString()` | `"{key: value, ...}"` 文本形式 |
| `foreach` | 迭代的是**键**（键值对需用 keys() 再查 dict[k]） |

支持 `dict[k] = v` 写入；`k` 若不存在于 const 访问仍抛异常（`[]` 不是自动插入的 `getOrCreate`）。

## 场景与使用注意
- 默认值可选时用 `get(k, fallback)`；期望缺失即错误时用 `at(k)` / `dict[k]`。
- 需要稳定键顺序时不要在迭代中假设次序；先 `keys()` 观察/排序，或改用 `List` 显式维护顺序。
- `indexOf` 对 Dict 返回的是遍历位置，不是键值；不要用它做键查找（用 `contains` / `[]`）。
- 键必须支持相应比较/哈希魔法（内置基本类型可直接用；自定义类键需实现相等/比较或 hash 魔法，取决于所选存储）。
- `add` 覆盖已有键；`remove` 不存在的键不报错。
