# 命令行参数（argparse.v）

`Code.argparse` 是一个类似 Python `argparse` 的命令行解析器：先声明位置参数、选项、开关和子命令，再调用 `parseArgs()` 拿到一个 `Namespace`。帮助文本、`-h` / `--help`、短选项合并、环境变量兜底和嵌套子命令都是内置的。

```vox
using Code;
using Code.argparse;
```

> 调用时使用 `argparse.` 前缀，例如 `argparse.ArgumentParser`、`argparse.Namespace`。

## 1. 最小示例

```vox
using Code;
using Code.argparse;

argparse.ArgumentParser p = new argparse.ArgumentParser("greet", "Say hello");
p.addArgString("name", "who to greet");
p.addFlag("--shout", "-s", "upper-case the greeting");
p.addOptInt("--times", "-n", "how many times", 1);

argparse.Namespace args = p.parseArgs();
if (!args.isDone()) {
    string line = "Hello, " + args.getString("name") + "!";
    if (args.getBool("shout")) { line = line.toUpper(); }

    int n = args.getInt("times");
    for (int i = 0; i < n; i++) { Debug.log(line); }
}
```

运行 `greet Alice -s -n 2` 会打印两行大写问候；不带参数或加 `--help` 时，解析器会打印错误或帮助，并让 `isDone()` 返回 `true`。

## 2. 创建解析器

```vox
argparse.ArgumentParser p1 = new argparse.ArgumentParser("mytool");
argparse.ArgumentParser p2 = new argparse.ArgumentParser("mytool", "Do something useful");
```

| 方法 | 返回 | 说明 |
|---|---|---|
| `prog()` | `string` | usage 中显示的程序名 |
| `description()` | `string` | 帮助中显示的简介 |
| `hasOption(string name)` | `bool` | 某个长名/短名是否已注册 |

每个解析器都会自动注册 `-h` / `--help`，不需要自己添加。

## 3. 位置参数

位置参数按声明顺序，从所有「非选项 token」里依次取值。

| 方法 | 说明 |
|---|---|
| `addArgString / addArgInt / addArgInt64 / addArgDouble(name, help="")` | 必填的字符串 / int / int64 / double |
| `addArgStringOptional / addArgIntOptional / addArgInt64Optional / addArgDoubleOptional(name, help, dft)` | 带默认值的可选位置参数 |
| `addArgStringVariadic / addArgIntVariadic(name, help="")` | 吃掉剩余全部 token 的列表；用 `getList()` 读取 |
| `addArgStringChoices / addArgIntChoices(name, help, choices)` | 必填且取值限定在 `choices` 里 |
| `addArgStringOptionalChoices(name, help, dft, choices)` | 可选、带默认值且限定取值 |

```vox
p.addArgString("input", "input file path");
p.addArgStringOptional("target", "build target", "all");
p.addArgStringVariadic("files", "one or more input files");

FinalList<string> files = args.getList("files");
string target = args.getString("target");
```

- 变长参数会吃掉后面的所有位置 token，只能放在最后。
- 可选位置参数放在必填参数前面会先占掉第一个 token，容易让必填项缺值；按「必填 → 可选 → 变长」声明。
- `choices` 的类型是 `FinalList<string>`，整数也写成 `"1"` / `"2"`。

## 4. 选项与开关

### 4.1 普通选项与开关

| 方法 | 说明 |
|---|---|
| `addOptString(ln, sn="", help="", dft="")` | 字符串选项 |
| `addOptInt(ln, sn="", help="", dft=0)` | `int` 选项 |
| `addOptInt64(ln, sn="", help="", dft=0)` | `int64` 选项 |
| `addOptDouble(ln, sn="", help="", dft=0.0)` | `double` 选项 |
| `addFlag(ln, sn="", help="")` | 布尔开关，不带值 |

```vox
p.addOptString("--output", "-o", "output path", "out.txt");
p.addOptInt("--count", "-c", "repeat count", 1);
p.addOptDouble("--ratio", "-r", "scale ratio", 1.0);
p.addFlag("--verbose", "-v", "verbose output");
```

- 长名 `--output` 会自动成为取值用的目标名 `output`；短名只用于命令行匹配。
- 值可写成 `--name value` 或 `--name=value`。
- 开关只接受裸形式，`--verbose=true` 会报错。

### 4.2 必填、环境变量与值域

