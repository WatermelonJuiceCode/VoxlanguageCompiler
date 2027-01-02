# FinalDict<K, V>

`FinalDict<K, V>` 是 `Dict<K, V>` 的收尾版本，继承 `Dict` 的公开 API。

## API
`add(k, v)`、`remove(k)`、`clear()`、`contains(k)`、`indexOf(k)`、`size()`、`empty()`、`keys()`、`values()`、`get(k, default)`、`at(k)` / `dict[k]`、`toString()`、`foreach`（迭代键），均与 `Dict` 相同。

## 注意事项
- 用于表达只读/固定映射意图；当前实现仍继承修改方法，不能当作强制不可变。
- 与 `Dict` 一样不能依赖遍历顺序；缺失键 `[]`/`at` 抛 `IndexException`，`get` 返回默认值。
