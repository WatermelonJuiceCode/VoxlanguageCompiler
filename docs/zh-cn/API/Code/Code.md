# 核心工具箱（Code/_init_.v）

`Code` 是每个 Vox 程序都自带的基础模块：整数区间生成、文件封装、控制台调试输出、可执行文件与源码路径查询，以及几个常用转换。它不依赖第三方库；`File` 既能操作磁盘文件，也能读取打包进 exe 的资源，所以写工具脚本和写发布版程序用的是同一套接口。

```vox
using Code;
```

## 1. 最小示例

```vox
using Code;

File f = new File("demo.txt");
f.write("hello\nvox\n");
f.append("third line\n");

Debug.log("path =", f.path());
foreach (string line; line in f.lines()) {
    Debug.log("  >", line);
}

foreach (int i; i in range(1, 6, 2)) {
    Debug.log("range:", string(i));
}
Debug.log("42 + 1 =", string(stringToInt("42") + 1));
Debug.log("exe dir:", exeDir());

f.remove();
```

## 2. 区间生成

| 函数 | 说明 |
|---|---|
| `range(int startOrN, int end = 0, int step = 1)` | 生成整数序列，返回 `FinalList<int>` |
| `rangeReverse(int start, int end, int step = 1)` | 递减序列，返回 `FinalList<int>` |

`range` 有两种模式：

| 调用 | 结果 |
|---|---|
| `range(5)` | `0, 1, 2, 3, 4` |
| `range(2, 6)` | `2, 3, 4, 5` |
| `range(1, 10, 3)` | `1, 4, 7` |
| `range(6, 1, -2)` | `6, 4, 2`（`end` 不为 0 时负数步长可用） |
| `range(0, 10, 0)` | 空列表 |

`rangeReverse` 从 `start` 往下走，不包含 `end`：

```vox
foreach (int i; i in rangeReverse(5, 0)) {
    Debug.log(i);          // 5 4 3 2 1
}
```

要点：

- **`end == 0` 会被当成单参数模式**。`range(5, 0)` 得到的是 `0..4`，不是空列表；`range(5, 0, -1)` 也返回空列表。要递减请用 `rangeReverse`。
- `step == 0` 直接返回空列表（避免死循环）。
- `rangeReverse` 要求 `step > 0`，否则返回空列表；`start <= end` 时同样为空。
- 两个函数都不会自动判断方向，也不会修改已有列表。

## 3. `File`（文件/目录封装）

```vox
File empty = new File();                    // 空路径占位
File doc = new File("docs/readme.md");      // 默认：相对 .v 源文件目录
File runFile = new File("save.json", true); // true：相对可执行文件运行目录（CWD）
```

`File(path, useExecutionDir=false)`：

| 参数 | 默认 | 说明 |
|---|---|---|
| `path` | — | 文件或目录路径 |
| `useExecutionDir` | `false` | `false` 时相对路径按 `.v` 源文件目录解析；`true` 时保持相对 CWD（运行目录） |

默认模式会作用于 `isExists` / `readAll` / `write` / `create` / `remove` 等**所有**操作；即使文件还不存在，`create()`/`write()` 也会落在源文件目录。若源文件目录在运行机器上不存在（例如已发布的 exe），会自动退回 CWD。

`resolvedPath()` 返回当前模式解析后的真实路径，便于调试。

### 3.1 查询

| 方法 | 返回 | 说明 |
|---|---|---|
| `path()` | `string` | 当前保存的路径（原始写法） |
| `resolvedPath()` | `string` | 按当前模式解析后的真实路径 |
| `isExists()` | `bool` | 是否存在；打包进 exe 的资源也算存在 |
| `isEmpty()` | `bool` | 文件不存在或大小为 0 时为 `true`；目录返回 `false` |
| `isDir()` | `bool` | 是否目录 |
| `isFile()` | `bool` | 是否普通文件 |
| `size()` | `int` | 文件字节数；读取失败返回 `0` |
| `isNull()` | `bool` | 占位标记，当前实现恒为 `false` |
| `_string_()` | `string` | 打印或拼接时自动转成 `path()` |