| 方法 | 说明 |
|---|---|
| `addOptStringRequired / addOptIntRequired / addOptInt64Required(ln, sn="", help="")` | 缺失时报错 |
| `addOptStringEnv / addOptIntEnv / addOptInt64Env(ln, sn, help, dft, envVar)` | 命令行 > 环境变量 > 默认值 |
| `addOptStringChoices(ln, sn, help, dft, choices)` | 字符串选项，限定取值 |
| `addOptIntChoices(ln, sn, help, dft, choices)` | 整数选项，限定取值（列表写字符串） |

```vox
p.addOptStringRequired("--api-key", "-k", "API key (required)");
p.addOptIntEnv("--port", "-p", "listen port", 8080, "MY_PORT");
p.addOptStringChoices("--level", "-l", "log level", "info",
                      ["debug", "info", "warn", "error"]);
```

- 环境变量为空字符串时视为未设置。
- **环境变量不做类型和 choices 校验**：它直接进入 `Namespace`，`getInt()` 转不动时会抛 `TypeException`。
- `choices` 的默认值不会被检查，建议自己保证合法。

### 4.3 可重复选项

| 方法 | 说明 |
|---|---|
| `addOptStringAppend / addOptIntAppend / addOptInt64Append / addOptDoubleAppend(ln, sn="", help="")` | 每出现一次追加一个值 |

```vox
p.addOptStringAppend("--file", "-f", "input file (repeatable)");
// 命令行：tool -f a.txt -f b.txt
FinalList<string> files = args.getList("file");
```

可重复选项必须用 `getList()` 读取；用 `getString()` 只会得到 `""`。

### 4.4 短选项合并与 `--`

```vox
// -v 是开关，-c 需要值
// -vc3  →  -v -c 3
// -vn2  →  -v -n 2
```

解析器从第二个字符开始逐个识别短选项；遇到需要值的选项时，把该 token 剩余部分当作它的值。因此 `-cv` 在 `-c` 需要值时会变成 `-c v`，而不是 `-c -v`。以 `-` 开头且第二个字符是数字的 token（如 `-5`）不会被当作选项。单独的 `--` 表示后面的 token 都按位置参数处理，适合传入以 `-` 开头的文件名。

### 4.5 互斥组

```vox
p.addFlag("--json", "", "JSON output");
p.addFlag("--yaml", "", "YAML output");
p.addFlag("--text", "", "text output");
p.addMutuallyExclusive(["--json", "--yaml", "--text"]);          // 最多一个
// p.addMutuallyExclusiveRequired(["--host", "--port"]);        // 必须且只能一个
```

| 方法 | 说明 |
|---|---|
| `addMutuallyExclusive(FinalList<string> longNames)` | 这些已注册选项在命令行中最多出现一个；返回组编号 |
| `addMutuallyExclusiveRequired(FinalList<string> longNames)` | 这些已注册选项中必须且只能出现一个 |

- 组的成员用已注册的长选项名指定；未知名字、少于两个不同选项、或同一选项加入多个组会抛 `ValueException`。
- 只统计**命令行显式提供**的选项；环境变量和默认值不会触发互斥检查，也不会满足 required 组。
- 冲突时打印 `error: argument ... not allowed with argument ...` 并把 `isDone()` 设为 `true`；required 组一个都没有时也会报错（不会抛异常）。
- 同一个选项在命令行重复出现不算两个不同成员。
- `helpText()` 会列出每个互斥组和 `(required)` 标记。

## 5. 子命令

```vox
argparse.ArgumentParser addCmd = new argparse.ArgumentParser("add", "add a remote");
addCmd.addArgString("name", "remote name");
addCmd.addArgString("url",  "remote url");

argparse.ArgumentParser remoteCmd = new argparse.ArgumentParser("remote", "manage remotes");
remoteCmd.addSubparser("add", addCmd);

argparse.ArgumentParser git = new argparse.ArgumentParser("git", "A tiny git");
git.addSubparser("remote", remoteCmd);

argparse.Namespace args = git.parseArgs();
if (!args.isDone() && args.hasSubcommand()) {
    argparse.Namespace sub = args.getSubArgs();
    if (sub.getSubcommand() == "add") {
        argparse.Namespace leaf = sub.getSubArgs();
        Debug.log(leaf.getString("name"));
    }
}
```

| 方法 | 返回 | 说明 |
|---|---|---|
| `addSubparser(string name, ArgumentParser sub)` | — | 注册一个子命令 |
| `hasSubparsers()` | `bool` | 是否注册过子命令 |
| `getSubcommand()` | `string` | 选中的子命令名，没有时返回 `""` |
| `hasSubcommand()` | `bool` | 是否选中了子命令 |
| `getSubArgs()` | `Namespace` | 子命令的解析结果，没有时返回空 `Namespace` |

