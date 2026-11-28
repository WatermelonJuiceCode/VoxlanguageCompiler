# 路径工具（pathlib/_init_.v）

`Code.pathlib` 和 `Code.path` 提供同一套路径处理函数：分隔符转换、绝对路径判断、规范化、拼接、拆分，以及取文件名 / 扩展名 / 父目录；同样附带一个 `Path` 包装类。两个模块的公开 API 完全一致，只是导入名不同，按项目习惯选一个即可。

```vox
using Code;
using Code.pathlib;
```

## 1. 最小示例

```vox
using Code;
using Code.pathlib;

string dirName = "demo_output";
pathlib.Path base = new pathlib.Path(dirName);
pathlib.Path file = base.join("hello.txt");

File parentDir = new File(file.parent());
if (!parentDir.isExists()) {
    parentDir.createDirs();
}

File target = new File(file.raw());
target.write("hello from pathlib");
Debug.log("file:", file.raw());          // demo_output/hello.txt
Debug.log("exists:", string(file.exists()));
```

## 2. 函数一览

### 2.1 分隔符与规范化

| 函数 | 返回 | 说明 |
|---|---|---|
| `separator()` | `string` | 当前平台的分隔符：Windows 为 `\`，类 Unix 为 `/` |
| `toUnix(string p)` | `string` | 把 `\` 全部换成 `/` |
| `toPlatform(string p)` | `string` | 把 `/` 换成平台分隔符 |
| `isAbsolute(string p)` | `bool` | 是否以 `/`、`\` 开头或带盘符 |
| `normalize(string p)` | `string` | 统一为 `/`、去掉 `.`、折叠 `..` |

```vox
pathlib.normalize("C:\\Temp\\..\\Windows\\.");   // C:/Windows
pathlib.normalize("");                           // .
pathlib.toPlatform("a/b/c.txt");                 // Windows 上为 a\b\c.txt
```

`normalize` 的输出固定使用 `/`；需要平台风格时再调用 `toPlatform`。

| 输入 | `normalize` 结果 |
|---|---|
| `""` | `.` |
| `"a/./b"` | `a/b` |
| `"a/b/../c"` | `a/c` |
| `"../a"`（相对路径） | `../a` |
| `"/a/../../b"` | `/b` |
| `"C:\\a\\..\\b"` | `C:/b` |

### 2.2 拼接、拆分与提取

| 函数 | 返回 | 说明 |
|---|---|---|
| `join(string a, string b)` | `string` | 拼接并规范化；`b` 为绝对路径时以 `b` 为准 |
| `joinAll(FinalList<string> parts)` | `string` | 依次拼接多段 |
| `split(string p)` | `FinalList<string>` | 拆成各段；绝对路径保留开头的 `/` |
| `basename(string p)` | `string` | 最后一段（文件名） |
| `dirname(string p)` | `string` | 父目录；没有时返回 `.` |
| `extension(string p)` | `string` | 扩展名（带点）；没有时返回 `""` |
| `stem(string p)` | `string` | 去掉扩展名的文件名 |

```vox
pathlib.join("assets", "images/../logo.png");   // assets/logo.png
pathlib.join("a", "C:/b");                      // C:/b
pathlib.joinAll(["a", "b", "c.txt"]);           // a/b/c.txt

pathlib.basename("/a/b/c.txt");                 // c.txt
pathlib.dirname("c.txt");                       // .
pathlib.extension("archive.tar.gz");            // .gz
pathlib.stem("archive.tar.gz");                 // archive.tar
pathlib.split("/a/b");                          // ["/", "a", "b"]
```

行为细节与 `Code.path` 完全相同：

- 扩展名取最后一个点之后的部分（`archive.tar.gz` → `.gz`）。
- 隐藏文件 `.gitignore` 没有扩展名，返回 `""`。
- `split("C:/a/b")` 得到 `["/", "C:", "a", "b"]`，盘符是一个普通段。
- `join` 的第二个参数为绝对路径时整体替换，而不是追加。

## 3. `pathlib.Path` 类

```vox
pathlib.Path p = new pathlib.Path("docs/guide/intro.md");
Debug.log(p.name());       // intro.md
Debug.log(p.parent());     // docs/guide
Debug.log(p.ext());        // .md
Debug.log(p.stem());       // intro
```

| 成员 | 返回 | 说明 |
|---|---|---|
| `new Path(string s)` | `Path` | 用路径字符串创建对象 |
| `raw()` | `string` | 原样保存的路径 |
| `name()` | `string` | 最后一段（文件名） |
| `parent()` | `string` | 父目录，没有时返回 `.` |
| `ext()` | `string` | 扩展名（带点） |
| `stem()` | `string` | 去掉扩展名的文件名 |
| `isAbsolute()` | `bool` | 是否绝对路径 |
| `join(string child)` | `Path` | 拼接后的新 `Path` |
| `normalize()` | `Path` | 规范化后的新 `Path` |
| `toPlatform()` | `Path` | 平台分隔符的新 `Path` |
| `toUnix()` | `Path` | 使用 `/` 的新 `Path` |
| `exists()` | `bool` | 磁盘上是否存在 |
| `isFile()` | `bool` | 是否普通文件 |
| `isDir()` | `bool` | 是否目录 |
| `_string_()` | `string` | 打印或拼接时返回 `raw()` |

`join` / `normalize` / `toPlatform` / `toUnix` 都返回新对象，不会改动原 `Path`。`exists()`、`isFile()`、`isDir()` 内部通过 `Code.File` 查询，所以打包进 exe 的资源也会被 `exists()` 视为存在。

```vox
pathlib.Path dir = new pathlib.Path("assets").join("images");
Debug.log(dir.normalize().toPlatform().raw());
```

## 4. 注意事项

1. **`pathlib` 与 `path` 是重复实现**：两者的函数、`Path` 类、行为都一致，区别只有模块名。不要为了“多一个命名空间”同时导入两个模块；如果确实都要用，请写 `path.Path` / `pathlib.Path` 和 `path.join` / `pathlib.join` 来区分。
2. **返回的是 `/` 风格路径**：`normalize`、`join` 不会自动适应 Windows 的反斜杠，交给外部程序前先 `toPlatform`。
3. **`dirname` 对单段路径返回 `.`**：`dirname("c.txt")` 是 `.`；`dirname("/")` 也是 `.`，`dirname("/a")` 才是 `/`。
4. **`normalize` 不查磁盘**：它只折叠字符串，不验证目录是否存在。
5. **`split` 会把盘符当普通段**：需要按盘符解析时请自己处理第一段。
6. **路径函数都返回新字符串**：原字符串不会改变；`Path` 的方法同样不修改对象。
