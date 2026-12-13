# from 导入

2.3.0 起，Vox 支持 `from ... using ...`。它的作用是：从某个模块或包里**只取出需要的符号**，
之后直接写名字，不用再加 `模块.` 前缀。

它接近 Python 的 `from module import name`，而不是 `import module`。
（后者的对应写法是 Vox 的 `using module;`。）

---

## 先看三种导入方式的区别

| 写法 | 引入了什么 | 怎么用 |
|------|-----------|--------|
| `using A;` | 模块 A 本身（命名空间） | `A.foo()`、`new A.Bar()`（带前缀） |
| `using A.*;` | A 里所有 public 顶层符号 | `foo()`、`new Bar()`（无前缀） |
| `from A using foo;` | A 里**点名的** public 符号 | `foo()`（无前缀） |

`from` 的好处是不会像 `.*` 那样把整个模块的名字都倒进当前文件，重名风险小，
读代码时也更容易看出每个名字来自哪里。

---

## 基本语法

```vox
from <模块路径> using <名字>;
```

名字可以是一个、多个，或者通配符 `*`：

```vox
using Code;

from Code.random using Random;                 // 单个
from Code.random using (Random, shuffle);      // 多个
from Code.time using now, sleep;               // 不写括号也可以
from Code.time using (                         // 要换行就加括号
    now,
    sleep
);
from Code.random using *;                      // 通配：等价于 using Code.random.*;
```

> 模块路径可以用 `.`，也可以用 `/`（按文件路径来写）：
> `from Code/window using Color;` 等价于 `from Code.window using Color;`，
> `using Code/window.*;` 等价于 `using Code.window.*;`。
> 可选的 `.v` / `.voxs` 后缀会被忽略。

导入后直接使用，不需要前缀：

```vox
from Code.time using now;

int64 t = now();
```

### 名字列表规则

- 逗号分隔。
- 括号可以省略；但**要换行就必须加括号**。
- `*` 表示"全部 public 顶层符号"，等价于 `using <模块路径>.*;`。

---

## 模块路径的三种写法

### 1. 点号模块（最常用）

```vox
from Code.window using Window;
from window.screen using Screen, ScreenGroup;
from Code.window.screen using Screen;
```

- 完整路径 `Code.window.screen` 一定可用。
- 先写过 `using Code.window;` 之后，可以只写 `window.screen`（会按别名展开）。
- 不写 `Code.` 也可以，编译器会兜底尝试 `Code.window.screen`。

### 2. 相对目录（以当前文件所在目录为基准）

| 写法 | 含义 |
|------|------|
| `.` | 当前目录这个包（`_init_.v`，或 `<目录名>.v`） |
| `.sub` | 当前目录下的 `sub` 子模块（`sub.v` 或 `sub/`） |
| `..` | 上一级目录这个包 |
| `../..` | 上两级目录这个包 |
| `../../..` | 上三级，以此类推 |
| `..sub` / `../sub` | 上一级目录下的 `sub` 子模块 |

```vox
from . using rootFn;          // 当前目录包的 rootFn
from .sub using subFn;        // 当前目录/sub 里的 subFn
from .. using rootFn;         // 上一级目录包的 rootFn
from ../.. using topFn;       // 上两级目录包
from ..utils using utilFn;    // 上一级目录的 utils
```

### 3. 相对文件 / 子模块

```vox
from ..GameNode using GameNode;     // 上一级目录的 GameNode.v
from .Player using Player;          // 当前目录的 Player.v
from ..levels.level1 using Level1;  // 上一级目录/levels/level1.v
```

解析顺序：

- `.sub`、`..GameNode` 这类子模块路径：先找 `<路径>.v` 文件，再找 `<路径>/_init_.v`
  （目录里没有 `_init_` 时再找 `<路径>/<目录名>.v`）。
- `.`、`..` 这类目录包：找该目录下的 `_init_.v`（或 `<目录名>.v`）。

---

## 直接回答几个常见疑问

### `from .. using GameNode;` 是"导入模块"吗？

不是。它从**上一级目录这个包**（`../_init_.v`，或 `../<目录名>.v`）里，
取出**名为 `GameNode` 的符号**（类、函数、常量、枚举等），之后直接写 `GameNode`，
不加前缀。