查询类方法不会抛异常，路径无效时按 `false` / `0` 处理。`size()` 返回 `int`，超过约 2 GB 的文件请改用 `Code.system.fileSize()`（返回 `int64`）。

### 3.2 读取

| 方法 | 返回 | 说明 |
|---|---|---|
| `readAll()` | `string` | 整个文件按 UTF-8 文本读取 |
| `readBytes()` | `List<int>` | 原始字节，处理图片/压缩包等二进制数据 |
| `lines()` | `FinalList<string>` | 按行拆分（行尾的 `\n` 会被去掉） |
| `lineCount()` | `int` | 统计总行数，不把每行都读进列表，适合几万行大文件 |
| `chars()` | `List<char>` | 按字符读取 |

读取类方法在文件打不开时会抛 `FileNotFoundException` / `IOException`；文件不存在时不会静默返回空串。

### 3.3 写入与修改

| 方法 | 说明 |
|---|---|
| `write(string text)` | 覆盖写入；文件不存在时创建 |
| `append(string text)` | 追加到末尾；文件不存在时创建 |
| `writeBytes(List<int> bytes)` | 写入原始字节（每个值按低 8 位处理） |
| `create()` | 创建（或清空）一个空文件 |
| `createDir()` | 创建单层目录，父目录必须已存在 |
| `createDirs()` | 创建目录及所有缺失的父目录，相当于 `mkdir -p` |
| `remove()` | 删除文件或目录；目录会**递归删除** |
| `rename(string newName)` | 重命名或移动 |
| `copyFile(string dest)` | 复制文件；目标已存在时会被覆盖 |
| `copyDir(string dest)` | 递归复制整个目录 |

```vox
File log = new File("logs/app.log");
File logDir = new File("logs");
logDir.createDirs();            // 先建父目录
log.write("started\n");
```

`createDirs()` 创建的是“当前路径”本身，所以不要对 `logs/app.log` 调用它——那样会把 `app.log` 建成目录。想创建父目录，应像上面这样先拿到 `logs` 再调用。

## 4. `Debug`（控制台输出）

`Debug` 的方法全部是静态方法，直接用类名调用：

| 方法 | 说明 |
|---|---|
| `Debug.log(*string texts, *, string sep = " ", string end = "\n")` | 普通输出，写到 stdout |
| `Debug.error(*string texts, *, string sep = " ", string end = "\n")` | 错误输出，写到 stderr |
| `Debug.warning(*string texts, *, string sep = " ", string end = "\n")` | 警告样式 |
| `Debug.suc(*string texts, *, string sep = " ", string end = "\n")` | 成功样式 |
| `Debug.trace(*string texts, *, string sep = " ", string end = "\n")` | 追踪样式 |
| `Debug.vin(string text, ref string variable)` | 打印提示，读入一行到 `variable` |
| `Debug.file(string text, File path)` | 追加文本到文件，不存在则先创建 |

`texts` 是可变参数，按 `sep` 拼接后输出，末尾加上 `end`：

```vox
Debug.log("加载完成：", "3 个文件", "耗时 12 ms");
Debug.error("配置缺失：", "config.ini");
```

`Debug.file()` 不会自动补换行；需要换行请自己传 `"\n"`。`Debug.log()` 默认会补一个换行。

```vox
string name = "";
Debug.vin("请输入名字：", ref name);
Debug.log("你好，", name);
```

## 5. 程序与源码路径

| 函数 | 返回 | 说明 |
|---|---|---|
| `exePath()` | `string` | 当前可执行文件的完整路径 |
| `exeDir()` | `string` | 可执行文件所在目录 |
| `exeName()` | `string` | 可执行文件名（含扩展名） |
| `exeFile()` | `File` | 把可执行文件包装成 `File` |
| `sourcePath()` | `string` | 主程序 `.v` 源文件的绝对路径 |
| `sourceDir()` | `string` | 主程序源文件所在目录 |
| `sourceName()` | `string` | 主程序源文件名 |

这些函数很适合定位“程序旁边的资源”：

```vox
File config = new File(exeDir() + "/config.ini");
```

