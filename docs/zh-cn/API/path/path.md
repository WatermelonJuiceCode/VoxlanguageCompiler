# 路径工具（path/_init_.v）

`Code.path` 提供一组处理文件路径的纯字符串函数：统一分隔符、判断绝对路径、清理 `.` / `..`、拼接、拆分，以及取文件名、扩展名和父目录。另外还有一个 `Path` 小类，把同样的操作包装成方法。无论 Windows 的反斜杠还是类 Unix 的斜杠，传进来都能处理。

```vox
using Code;
using Code.path;
```

## 1. 最小示例

```vox
using Code;
using Code.path;

Debug.log("join:", path.join("assets", "images/../logo.png"));  // assets/logo.png
Debug.log("base:", path.basename("/a/b/c.txt"));                // c.txt
Debug.log("dir:", path.dirname("/a/b/c.txt"));                  // /a/b
Debug.log("ext:", path.extension("archive.tar.gz"));            // .gz
Debug.log("stem:", path.stem("archive.tar.gz"));                // archive.tar

path.Path p = new path.Path("docs/guide/intro.md");
Debug.log(p.name(), p.ext(), p.parent());                       // intro.md .md docs/guide
Debug.log("child:", p.join("images").raw());                    // docs/guide/intro.md/images
```

## 2. 分隔符与规范化

| 函数 | 返回 | 说明 |
|---|---|---|
| `separator()` | `string` | 当前平台的路径分隔符：Windows 是 `\`，类 Unix 是 `/` |
| `toUnix(string p)` | `string` | 把反斜杠全部换成 `/` |
| `toPlatform(string p)` | `string` | 把 `/` 换成当前平台的分隔符 |
| `isAbsolute(string p)` | `bool` | 是否以 `/`、`\` 开头，或带盘符（如 `C:`） |
| `normalize(string p)` | `string` | 统一成 `/`，去掉 `.` 段，尽量折叠 `..` |

```vox
path.normalize("C:\\Temp\\..\\Windows\\.");   // C:/Windows
path.normalize("");                           // .
path.toPlatform("a/b/c.txt");                 // Windows 上为 a\b\c.txt
```

`normalize` 的输出**始终使用 `/`**，不会自动变成平台风格；需要平台分隔符时再调用 `toPlatform`。这也是模块内部的统一表示方式，其余函数（`join`、`split`、`basename` 等）都按 `/` 工作。

常见输入输出：

| 输入 | `normalize` 结果 |
|---|---|
| `""` | `.` |
| `"a/./b"` | `a/b` |
| `"a/b/../c"` | `a/c` |
| `"../a"`（相对路径） | `../a` |
| `"/a/../../b"` | `/b` |
| `"C:\\a\\..\\b"` | `C:/b` |

## 3. 拼接与拆分

| 函数 | 返回 | 说明 |
|---|---|---|
| `join(string a, string b)` | `string` | 拼接两段并规范化；`b` 是绝对路径时直接以 `b` 为准 |
| `joinAll(FinalList<string> parts)` | `string` | 从左到右依次拼接多段 |
| `split(string p)` | `FinalList<string>` | 拆成各段；绝对路径会保留开头的 `/` |
| `basename(string p)` | `string` | 最后一段（文件名） |
| `dirname(string p)` | `string` | 父目录；没有父目录时返回 `.` |
| `extension(string p)` | `string` | 扩展名（带点）；没有时返回 `""` |
| `stem(string p)` | `string` | 去掉扩展名的文件名 |

```vox
path.join("assets", "images/../logo.png");   // assets/logo.png
path.join("a", "C:/b");                      // C:/b（绝对路径获胜）
path.joinAll(["a", "b", "c.txt"]);           // a/b/c.txt

