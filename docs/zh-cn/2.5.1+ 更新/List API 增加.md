# 2.5.1+ 更新：List API 增加

Vox 2.5.1+ 为 `List<T>` 新增了一组常用集合方法，`FinalList<T>` 同样继承这些方法。

| 方法 | 作用 |
|---|---|
| `extend(other)` | 把另一个 List 的全部元素原地追加到末尾；支持 `a.extend(a)` |
| `any(predicate)` | 任一元素满足 predicate 返回 `true`；`any()` 按 Vox 真值判断元素 |
| `all(predicate)` | 所有元素都满足 predicate 返回 `true`；`all()` 按 Vox 真值判断元素 |
| `each(callback)` | 遍历并调用回调；回调可接收 `(element)` 或 `(index, element)` |
| `map(callback)` | 返回回调结果组成的新 List，不修改原列表 |
| `swap(i, j)` | 按索引交换两个元素，支持负索引 |
| `swap(otherList)` | 交换两个 List 的整体内容 |
| `pop()` | 移除并返回最后一个元素 |
| `pop(index)` | 移除并返回指定索引的元素，支持负索引 |

## 示例

```vox
using Code;

List<int> xs = [1, 2, 3];

bool(int) isTwo = bool(int x) => x == 2;
bool(int) isPositive = bool(int x) => x > 0;
Debug.log(xs.any(isTwo));       // true
Debug.log(xs.all(isPositive));  // true
Debug.log(xs.any());            // 无参：按真值判断
Debug.log(xs.all());

int total = 0;
void(int) addTotal = void(int x) => ref { total = total + x; };
xs.each(addTotal);              // total == 6

int(int) twice = int(int x) => x * 2;
List<int> doubled = xs.map(twice); // [2, 4, 6]

List<int> more = [7, 8];
xs.extend(more);                // [1, 2, 3, 7, 8]
xs.swap(0, 4);                  // 交换下标 0 和 4
int last = xs.pop();            // 返回末尾元素并移除
int first = xs.pop(0);          // 返回下标 0 的元素并移除
```

## 注意事项

- 回调建议使用显式函数类型变量（如 `bool(int)`）；未标注的 `(x) => ...` lambda 会生成 `any` 参数/返回值，部分数值运算符不接受 `any`。
- `any()` / `all()` 无参版本使用 Vox 真值规则；传入 predicate 时使用 predicate 的返回值。
- `any` 为空列表返回 `false`；`all` 为空列表返回 `true`。
- `each` 可传两参数 `(index, element)` 回调；单参数回调只接收元素。
- `swap(i, j)` 的负索引由 List 下标规则处理；越界抛 `IndexOutException`。
- `pop()` 空列表抛 `IndexOutException`。
- `extend`、`swap`、`pop` 会修改原列表；`map`、`slice` 返回新列表。
- `FinalList<T>` 继承这些方法；其中 `map` 当前返回普通 `List<R>`。

## 验证

- `test-104.v` 新增 19 条 List API 断言，当前输出 `ALL PASS: 241 tests`。
- 完整回归：`PASS 138/138`。

完整 API 见 [内置类型的 API · List](../内置类型的API/List.md) 与 [List 常用方法](../一些语法/List%20常用方法.md)。
