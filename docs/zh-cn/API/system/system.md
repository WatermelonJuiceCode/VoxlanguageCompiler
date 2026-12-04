# 系统接口（system/_init_.v）

`Code.system` 把常用的操作系统能力收进一个模块：执行命令、读写环境变量、获取进程与命令行参数、查询机器信息、读取时间与休眠、操作文件系统，以及标准输入输出。所有函数都是同步的，出错时多数返回 `false` / `-1` / 空串，而不是抛异常。

```vox
using Code;
using Code.system;
```

## 1. 最小示例

```vox
using Code;
using Code.system;

Debug.log("os:", system.getSystemType());
Debug.log("arch:", system.getArchitecture());
Debug.log("cpus:", string(system.getCpuCount()));
Debug.log("cwd:", system.getCwd());
Debug.log("sep:", system.systemSep);

system.setEnv("VOX_DEMO", "1");
Debug.log("env:", system.getEnv("VOX_DEMO"));
system.unsetEnv("VOX_DEMO");

int64 t0 = system.monotonicMillis();
system.sleepMs(10);
Debug.log("elapsed:", string(system.monotonicMillis() - t0), "ms");

system.createDirs("demo_dir/sub");
Debug.log("is dir:", string(system.isDirectory("demo_dir/sub")));
system.removeAll("demo_dir");
```

## 2. 平台常量

| 常量 | 类型 | 说明 |
|---|---|---|
| `system.systemSep` | `string` | 路径分隔符：`\` 或 `/` |
| `system.systemPathsep` | `string` | 环境变量列表（如 `PATH`）的分隔符：`;` 或 `:` |
| `system.systemLinesep` | `string` | 平台换行符：`\n` 或 `\r\n` |
| `system.systemName` | `string` | 操作系统族名：`posix` 或 `nt` |

这些常量在模块加载时求值，之后不会变化。

## 3. 环境变量与工作目录

| 函数 | 返回 | 说明 |
|---|---|---|
| `getEnv(string key)` | `string` | 读取环境变量；不存在时返回 `""` |
| `setEnv(string key, string value)` | `void` | 设置环境变量 |
| `hasEnv(string key)` | `bool` | 变量是否存在 |
| `unsetEnv(string key)` | `void` | 删除环境变量 |
| `appendEnv(string name, string value, string sep = "")` | `void` | 追加到变量末尾；已存在则不重复添加；`sep` 默认用系统 PATH 分隔符 |
| `prependEnv(string name, string value, string sep = "")` | `void` | 插到变量最前面；已存在则不重复 |
| `addEnv(string name, string value, string sep = "")` | `void` | `appendEnv` 的别名 |
| `removeEnv(string name)` | `void` | `unsetEnv` 的别名 |
| `expandEnv(string text)` | `string` | 展开 `%VAR%`、`$VAR`、`${VAR}` 占位符 |
| `getAllEnv()` | `Dict<string, string>` | 当前全部环境变量 |
| `getCwd()` | `string` | 当前工作目录的绝对路径 |
| `chdir(string path)` | `bool` | 切换工作目录，成功返回 `true` |

```vox
string home = system.getEnv("HOME");
if (home == "") {
    home = system.getHomeDir();
}
Debug.log("home:", home);
Debug.log("expanded:", system.expandEnv("%APPDATA%/MyApp"));   // Windows 示例
```

`setEnv` / `unsetEnv` / `chdir` 影响的是**整个进程**：之后所有相对路径都会按新的工作目录解析。

## 4. 进程与命令行

| 函数 | 返回 | 说明 |
|---|---|---|
| `runCommand(string command)` | `string` | 执行 shell 命令，返回它写到 stdout 的内容 |
| `runCommandExitCode(string command)` | `int` | 执行命令、丢弃输出，返回退出码（0 通常表示成功） |
| `getPid()` | `int` | 当前进程 ID |
| `getParentPid()` | `int` | 父进程 ID |
| `getArgs()` | `FinalList<string>` | 命令行参数，不包含程序自身路径 |
| `getArgCount()` | `int` | 参数个数，不包含程序自身 |
| `getProgramName()` | `string` | 启动时的 `argv[0]`，可能是相对路径 |
| `exit(int code)` | `void` | 立即结束进程，`0` 通常表示成功 |

```vox
int code = system.runCommandExitCode("git --version");
if (code != 0) {
    Debug.log("git 不可用");
}