发布后源码文件可能不再存在，`sourcePath()` 仍会返回编译时记录的主源文件路径，但不要假设它一定可读；随程序分发的资源请用 `exeDir()` 或打包资源接口。

## 6. 常用转换

| 函数 | 说明 |
|---|---|
| `stringToInt(string s, int def = 0)` | 把整段字符串解析成 `int`，失败返回 `def` |

`stringToInt` 的规则很严格：允许开头一个 `-`，其余字符必须全是数字；空串、带空格、带 `+`、带小数点或字母都会直接返回 `def`，不做部分解析。

```vox
stringToInt("42");        // 42
stringToInt("-7");        // -7
stringToInt("12x", -1);   // -1
stringToInt(" 42");       // 0（空格即失败）
```

其他常见转换方式：

- `File` → `string`：用 `path()`，或直接参与字符串拼接（`_string_()`）。
- `string` → `File`：`new File(s)`。
- 文本 ↔ 字节：`readAll()` / `write()` 走文本，`readBytes()` / `writeBytes()` 走二进制；处理图片、压缩包、密文时用后者。

## 7. 注意事项

1. **`range` 没有“自动反向”**：递减请用 `rangeReverse`，且别让 `end` 为 0。
2. **`remove()` 是递归删除**：对目录调用会连同内容一起删掉，路径写错无法恢复。
3. **`createDirs()` 创建的是当前路径**：要建父目录，先对父目录调用它。
4. **读写异常**：查询方法不抛异常；`readAll` / `readBytes` / `lines` / `chars` 打不开文件时会抛异常，批量处理文件时记得判断 `isExists()` 或捕获异常。
5. **打包资源**：`isExists()`、`readAll()`、`readBytes()`、`lines()`、`size()` 对打包资源做了特殊处理；`chars()`、`isDir()`、`isFile()`、`write()` 仍按磁盘路径处理。打包资源的 `size()` 按文本长度计算，二进制资源可能不准。
6. **`isNull()` 目前恒为 `false`**：它只是占位接口；判断“有没有设置路径”请直接看 `path()` 是否为空。
7. **`Debug.file()` 不补换行**，而且每次调用都会打开/关闭文件；高频写日志时建议自己维护 `File` 并调用 `append()`。
8. **路径分隔符**：Vox 的文件接口在 Windows 上也接受 `/`；需要统一处理路径时用 `Code.path` 的 `normalize` / `join`。

## 8. 类运行时反射（2.5.0）
`isHasAttr(obj, attrName)` 在运行时检查对象的真实类，`attrName` 可以是任意 `string`/`any` 表达式，包括变量、参数和循环变量。它检查公开字段和公开方法，并沿继承链包含基类公开成员；私有成员、编译器自动生成的内部方法不算，非类值或空引用返回 `false`。

```vox
Base b = new Derived();
string name = "derivedField";
Debug.log(isHasAttr(b, name)); // true
Debug.log(typeof(b), b is Derived); // Derived true
```

`typeof(obj)` 和类对象的 `is` 判断也使用运行时类类型；`is` 仍要求写类型名，不能使用字符串变量。反射元数据由每个类生成的虚方法 `vox_reflect_has` 和 `any` 的类型擦除回调承载。详见 `docs/zh-cn/2.5.0+ 更新/类反射.md`。

## 9. any 动态反射 API（2.5.0）
- `any newAny(string className, *any args)`：按简单类名动态实例化已注册的具体类；失败返回 null。
- `any.read(string name)`：读取公开字段（支持自定义 read 访问器）；失败返回 null。
- `bool any.write(string name, any value)`：写入公开字段（支持 write 访问器，`const`/只读或类型不兼容返回 false）。
- `any any.call(string name, *any args)`：调用公开方法并返回结果；失败或 void 返回 null。带 `ref`/可变参数的方法暂不支持动态调用。
- `bool any.destroy()`：清空 any 并释放对象（最后一个所有者时执行析构/`_del_`）。

```vox
any box = newAny("Box", 7);
Debug.log(box.read("x"));
box.write("x", 9);
Debug.log(box.call("get"));
box.destroy();
```