- 子命令名之前的 token 由父解析器处理，之后的全部交给子解析器；支持多层嵌套。
- 注册子命令后，父级就不要再依赖普通位置参数：第一个非选项 token 会被当作子命令名，不认识就直接报错。
- 子命令打印帮助或报错时，父级的 `isDone()` 也会变成 `true`。

## 6. 解析与帮助

| 方法 | 返回 | 说明 |
|---|---|---|
| `parseArgs()` | `Namespace` | 解析进程参数（`vox_arg_list()`） |
| `parseArgs(FinalList<string> argv)` | `Namespace` | 解析给定 token 列表，不含程序名 |
| `helpText()` | `string` | 生成 usage 和帮助文本 |

```vox
argparse.Namespace args = p.parseArgs();
if (args.isDone()) {
    // 已经打印了帮助或错误，直接结束
}

// 测试时可以自己传参数
argparse.Namespace testArgs = p.parseArgs(["--count", "3", "input.txt"]);
```

- 解析顺序大致是：填默认值/环境变量 → 定位子命令 → 展开短选项 → 解析选项 → 处理 help → 分配位置参数 → 检查必填项 → 派发子命令。
- 错误不会抛异常：会向 stderr 打印 `error: ...` 和帮助文本，然后返回一个 `isDone()` 为 `true` 的空结果。
- `-h` / `--help` 会把帮助打印到标准输出，并标记 `isDone()`。
- `helpText()` 可以在任何时候调用，用来自己控制帮助的显示方式。

## 7. `argparse.Namespace`

解析结果按目标名（长名去掉 `--`，或位置参数名）取值。

| 方法 | 返回 | 缺失时 |
|---|---|---|
| `has(string dest)` | `bool` | `false` |
| `getString(string dest)` | `string` | `""` |
| `getInt(string dest)` | `int` | `0` |
| `getInt64(string dest)` | `int64` | `0` |
| `getDouble(string dest)` | `double` | `0.0` |
| `getBool(string dest)` | `bool` | `false` |
| `getList(string dest)` | `FinalList<string>` | 空列表 |
| `keys()` | `FinalList<string>` | 当前有标量值的目标名 |
| `isDone()` | `bool` | 是否已打印帮助或报错 |

- 普通选项即使没在命令行出现，也会被填入默认值；所以 `has()` 通常为 `true`，**不能**用它判断「用户是否显式传了某个选项」。需要区分时请使用哨兵默认值（如 `""` 或 `-1`）。
- `keys()` 只列出标量值；只通过 `append` 收集的列表不会出现在里面。`isDone()` 为 `true` 时，列表里还可能包含内部标记 `__exit__`。
- 对不存在的目标调用 `getInt()` 返回 0；如果目标存在但内容不是合法数字（例如环境变量兜底），转换会抛 `TypeException`。

## 8. 顶层辅助函数

| 函数 | 返回 | 说明 |
|---|---|---|
| `rawArgs()` | `FinalList<string>` | 原始进程参数，不含程序名 |
| `programName()` | `string` | 进程启动时的程序名 |
| `rawArgCount()` | `int` | 原始参数个数，不含程序名 |

不需要完整解析器时，可以用它们自己做简单的参数处理。

## 9. 说明与限制

- **报错不抛异常**：所有解析错误都通过 stderr + `isDone()` 表达；忘记检查 `isDone()` 会继续用空结果。
- **自动帮助**：每个解析器都自带 `-h` / `--help`，不要重复注册同名选项。
- **环境变量不校验**：`*Env` 的值绕过类型和 `choices` 检查，读出来后要自己验证。
- **没有 double 的 required / env / choices 变体**：需要时用字符串选项接收，再自行转换。
- **默认值会掩盖「是否提供」**：`has()` 对带默认值的选项总是成立；需要区分时用哨兵默认值。
- **位置参数与子命令不要混用**：注册子命令后，父级的位置参数基本用不上。
- **短选项合并的边界**：`-cv` 在 `-c` 需要值时是 `-c v`；只有连续开关才会拆成多个开关。
- **帮助排版固定**：名字列超过 22 个字符会自动换行缩进；没有自定义换行宽度或分组标题的接口。
- **只支持长短名**：没有别名列表、否定开关、自定义参数/标题组等高级功能；互斥组由 `addMutuallyExclusive` / `addMutuallyExclusiveRequired` 提供。