foreach (string arg; arg in system.getArgs()) {
    Debug.log("arg:", arg);
}
```

使用 `runCommand` 时要注意：

- 它只捕获 **stdout**，stderr 不会进入返回值；需要合并错误输出时请自己加 `2>&1`。
- 命令通过系统 shell 执行（Windows 为 `cmd`，类 Unix 为 `/bin/sh`），换行、引号和通配符规则随平台变化。
- 不要把未转义的用户输入直接拼进命令，否则会有命令注入风险。
- `runCommandExitCode` 会把输出重定向到空设备，只留退出码。

## 5. 系统信息

| 函数 | 返回 | 说明 |
|---|---|---|
| `getSystemType()` | `string` | `windows` / `linux` / `macos` / `android` / `ios`（未知时 `unknown`） |
| `getArchitecture()` | `string` | `x86_64` / `x86` / `arm64` / `arm` / `unknown` |
| `is64Bit()` | `bool` | 当前进程是否 64 位 |
| `getCpuCount()` | `int` | 逻辑 CPU 核心数 |
| `getPageSize()` | `int` | 内存页大小（字节） |
| `getTotalMemory()` | `int64` | 物理内存总量（字节） |
| `getAvailableMemory()` | `int64` | 当前可用物理内存（字节） |
| `getUsedMemory()` | `int64` | 已用内存，等于总量减可用量；读不到时为 `0` |
| `getUptimeMs()` | `int64` | 系统已运行时间（毫秒） |
| `getBootTimeMs()` | `int64` | 系统启动时间（Unix 毫秒时间戳）；读不到时为 `0` |
| `getHostName()` | `string` | 计算机名 |
| `getUserName()` | `string` | 当前用户名 |
| `getHomeDir()` | `string` | 用户主目录 |
| `getConfigDir()` | `string` | 用户配置目录：Windows 用 `%APPDATA%`，类 Unix 用 `$XDG_CONFIG_HOME` 或 `~/.config` |
| `getTempDir()` | `string` | 系统临时目录 |
| `urandom(int size)` | `int[]` | 生成 `size` 字节的加密安全随机数据 |
| `getScreenWidth()` | `int` | 主显示器宽度（像素） |
| `getScreenHeight()` | `int` | 主显示器高度（像素） |
| `getScreenWorkWidth()` | `int` | 可用桌面宽度（不含任务栏） |
| `getScreenWorkHeight()` | `int` | 可用桌面高度（不含任务栏） |
| `getScreenCount()` | `int` | 已连接显示器数量 |
| `getScreenScale()` | `double` | 主显示器缩放比例（1.0 = 96 DPI） |

```vox
int64 total = system.getTotalMemory();
int64 free  = system.getAvailableMemory();
Debug.log("mem:", string(system.getUsedMemory()), "/", string(total), "bytes");
```

## 6. 时间与休眠

| 函数 | 返回 | 说明 |
|---|---|---|
| `nowMillis()` | `int64` | 当前 Unix 时间戳（毫秒） |
| `nowMicros()` | `int64` | 当前 Unix 时间戳（微秒） |
| `nowNanos()` | `int64` | 当前 Unix 时间戳（纳秒） |
| `monotonicMillis()` | `int64` | 单调时钟（毫秒） |
| `monotonicNanos()` | `int64` | 单调时钟（纳秒） |
| `sleepMs(int ms)` | `void` | 休眠指定毫秒 |
| `sleepMicros(int us)` | `void` | 休眠指定微秒 |

测量耗时请用 `monotonicMillis` / `monotonicNanos`：它们只增不减，不受系统时间校准影响。`nowMillis` 等是墙上时钟，可能因为对时或时区调整而跳变。

```vox
int64 start = system.monotonicNanos();
// ... 工作 ...
Debug.log("cost:", string((system.monotonicNanos() - start) / 1000000), "ms");
```

`sleepMs` / `sleepMicros` 会阻塞当前线程，不会让出执行权给其他 Vox 任务；在 UI 或异步代码里长时间休眠可能造成卡顿。

## 7. 文件系统

| 函数 | 返回 | 说明 |
|---|---|---|
| `pathExists(string path)` | `bool` | 路径是否存在（文件、目录、链接都算） |
| `isFile(string path)` | `bool` | 是否普通文件 |
| `isDirectory(string path)` | `bool` | 是否目录 |
| `createDir(string path)` | `bool` | 创建单层目录，父目录必须存在 |
| `createDirs(string path)` | `bool` | 递归创建目录，相当于 `mkdir -p` |
| `removeFile(string path)` | `bool` | 删除普通文件 |
| `removeDir(string path)` | `bool` | 删除**空**目录 |
| `removeAll(string path)` | `bool` | 递归删除文件或目录 |
| `renamePath(string from, string to)` | `bool` | 重命名 / 移动 |
| `copyFile(string from, string to, bool overwrite = true)` | `bool` | 复制文件；`overwrite=false` 时目标存在则失败 |
| `copyDir(string from, string to)` | `bool` | 递归复制目录 |
| `fileSize(string path)` | `int64` | 文件大小（字节）；失败返回 `-1` |
| `listDir(string path)` | `List<string>` | 列出目录内容，返回完整路径 |
| `listDirRecursive(string path)` | `List<string>` | 递归列出所有条目，返回完整路径 |
| `absolutePath(string path)` | `string` | 绝对路径，不解析符号链接 |
| `canonicalPath(string path)` | `string` | 规范路径，解析符号链接并去掉 `.` / `..` |
| `joinPath(string a, string b)` | `string` | 拼接两段路径 |
| `joinPath(string a, string b, string c)` | `string` | 拼接三段路径 |
| `joinPath(string a, string b, string c, string d)` | `string` | 拼接四段路径 |
| `parentPath(string path)` | `string` | 父目录 |
| `fileName(string path)` | `string` | 文件名（含扩展名） |
| `fileExtension(string path)` | `string` | 扩展名（带点），没有时返回 `""` |
| `fileStem(string path)` | `string` | 去掉扩展名的文件名 |

```vox
foreach (string entry; entry in system.listDir(".")) {
    Debug.log(entry);
}
int64 bytes = system.fileSize("data.bin");
```

这些函数都返回 `bool` 表示成功与否，**不会抛异常**；失败时静默返回 `false` 或 `-1`，关键操作请检查返回值。`removeAll` 是递归删除，调用前务必确认路径。

## 8. 文件描述符

| 函数 | 说明 |
|---|---|
| `openFile(string path, int flags = 0)` | 打开文件并返回描述符；`0`=只读，`1`=写，`2`=读写 |
| `readFd(int fd, int size)` | 从描述符读取最多 `size` 字节，返回字符串 |
| `closeFile(int fd)` | 关闭描述符 |

```vox
int fd = system.openFile("data.bin", 0);
if (fd >= 0) {
    string chunk = system.readFd(fd, 4096);
    Debug.log("read:", string(chunk.size()), "bytes");
    system.closeFile(fd);
}
```

这是一组低层接口：只提供了读，没有对应的写函数。日常读写文件请优先用 `Code.File`（`readBytes` / `write` 等），这里的描述符主要用于特殊场景。打开后一定要 `closeFile`。

## 9. 标准输入输出

| 函数 | 说明 |
|---|---|
| `writeStdout(string text)` | 写到 stdout，并立即 flush |
| `writeStderr(string text)` | 写到 stderr，并立即 flush |
| `readLine(string prompt = "")` | 先输出提示，再从 stdin 读一行 |

```vox
string name = system.readLine("请输入名字：");
system.writeStdout("你好，" + name + "\n");
```

`readLine` 会阻塞到用户按下回车（或输入结束）；在没有交互终端的程序里不要调用它。`writeStdout` / `writeStderr` 不会自动补换行。

## 10. 注意事项

1. **一律加 `system.` 前缀**：`isFile`、`copyFile`、`getEnv` 这类名字很容易和其他模块冲突，导入后请用 `system.xxx` 调用。
2. **`chdir` 是进程级副作用**：切换后 `Code.File` 的相对路径也会跟着变；库代码里尽量不要调用它。
3. **时间基准要选对**：测耗时用 `monotonicMillis`，显示日期用 `nowMillis`。
4. **`exit` 立即终止**：不会等待未完成的工作；需要保存数据时先保存再退出。
5. **文件系统函数失败不报错**：返回 `false`、`-1` 或空列表，排查问题时可以先用 `pathExists` 确认路径。
6. **`removeAll` 很危险**：路径拼错会删掉整个目录；建议先打印或断言目标路径。
7. **`runCommand` 与平台相关**：命令语法、引号、换行、可用工具都取决于系统；跨平台脚本请分别测试，或尽量用标准库完成同样的事。
8. **`sleep` 会阻塞**：需要定时或并发时，考虑 `Code.asyncio` / `Code.thread` 等模块，而不是在主循环里长时间休眠。
9. **`getArgs` 不含程序路径**：需要程序自身路径时用 `Code.exePath()` 或 `getProgramName()`。