```vox
from .. using GameNode;

GameNode n = new GameNode();   // 直接用
n.update();
```

前提是上一级包确实导出了 `GameNode`。否则会报：

```text
NameException: module '..' has no public symbol 'GameNode'
```

如果你的 `GameNode` 在 `../GameNode.v` 这个文件里（而不是上一级包的 `_init_.v` 里），
应该用下面这条。

### `from ..GameNode using GameNode;` 是从 GameNode 文件里取 GameNode 吗？

是。模块路径是 `..GameNode`，也就是上一级目录的 `GameNode.v`（或 `GameNode/` 包）；
`using GameNode` 表示把该模块里的 `GameNode` 符号引入当前文件。

```vox
from ..GameNode using GameNode;

GameNode n = new GameNode();   // 直接使用，无前缀
n.update();
```

两者的区别：

- `from .. using X` → 从**上一级目录这个包**里取 `X`
- `from ..GameNode using X` → 从**上一级目录的 GameNode 模块**里取 `X`

### 想保留 `GameNode.` 前缀怎么办？

`from` 是"无前缀"导入。要保留前缀，用 `using`：

```vox
using GameNode;

GameNode.GameNode n = new GameNode.GameNode();   // 模块名当命名空间前缀
n.say();
```

注意：`using` **不支持相对路径**。`using ..GameNode;` 会报
`Cannot find module '..GameNode'`。相对路径只在 `from` 里可用。
所以子目录里的文件想"模块 + 前缀"，要么把模块放到可搜索路径，
要么在项目根目录的文件里写 `using sub.GameNode;`。

### 导入的符号是"全局"的吗？

是**文件级**的：只对当前这个 `.v` 文件生效（文件里的函数、类、顶层代码都能用），
其它文件看不到，需要各自 import。这一点和 Python 一样。

### 会覆盖同名的本地定义吗？

不会。重名会直接报错：

```text
NameException: name 'foo' is defined more than once:
  - this file
  - module 'mod_a'
```

同一个模块重复导入（例如 `using X.*;` 加 `from X using a;`）不算冲突。

### 能导入 private 符号吗？

不能。`private` 的函数、类、变量不会出现在可导入列表里：

```text
NameException: module 'mod_a' has no public symbol 'secretFn'
```

---

## 完整示例

目录：

```text
game/
  _init_.v
  GameNode.v
  Bird.v
  levels/
    level1.v
  main.v
```

`game/_init_.v`（这个"包"对外暴露 `boot`）：

```vox
using Code;

void boot() { }
```

`game/GameNode.v`：

```vox
using Code;

class GameNode {
    public int id = 0;
    public void update() { }
}

void spawn(GameNode parent) { }
```

`game/levels/level1.v`（在子目录里，用相对路径向上取）：

```vox
using Code;

from ..GameNode using GameNode, spawn;   // 上一级目录的 GameNode.v
from .. using boot;                      // 上一级目录这个包

GameNode n = new GameNode();
n.update();
spawn(n);
boot();
```

`game/main.v`（同目录，用 `.` 当前目录）：

```vox
using Code;

from .GameNode using GameNode;   // 当前目录的 GameNode.v
from .Bird using Bird;

GameNode root = new GameNode();
Bird bird = new Bird();
```

---

## 常见报错

| 报错 | 原因 | 处理 |
|------|------|------|
| `Cannot find module 'xxx'` | 模块路径写错、文件不存在，或路径指向的是 C++ 头文件（`from` 只导入 Vox 模块） | 检查目录结构；`using` 不能用相对路径 |
| `module 'xxx' has no public symbol 'yyy'` | 模块里没有这个 public 符号 | 检查拼写；确认没有被 `private` 修饰 |
| `name 'foo' is defined more than once` | 两个来源有同名符号 | 改名，或改用带前缀的 `using` |

---

## 小结

- `from <路径> using <名字>;`：只导入点名的 public 符号，**无前缀**。
- `from <路径> using *;`：等价于 `using <路径>.*;`。
- 路径可以是点号模块（`window.screen`），也可以是相对路径（`.sub`、`..`、`../..`）。
- `from .. using X` 取的是**上一级包**里的符号；`from ..GameNode using X` 取的是上一级**模块**里的符号。
- 导入是文件级的；`private` 不可导入；重名会在编译期报错。
