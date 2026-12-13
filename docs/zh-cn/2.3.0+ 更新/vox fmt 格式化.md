# `vox fmt` 源码格式化

## 用法

```powershell
vox fmt main.v                 # 就地格式化
vox fmt main.v --check         # 只检查，文件需要改动时退出码为 1（适合 CI）
vox fmt main.v --diff          # 显示 --check 会改哪些行
vox fmt main.v --stdout        # 输出到 stdout，不写文件
vox fmt main.v --verify        # 只验证格式化不会改变代码（token 级检查）
vox fmt main.v --braces        # 给单语句 if/else/循环体自动补花括号
vox fmt a.v b.v game.v         # 一次格式化多个文件
```

## 会做什么

- 统一 4 空格缩进，按 `;`、`{`、`}` 重新排版
- 规范化空格：`Debug.log( "x" )` → `Debug.log("x")`，`a==b` → `a == b`
- 控制语句括号：`if(x)` → `if (x)`
- `ref const` → `const ref`
- 行注释补空格：`//print` → `// print`
- 原样保留空行（连续多个空行折叠成一个）


`--check` 会同时给出原因，例如 `(missing trailing newline)`、`3 line(s) changed`。

## 不会做什么

格式化**只改空白和代码布局，不改代码本身**。下面这些刻意不做：

- **不重命名**任何标识符（`Test_OuTPut` 不会被改成 `testOutput`）。
  重命名是重构，可能撞名、改到别的文件或破坏公开 API，应该由单独的
  `vox lint --fix` / `vox rename` 来做。
- **不增删语句**、不改字符串/字符/注释内容（行注释只补一个空格）。
- 不会给单行 `if` / `for` 自动加花括号（这属于结构改写，token 级格式化不做）。

## 安全保证

`vox fmt` 在写文件前会把「原文件」和「格式化结果」分别重新词法分析，
逐 token 比较类型与原文；只要有一个 token 不同就拒绝写入并报错。
插值字符串（`$"..."`）、三引号、raw 字符串、`/- ... -/` 注释都按原样保留。

## 示例

格式化前：

```vox
using  Code  ;
//print Hello World!
  Debug.log( "Hello World!");
if(x==1) Debug.log("one");
else Debug.log("other");
```

格式化后：

```vox
using Code;
// print Hello World!
Debug.log("Hello World!");
if (x == 1) Debug.log("one");
else Debug.log("other");
```


## 超长列表与字典

单行超过 100 列、且包含顶层逗号的列表/字典字面量会自动展开：

```vox
File[] files = [
    new File("./zip/AstNodes.h"),
    new File("./zip/exception.h"),
    new File("./zip/Parser.h")
];
```

```vox
Dict<string, string> d = {
    "alpha": "one",
    "beta": "two",
    "gamma": "three"
};
```

短列表和短字典保持单行；嵌套在函数调用参数里的逗号不会触发换行。


块表达式按分号换行，不按逗号：

```vox
int value = (
    string first = "one";
    string second = "two";
    Debug.log(first, second);
    first + second
);
```

函数调用或 lambda 内部的逗号（如 `Debug.log(a, 2)`）不会被拆行。


## 分隔符规则

`vox fmt` 会区分不同语法的分隔符，不会一律按逗号拆行：

| 语法 | 换行分隔符 | 说明 |
|---|---|---|
| 列表字面量 | `,` | 只拆当前列表的顶层元素 |
| 字典字面量 | `,` | 只拆当前字典的顶层键值对 |
| 块表达式 | `;` | `(a = 1; b = 2; a + b)` 按语句换行 |
| 函数调用参数 | 不拆 | `Debug.log(a, b)` 里的逗号保持原行 |
| lambda 参数 | 不拆 | `(int a, int b) => ...` 保持原行 |

### 示例：lambda 里的逗号

```vox
List<int(int)> fs = [
    (int a) => Debug.log(a, 2),
    (int b) => Debug.log(b, 3)
];
```

`Debug.log(a, 2)` 不会被拆成两行。

### 示例：块表达式

```vox
int value = (
    string first = "one";
    string second = "two";
    Debug.log(first, second);
    first + second
);
```

块表达式按分号拆分，`Debug.log(first, second)` 仍在同一行。

### 展开条件

- 单行超过 100 列；
- 列表/字典至少有一个顶层逗号；
- 块表达式至少有一个顶层分号；
- 短字面量保持单行。

`vox fmt` 只做空白和布局调整，不会修复缺失的逗号、括号或非法 `.new` 写法；语法错误仍应由编译器报错。

再次运行 `vox fmt --check` 应得到 `unchanged`。
