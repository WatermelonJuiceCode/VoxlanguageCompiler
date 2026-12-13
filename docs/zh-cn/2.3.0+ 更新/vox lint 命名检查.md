# `vox lint` 命名检查与修复

## 用法

```powershell
vox lint main.v           # 只检查，有命名问题退出码为 1
vox lint main.v --fix     # 就地重命名（文件内）
vox lint a.v b.v          # 检查多个文件
```

## 检查规则

| 名字形式 | 建议 |
|---|---|
| 含 `_`（如 `Test_OuTPut`、`my_var`） | 变量/函数/字段 → `testOutput`、`myVar` |
| 全大写且长度 ≥ 4（如 `FUNC2`） | 函数 → `func2` |
| `class` / `interface` / `enum` / `struct` 的名字 | 类型 → PascalCase（`My_Class` → `MyClass`） |
| 以 `_` 开头（如 `_init_`、`_index_`） | 跳过（内部名字） |
| 已经是 camelCase / PascalCase | 不动 |

## 安全措施

- 只重命名**本文件内**的标识符；字符串、注释、`using` / `from` 导入语句里的名字不动。
- 如果目标名字在本文件里已经被占用（例如 `my_name` 改成 `myName`，而文件里已有
  `myName`），直接报错并**不写文件**：

  ```
  main.v:3: error: cannot rename 'my_name' to 'myName': name already used
  ```

- 重命名后的名字如果撞上关键字（如 `class`），同样报错。

## 注意

`--fix` 是**文件级**的：如果你的类/函数被其它文件引用，请对项目里所有相关文件运行
`vox lint --fix`，或者手动同步调用方。公开 API 改名会破坏外部调用者，建议先单独提交、
审查 diff。

## 示例

```vox
class My_Class {
    public int My_Field = 0;
    public void Do_Thing() { self.My_Field = 1; }
}
void FUNC2() { Debug.log("hi"); }
```

`vox lint --fix` 之后：

```vox
class MyClass {
    public int myField = 0;
    public void doThing() { self.myField = 1; }
}
void func2() { Debug.log("hi"); }
```
