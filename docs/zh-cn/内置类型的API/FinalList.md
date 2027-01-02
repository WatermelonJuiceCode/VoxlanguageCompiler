# FinalList<T>

`FinalList<T>` 是 `List<T>` 的收尾（final）版本；主要用于 `range()`、`rangeReverse()` 和 `Range` 风格只读数据的表达。它继承 `List<T>` 的公共 API。

## API
- 查询/访问/迭代：`size()`、`empty()`、`indexOf(v)`、`contains(v)`、`at(i)` / `[i]`、`foreach`。
- 文本/切片：`join(sep)`、`toString()`、`slice(start?, end?, step?)`（返回 `FinalList<T>`，这是它与 `List` 的一个区别）。
- 高阶方法：`any`、`all`、`each`、`map`、`extend`、`swap`、`pop` 与 `List<T>` 相同（继承自基类）；`map` 返回 `List<R>`，不是 `FinalList<R>`。
- 仍可由类型表看到 `add`（`range` 结果构造时内部需要），但业务上应把 `FinalList` 当只读使用。

## 场景与注意事项
- 需要表达“不会再追加/修改的集合”，或函数/API 要求 `FinalList<T>`（如 `range`）时用 `FinalList<T>`。
- 它不是 C++ 的 const/不可变保证：当前实现继承 `List` 的修改方法（如 `add`、`swap`、`pop`），只是语义上不建议修改；若需要硬性只读，请不要把可变 `List` 暴露成 `FinalList`。
- `slice` 的返回类型是 `FinalList<T>`；`map` 当前返回普通 `List`，需要 `FinalList` 时请显式转换/构造。
