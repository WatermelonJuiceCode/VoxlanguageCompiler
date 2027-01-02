# List 常用方法

> 这些方法在 **2.5.1+** 新增。

以下方法适用于 `List<T>`，`FinalList<T>` 也继承这些方法。

## extend：追加另一个 list 的全部元素

```vox
List<int> a = [1, 2];
List<int> b = [3, 4];
a.extend(b); // a == [1, 2, 3, 4]
a.extend(a); // 自身追加自身：a == [1, 2, 3, 4, 1, 2, 3, 4]
```

不会返回新列表，直接修改调用者。

## any / all：判断是否存在 / 是否全部满足

```vox
List<int> xs = [1, 2, 3];
bool(int) isTwo = bool(int x) => x == 2;
bool(int) isPositive = bool(int x) => x > 0;

xs.any(isTwo);      // true，存在满足条件的元素
xs.all(isPositive); // true，全部满足
```

- `any(predicate)`：任一元素让 predicate 返回真即返回 `true`；空列表返回 `false`。
- `all(predicate)`：所有元素都让 predicate 返回真才返回 `true`；空列表返回 `true`。
- 无参 `any()` / `all()` 按 Vox 真值判断元素本身：`xs.any()` 是否有真值，`xs.all()` 是否全部为真。

回调建议用显式函数类型的变量声明（如上例的 `bool(int)`），不要在需要数值运算/比较时使用完全无类型的 `(x) => ...`；无类型 lambda 会生成 `any` 参数和 `any` 返回值，部分运算符不接受 `any`。

## each：遍历并执行回调

```vox
int total = 0;
void(int) addToTotal = void(int x) => ref { total = total + x; };
[1, 2, 3].each(addToTotal); // total == 6
```

回调接收一个参数：当前元素；也可以用两个参数的回调接收 `(index, element)`。`each` 返回 `void`，主要用于副作用/累加。

## map：映射为新列表

```vox
int(int) twice = int(int x) => x * 2;
List<int> doubled = [1, 2, 3].map(twice); // [2, 4, 6]
```

`map` 不修改原列表，按原顺序把每个元素的回调结果放入一个新 `List` 返回。返回类型来自回调返回值。

## swap：交换

```vox
List<int> xs = [10, 20, 30];
xs.swap(0, 2); // [30, 20, 10]，按元素下标交换

List<int> ys = [1, 2];
xs.swap(ys);   // 两个列表的整体内容互换
```

下标支持负索引（如 `-1` 表示最后一个），越界抛 `IndexOutException`。

## pop：移除并返回元素

```vox
List<int> xs = [1, 2, 3];
int last = xs.pop(); // 3，xs == [1, 2]
int first = xs.pop(0); // 1，xs == [2]
```

- `pop()` 等价于 `pop(-1)`，移除并返回最后一个元素。
- `pop(index)` 移除并返回指定下标的元素；支持负索引。
- 空列表 `pop()` 抛 `IndexOutException`。

## 示例汇总

```vox
using Code;
List<int> a = [1, 2, 3];

bool(int) isTwo = bool(int x) => x == 2;
bool(int) isPositive = bool(int x) => x > 0;
Debug.log(a.any(isTwo), a.all(isPositive)); // true true

int total = 0;
void(int) addTotal = void(int x) => ref { total = total + x; };
a.each(addTotal);
Debug.log(total); // 6

int(int) twice = int(int x) => x * 2;
List<int> doubled = a.map(twice);
Debug.log(doubled); // [2, 4, 6]

List<int> more = [7, 8];
a.extend(more);
a.swap(0, 1);
int last = a.pop();
Debug.log(a, last); // [2, 1, 3, 7, 8] 8
```