path.basename("/a/b/c.txt");                 // c.txt
path.basename("/");                          // ""（空串）
path.dirname("c.txt");                       // .
path.split("a/b");                           // ["a", "b"]
path.split("/a/b");                          // ["/", "a", "b"]
```

几个容易踩的细节：

- **扩展名取最后一个点之后的部分**：`archive.tar.gz` 的扩展名是 `.gz`，`stem` 是 `archive.tar`。
- **隐藏文件没有扩展名**：`extension(".gitignore")` 返回 `""`，因为点在第一个字符。
- **`split` 不专门识别盘符**：它先把 `\` 换成 `/` 再切分。`split("C:/a/b")` 得到 `["/", "C:", "a", "b"]`，盘符会作为一个普通段出现。
- **`join` 的 `b` 是绝对路径时整体替换**：不是“把 `b` 接到 `a` 后面”。
- 所有函数都返回新字符串，不修改传入的路径。

**常见组合**：给配置文件生成同目录下的备份名。

```vox
string config = path.join(exeDir(), "config/app.ini");
string dir = path.dirname(config);          // <exe目录>/config
string name = path.stem(config);            // app
string backup = path.join(dir, name + ".bak");
Debug.log(backup);
```

### 3.1 文件系统 glob

```vox
List<string> txt = path.globPaths("assets", "**/*.txt");
path.Path dir = new path.Path("assets");
List<string> md = dir.glob("docs/*.md");
```

| 函数 / 方法 | 返回 | 说明 |
|---|---|---|
| `globPaths(string root, string pattern)` | `List<string>` | 在 root 下按相对 glob 查找，返回规范化 `/` 风格绝对路径 |
| `Path.glob(string pattern)` | `List<string>` | 等价于 `globPaths(this.raw(), pattern)` |

- 支持段内 `*`、`?`（一个字节）和跨段 `**`（零个或多个目录段）。
- 模式相对于 root；`**/*.txt` 匹配递归 txt，`sub/**/*.txt` 匹配 sub 下任意深度。
- 返回绝对规范路径，顺序不保证；通过 `Code.system.listDirRecursive` 遍历真实磁盘条目，打包资源不参与。

## 4. `path.Path` 类

`Path` 只是包住一个路径字符串，方法名更短一些：

```vox
path.Path p = new path.Path("docs/guide/intro.md");
Debug.log(p.name());          // intro.md
Debug.log(p.parent());        // docs/guide
Debug.log(p.ext());           // .md
Debug.log(p.stem());          // intro
Debug.log(string(p));         // docs/guide/intro.md
```

| 成员 | 返回 | 说明 |
|---|---|---|
| `new Path(string s)` | `Path` | 用 `s` 创建对象 |
| `raw()` | `string` | 原样保存的路径 |
| `name()` | `string` | 最后一段（文件名） |
| `parent()` | `string` | 父目录，没有时返回 `.` |
| `ext()` | `string` | 扩展名（带点） |
| `stem()` | `string` | 去掉扩展名的文件名 |
| `isAbsolute()` | `bool` | 是否绝对路径 |
| `join(string child)` | `Path` | 拼接后返回**新** `Path` |
| `normalize()` | `Path` | 规范化后的新 `Path` |
| `toPlatform()` | `Path` | 使用平台分隔符的新 `Path` |
| `toUnix()` | `Path` | 使用 `/` 的新 `Path` |
| `exists()` | `bool` | 磁盘上是否存在 |
| `isFile()` | `bool` | 是否普通文件 |
| `isDir()` | `bool` | 是否目录 |
| `glob(string pattern)` | `List<string>` | 在本路径下按相对 glob 查找，返回规范化绝对 `/` 路径 |
| `_string_()` | `string` | 打印或拼接时返回 `raw()` |

`join` / `normalize` / `toPlatform` / `toUnix` **不会修改原对象**，每次都返回新的 `Path`；需要保留结果时记得接住返回值。`exists()`、`isFile()`、`isDir()` 内部会用 `Code.File` 检查，因此打包进 exe 的资源也会被 `exists()` 视为存在。

## 5. 注意事项

1. **输出风格统一为 `/`**：`normalize`、`join` 等方法返回的都是 Unix 风格；显示给用户或传给只认反斜杠的外部程序前，先 `toPlatform`。
2. **`dirname` 对单段路径返回 `.`**：例如 `dirname("c.txt")` 是 `.`，不是空串；`dirname("/")` 同样是 `.`（因为末尾的 `/` 会先被去掉），而 `dirname("/a")` 才是 `/`。
3. **`normalize` 不会访问磁盘**：它只做字符串折叠，`..` 在绝对路径根部会被丢弃，不会检查目录是否真实存在。
4. **`join` 遇到绝对路径会“重置”**：`join("/a", "/b")` 得到 `/b`。拼接用户输入时要注意这个行为。
5. **`Path` 不缓存磁盘信息**：`exists()` 每次调用都会查询文件系统。
6. **`Code.path` 与 `Code.pathlib` 的 API 相同**：两者都定义 `Path`、`separator` 等同名符号，同时导入时请用 `path.` / `pathlib.` 前缀区分，避免名字冲突。
