# List<T>

可变泛型动态数组。

## 构造与访问
- 字面量：`[1, 2, 3]`；泛型类型 `List<T>`；
- `add(v)` 追加一个元素；`insert(i, v)` 在索引 i 插入；`remove(i)` 删除下标元素；`remove(v)` 删除第一个等于 v 的元素（T 不是 int 时）；`clear()` 清空；
- `size()` 元素个数；`empty()` 是否为空；
- `at(i)` / `[i]` 读写（支持负索引，越界抛 `IndexOutException`）；`[i] = v` 赋值；
- `begin`/`end` 等迭代由 `foreach` 使用，不建议直接调用。

## 查找 / 切片 / 文本
- `indexOf(v)`：第一个等于 v 的下标；找不到 `-1`；
- `contains(v)`：是否存在等于 v 的元素；
- `slice(start?, end?, step?)`：返回新列表（支持负索引/Python 风格；step=0 抛 `ValueException`）；
- `join(sep)`：用 sep 连接每个元素的文本形式，返回 `string`；
- `toString()`：`"[1, 2, 3]"` 形式文本。

## 常用高阶 / 工具方法（2.5.1+ 新增）
- `extend(other)`：原地追加 other 的全部元素；支持自追加；返回 void；
- `any(predicate)`：存在任一元素使 predicate 为真则 true；`any()` 按 Vox 真值判断元素；空列表都 false；
- `all(predicate)`：全部元素使 predicate 为真则 true；`all()` 无参按真值；空列表 true；
- `each(callback)`：遍历并调用回调（一个参数 element，或两个参数 (index, element)）；返回 void；
- `map(callback)`：按原顺序返回回调结果组成的新 List；不修改原列表；返回元素类型由回调结果推导；
- `swap(i, j)`：交换两个下标（支持负索引）；`swap(otherList)` 交换两个列表全部内容；
- `pop()`：移除并返回末尾元素；`pop(index)`：移除并返回指定索引；空列表抛 `IndexOutException`。

详见 [2.5.1+ 更新：List API 增加](<../2.5.1+ 更新/List API 增加.md>)。

## 示例 / 回调类型
```vox
List<int> a = [1, 2, 3];
bool(int) isTwo = bool(int x) => x == 2;
bool(int) positive = bool(int x) => x > 0;
a.any(isTwo);       // true
a.all(positive);    // true

int total = 0;
void(int) addTotal = void(int x) => ref { total = total + x; };
a.each(addTotal);   // total == 6

int(int) twice = int(int x) => x * 2;
List<int> b = a.map(twice); // [2, 4, 6]
a.extend(b);                // [1,2,3,2,4,6]
a.swap(0, 1);               // [2,1,3,2,4,6]
int last = a.pop();         // 6
```

## 场景与注意事项
- 类型固定的数据用 `List<T>`，混合类型才用 `List<any>`；后者访问元素时常常需要显式转换。
- 回调建议用显式函数类型变量（如 `bool(int)`）；无类型 `(x) => ...` 生成 `any` 参数/返回值，数值运算符可能不接受 `any`。
- `remove(i)` vs `remove(v)` 依赖 T：对 `List<int>` 的 `remove(1)` 是删除下标 1，不是删除值 1；值查找用 `indexOf`/`contains`。
- `slice` 返回新 List，不共享原列表存储；`extend`、`swap`、`pop` 会修改原列表。
- `pop()` 空列表抛 `IndexOutException`；`swap` 的负下标由 `check_index` 解析，越界同样抛 `IndexOutException`。
- `map` 回调返回 void 不能生成 List；回调内不要依赖未定义的求值顺序。
