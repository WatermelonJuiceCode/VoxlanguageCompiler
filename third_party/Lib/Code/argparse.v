/-
## argparse (module)
Parse command-line arguments without the pain: declare flags, options and
positionals, then read a friendly Namespace back. Help text, `--help`, short
option bundling and subcommands come along for free 🧩

命令行参数解析器

### 基本用法
```vox
using Code;
using Code.argparse;

argparse.ArgumentParser p = new argparse.ArgumentParser("mytool", "Do something useful");
p.addArgString("input", "input file path");
p.addFlag("--verbose", "-v", "verbose output");

argparse.Namespace args = p.parseArgs();
if (args.isDone()) { return; }
if (args.getBool("verbose")) { ... }
```

### choices（值域限定）
```vox
p.addOptStringChoices("--level", "-l", "log level", "info",
                      ["debug", "info", "warn", "error"]);
p.addOptIntChoices("--count", "-c", "how many", 1, ["1", "2", "3"]);
```

### append（可重复选项）
```vox
p.addOptStringAppend("--file", "-f", "input file (repeatable)");
FinalList<string> files = args.getList("file");
```

命令行：tool -f a.txt -f b.txt

### nargs="+" / 可选位置参数（★ 新增）
```vox
p.addArgStringVariadic("files", "input files (one or more)");
p.addArgStringOptional("target", "build target", "all");

FinalList<string> files = args.getList("files");
string target = args.getString("target");
```

usage: mytool [options] <files>... [target]

### required / env 兜底（★ 新增）
```vox
p.addOptStringRequired("--api-key", "-k", "API key (required)");
p.addOptIntEnv("--port", "-p", "listen port", 8080, "MY_PORT");
```

命令行 > 环境变量 > 默认值

### 短选项合并（★ 新增）
```vox
// 自动支持：-vc3 → -v -c 3
//            -cv    → -c -v
// 无需额外配置
```

### 子命令（含嵌套）
```vox
argparse.ArgumentParser addCmd = new argparse.ArgumentParser("add", "add a remote");
addCmd.addArgString("name", "remote name");
addCmd.addArgString("url",  "remote url");

argparse.ArgumentParser remoteCmd = new argparse.ArgumentParser("remote", "manage remotes");
remoteCmd.addSubparser("add", addCmd);

argparse.ArgumentParser git = new argparse.ArgumentParser("git", "A tiny git");
git.addSubparser("remote", remoteCmd);

argparse.Namespace args = git.parseArgs();
if (args.isDone()) { return; }
if (args.getSubcommand() == "remote") {
    argparse.Namespace sub = args.getSubArgs();
    if (sub.getSubcommand() == "add") {
        argparse.Namespace leaf = sub.getSubArgs();
        Debug.log(leaf.getString("name"));
    }
}
```

### 关键约定
- 每个 parser 自动获得 -h/--help
- args.isDone() 判断"help 或报错已处理"
- 报错不抛异常，只打印 error + help 到 stderr
- 短选项合并：-vc3 自动展开，无需配置
- nargs="+"：位置参数声明为 Variadic 时，吃剩余所有 token（必须至少 1 个）
- 可选位置参数：可选声明，缺时用默认值
- required 选项：必须在命令行或 env 中出现
- env 优先级：命令行 > 环境变量 > 默认值
- choices 用字符串列表；int 也写成 "1" / "2"
- help 名字列超 22 字符自动换行缩进对齐
-/

using Code;

extern {
    FinalList<string> vox_arg_list();
    string            vox_arg_program();
    int               vox_arg_count();
    string            vox_env_get(string name);
}

// ===================== 内部：参数规格 =====================

private class _ArgSpec {
    public string dest;
    public string longName;
    public string shortName;
    public string help;
    public string kind;
    public bool   isFlag;
    public bool   isPositional;
    public bool   hasDefault;
    public string defaultStr;
    public bool   hasChoices;
    public FinalList<string> choices;
    public bool   isAppend;
    public bool   isVariadic;
    public bool   isOptional;
    public bool   required;
    public string envVar;

    public void _init_() {
        self.dest = "";
        self.longName = "";
        self.shortName = "";
        self.help = "";
        self.kind = "string";
        self.isFlag = false;
        self.isPositional = false;
        self.hasDefault = false;
        self.defaultStr = "";
        self.hasChoices = false;
        self.choices = [];
        self.isAppend = false;
        self.isVariadic = false;
        self.isOptional = false;
        self.required = false;
        self.envVar = "";
    }
}

private class _ExclusiveGroup {
    public FinalList<string> names;
    public bool required;
    public void _init_() {
        self.names = [];
        self.required = false;
    }
}

// ===================== Namespace =====================

/-
The parsed result: option and positional values, plus the chosen subcommand.

解析结果：选项和位置参数的值，以及选中的子命令。
-/
class Namespace {
    private Dict<string, string> _vals;
    private Dict<string, bool>   _has;
    private Dict<string, FinalList<string>> _lists;
    private string _subcommand;
    private List<Namespace> _subArgsList;

    /-
    Create an empty namespace.

    创建一个空的命名空间。
    -/
    public void _init_() {
        self._vals = {};
        self._has = {};
        self._lists = {};
        self._subcommand = "";
        self._subArgsList = [];
    }

    public void _set(string dest, string val) {
        self._vals.add(dest, val);
        self._has.add(dest, true);
    }

    public void _append(string dest, string val) {
        FinalList<string> lst = [];
        if (self._lists.contains(dest)) {
            lst = self._lists[dest];
        }
        lst.add(val);
        self._lists.add(dest, lst);
        self._has.add(dest, true);
    }

    /-
    Check whether a value was set for this destination.
    Args:
     - dest (string): the destination name
    Returns:
     - bool: true when it is present

    判断某个名字有没有被赋值。
    参数：
     - dest (string)：目标名字
    返回：
     - bool：存在时返回 true
    -/
    public bool has(string dest) { return self._has.contains(dest); }

    /-
    Read a string value; a missing one gives "".
    Args:
     - dest (string): the destination name
    Returns:
     - string: the stored text, or ""

    读取字符串值；不存在时返回空字符串。
    参数：
     - dest (string)：目标名字
    返回：
     - string：存下来的文本，或者 ""
    -/
    public string getString(string dest) {
        if (!self._vals.contains(dest)) { return ""; }
        return self._vals[dest];
    }
    /-
    Read an int value; missing or unparsable gives 0.
    Args:
     - dest (string): the destination name
    Returns:
     - int: the stored number, or 0

    读取 int 值；不存在或解析失败时返回 0。
    参数：
     - dest (string)：目标名字
    返回：
     - int：存下来的数字，或者 0
    -/
    public int getInt(string dest) {
        if (!self._vals.contains(dest)) { return 0; }
        return self._vals[dest].toInt();
    }
    /-
    Read an int64 value; missing or unparsable gives 0.
    Args:
     - dest (string): the destination name
    Returns:
     - int64: the stored number, or 0

    读取 int64 值；不存在或解析失败时返回 0。
    参数：
     - dest (string)：目标名字
    返回：
     - int64：存下来的数字，或者 0
    -/
    public int64 getInt64(string dest) {
        if (!self._vals.contains(dest)) { return 0; }
        return self._vals[dest].toInt64();
    }
    /-
    Read a double value; missing or unparsable gives 0.0.
    Args:
     - dest (string): the destination name
    Returns:
     - double: the stored number, or 0.0

    读取 double 值；不存在或解析失败时返回 0.0。
    参数：
     - dest (string)：目标名字
    返回：
     - double：存下来的数字，或者 0.0
    -/
    public double getDouble(string dest) {
        if (!self._vals.contains(dest)) { return 0.0; }
        return self._vals[dest].toDouble();
    }
    /-
    Read a flag as a bool; missing means false.
    Args:
     - dest (string): the destination name
    Returns:
     - bool: true when the flag was given

    把开关当作布尔读取；不存在就是 false。
    参数：
     - dest (string)：目标名字
    返回：
     - bool：给了这个开关时返回 true
    -/
    public bool getBool(string dest) {
        if (!self._vals.contains(dest)) { return false; }
        return self._vals[dest] == "true";
    }
    /-
    Read a repeatable option or variadic argument as a list.
    Args:
     - dest (string): the destination name
    Returns:
     - FinalList<string>: the collected values, empty when none

    把可重复选项或可变参数读成列表。
    参数：
     - dest (string)：目标名字
    返回：
     - FinalList<string>：收集到的值；一个都没有时为空
    -/
    public FinalList<string> getList(string dest) {
        if (!self._lists.contains(dest)) {
            FinalList<string> empty = [];
            return empty;
        }
        return self._lists[dest];
    }
    /-
    List the destinations that actually got a value.
    Returns:
     - FinalList<string>: the destination names

    列出真正拿到了值的名字。
    返回：
     - FinalList<string>：目标名字
    -/
    public FinalList<string> keys() {
        FinalList<string> r = [];
        foreach (string k; k in self._vals) { r.add(k); }
        return r;
    }

    public void _setSubcommand(string name) { self._subcommand = name; }
    public void _setSubArgs(Namespace sub) {
        self._subArgsList = [];
        self._subArgsList.add(sub);
    }
    /-
    Name of the chosen subcommand, or "" when there is none.
    Returns:
     - string: the subcommand name

    选中的子命令名；没有子命令时返回 ""。
    返回：
     - string：子命令名
    -/
    public string getSubcommand() { return self._subcommand; }
    /-
    Check whether a subcommand was chosen.
    Returns:
     - bool: true when one was chosen

    判断是否选中了子命令。
    返回：
     - bool：选中了子命令时返回 true
    -/
    public bool hasSubcommand()   { return self._subcommand != ""; }
    /-
    Namespace of the chosen subcommand; an empty one when there is none.
    Returns:
     - Namespace: the subcommand values

    选中子命令的 Namespace；没有子命令时返回一个空的。
    返回：
     - Namespace：子命令的解析结果
    -/
    public Namespace getSubArgs() {
        if (self._subArgsList.size() == 0) { return new Namespace(); }
        return self._subArgsList[0];
    }

    /-
    Check whether help was printed or an error was reported. When this is true,
    just return from your program.
    Returns:
     - bool: true when parsing already handled everything

    判断是否已经打印了帮助或报告了错误。返回 true 时，直接结束程序就好。
    返回：
     - bool：解析过程已经处理完一切时返回 true
    -/
    public bool isDone() { return self.has("__exit__"); }
    public void _markExit() { self._set("__exit__", "1"); }
}

// ===================== ArgumentParser =====================

/-
Declares flags, options, positionals and subcommands, then parses argv into a
Namespace. Help text and `-h` / `--help` are built in 😊

声明开关、选项、位置参数和子命令，然后把 argv 解析成 Namespace。
帮助文本和 `-h` / `--help` 都是自带的。
-/
class ArgumentParser {
    private string _prog;
    private string _desc;
    private List<_ArgSpec> _positionals;
    private List<_ArgSpec> _options;
    private Dict<string, int> _optMap;

    private List<string> _subNames;
    private Dict<string, int> _subIdx;
    private List<ArgumentParser> _subparsers;
    private List<_ExclusiveGroup> _exclusiveGroups;

    /-
    Create a parser for a program name; the help flag is registered for you.
    Args:
     - prog (string): the program name shown in usage

    用程序名创建一个解析器，帮助开关会自动注册好。
    参数：
     - prog (string)：usage 里显示的程序名
    -/
    public void _init_(string prog) {
        self._prog = prog;
        self._desc = "";
        self._positionals = [];
        self._options = [];
        self._optMap = {};
        self._subNames = [];
        self._subIdx = {};
        self._subparsers = [];
        self._exclusiveGroups = [];
        self.addFlag("--help", "-h", "show this help message and exit");
    }

    /-
    Create a parser with a program name and a short description.
    Args:
     - prog (string): the program name shown in usage
     - desc (string): the description shown in help

    用程序名和一句简介创建一个解析器。
    参数：
     - prog (string)：usage 里显示的程序名
     - desc (string)：帮助里显示的简介
    -/
    public void _init_(string prog, string desc) {
        self._prog = prog;
        self._desc = desc;
        self._positionals = [];
        self._options = [];
        self._optMap = {};
        self._subNames = [];
        self._subIdx = {};
        self._subparsers = [];
        self._exclusiveGroups = [];
        self.addFlag("--help", "-h", "show this help message and exit");
    }

    /-
    The program name used in usage text.
    Returns:
     - string: the program name

    usage 文本里使用的程序名。
    返回：
     - string：程序名
    -/
    public string prog()        { return self._prog; }
    /-
    The description shown in the help text.
    Returns:
     - string: the description

    帮助文本里显示的简介。
    返回：
     - string：简介
    -/
    public string description() { return self._desc; }

    // ---------- 位置参数：必填 ----------
    /-
    Add a required positional string argument.
    Args:
     - name (string): the destination name, also shown in usage
     - help (string): the text shown in help

    添加一个必填的字符串位置参数。
    参数：
     - name (string)：目标名字，也会显示在 usage 里
     - help (string)：帮助里显示的说明
    -/
    public void addArgString(string name, string help = "") {
        self._addPositional(name, "string", help);
    }
    /-
    Add a required positional int argument.

    添加一个必填的 int 位置参数。
    -/
    public void addArgInt(string name, string help = "") {
        self._addPositional(name, "int", help);
    }
    /-
    Add a required positional int64 argument.

    添加一个必填的 int64 位置参数。
    -/
    public void addArgInt64(string name, string help = "") {
        self._addPositional(name, "int64", help);
    }
    /-
    Add a required positional double argument.

    添加一个必填的 double 位置参数。
    -/
    public void addArgDouble(string name, string help = "") {
        self._addPositional(name, "double", help);
    }

    // ---------- 位置参数：可选 ----------
    /-
    Add an optional positional string argument with a default.
    Args:
     - name (string): the destination name
     - help (string): the text shown in help
     - dft (string): the value used when it is left out

    添加一个带默认值的可选字符串位置参数。
    参数：
     - name (string)：目标名字
     - help (string)：帮助里显示的说明
     - dft (string)：没写时使用的值
    -/
    public void addArgStringOptional(string name, string help, string dft) {
        self._addPositionalOpt(name, "string", help, dft);
    }
    /-
    Add an optional positional int argument with a default.

    添加一个带默认值的可选 int 位置参数。
    -/
    public void addArgIntOptional(string name, string help, int dft) {
        self._addPositionalOpt(name, "int", help, string(dft));
    }
    /-
    Add an optional positional int64 argument with a default.

    添加一个带默认值的可选 int64 位置参数。
    -/
    public void addArgInt64Optional(string name, string help, int64 dft) {
        self._addPositionalOpt(name, "int64", help, string(dft));
    }
    /-
    Add an optional positional double argument with a default.

    添加一个带默认值的可选 double 位置参数。
    -/
    public void addArgDoubleOptional(string name, string help, double dft) {
        self._addPositionalOpt(name, "double", help, string(dft));
    }

    private void _addPositionalOpt(string name, string kind, string help, string dft) {
        self._addPositional(name, kind, help);
        int idx = self._positionals.size() - 1;
        self._positionals[idx].isOptional = true;
        self._positionals[idx].hasDefault = true;
        self._positionals[idx].defaultStr = dft;
    }

    // ---------- 位置参数：variadic（nargs="+"） ----------
    /-
    Add a variadic string argument that swallows every remaining token.
    Args:
     - name (string): the destination name
     - help (string): the text shown in help

    添加一个可变字符串参数，吃掉剩下的所有 token。
    参数：
     - name (string)：目标名字
     - help (string)：帮助里显示的说明
    -/
    public void addArgStringVariadic(string name, string help = "") {
        self._addPositional(name, "string", help);
        int idx = self._positionals.size() - 1;
        self._positionals[idx].isVariadic = true;
    }
    /-
    Add a variadic int argument that swallows every remaining token.

    添加一个可变 int 参数，吃掉剩下的所有 token。
    -/
    public void addArgIntVariadic(string name, string help = "") {
        self._addPositional(name, "int", help);
        int idx = self._positionals.size() - 1;
        self._positionals[idx].isVariadic = true;
    }

    // ---------- 位置参数：choices ----------
    /-
    Add a string positional restricted to a fixed set of choices.
    Args:
     - name (string): the destination name
     - help (string): the text shown in help
     - choices (FinalList<string>): the allowed values

    添加一个字符串位置参数，取值限定在固定的选项里。
    参数：
     - name (string)：目标名字
     - help (string)：帮助里显示的说明
     - choices (FinalList<string>)：允许的取值
    -/
    public void addArgStringChoices(string name, string help, FinalList<string> choices) {
        self._addPositional(name, "string", help);
        int idx = self._positionals.size() - 1;
        self._positionals[idx].hasChoices = true;
        self._positionals[idx].choices = choices;
    }
    /-
    Add an int positional restricted to a fixed set of choices.

    添加一个 int 位置参数，取值限定在固定的选项里。
    -/
    public void addArgIntChoices(string name, string help, FinalList<string> choices) {
        self._addPositional(name, "int", help);
        int idx = self._positionals.size() - 1;
        self._positionals[idx].hasChoices = true;
        self._positionals[idx].choices = choices;
    }
    /-
    Add an optional string positional with a default and a fixed set of choices.
    Args:
     - name (string): the destination name
     - help (string): the text shown in help
     - dft (string): the value used when it is left out
     - choices (FinalList<string>): the allowed values

    添加一个可选字符串位置参数，带默认值和固定选项。
    参数：
     - name (string)：目标名字
     - help (string)：帮助里显示的说明
     - dft (string)：没写时使用的值
     - choices (FinalList<string>)：允许的取值
    -/
    public void addArgStringOptionalChoices(string name, string help,
                                             string dft, FinalList<string> choices) {
        self._addPositionalOpt(name, "string", help, dft);
        int idx = self._positionals.size() - 1;
        self._positionals[idx].hasChoices = true;
        self._positionals[idx].choices = choices;
    }

    private void _addPositional(string name, string kind, string help) {
        _ArgSpec s = new _ArgSpec();
        s.dest = name;
        s.longName = name;
        s.kind = kind;
        s.help = help;
        s.isPositional = true;
        self._positionals.add(s);
    }

    // ---------- 选项：普通 ----------
    /-
    Add a string option such as `--name value`.
    Args:
     - ln (string): the long name, e.g. `--name`; it becomes the destination
     - sn (string): the short name, e.g. `-n`; empty when not needed
     - help (string): the text shown in help
     - dft (string): the value used when the option is absent

    添加一个字符串选项，比如 `--name value`。
    参数：
     - ln (string)：长名，比如 `--name`，也会成为目标名字
     - sn (string)：短名，比如 `-n`；不需要时留空
     - help (string)：帮助里显示的说明
     - dft (string)：选项没出现时使用的值
    -/
    public void addOptString(string ln, string sn = "", string help = "", string dft = "") {
        self._addOption(ln, sn, "string", help, true, dft);
    }
    /-
    Add an int option such as `--count 3`.

    添加一个 int 选项，比如 `--count 3`。
    -/
    public void addOptInt(string ln, string sn = "", string help = "", int dft = 0) {
        self._addOption(ln, sn, "int", help, true, string(dft));
    }
    /-
    Add an int64 option.

    添加一个 int64 选项。
    -/
    public void addOptInt64(string ln, string sn = "", string help = "", int64 dft = 0) {
        self._addOption(ln, sn, "int64", help, true, string(dft));
    }
    /-
    Add a double option.

    添加一个 double 选项。
    -/
    public void addOptDouble(string ln, string sn = "", string help = "", double dft = 0.0) {
        self._addOption(ln, sn, "double", help, true, string(dft));
    }
    /-
    Add a boolean flag such as `--verbose`; it takes no value.
    Args:
     - ln (string): the long name, e.g. `--verbose`
     - sn (string): the short name, e.g. `-v`
     - help (string): the text shown in help

    添加一个布尔开关，比如 `--verbose`，它不带值。
    参数：
     - ln (string)：长名，比如 `--verbose`
     - sn (string)：短名，比如 `-v`
     - help (string)：帮助里显示的说明
    -/
    public void addFlag(string ln, string sn = "", string help = "") {
        self._addOption(ln, sn, "bool", help, false, "");
    }

    // ---------- 选项：required ----------
    /-
    Add a required string option; parsing reports an error when it is missing.

    添加一个必填的字符串选项；缺失时解析会报错。
    -/
    public void addOptStringRequired(string ln, string sn = "", string help = "") {
        self._addOption(ln, sn, "string", help, false, "");
        int idx = self._options.size() - 1;
        self._options[idx].required = true;
    }
    /-
    Add a required int option.

    添加一个必填的 int 选项。
    -/
    public void addOptIntRequired(string ln, string sn = "", string help = "") {
        self._addOption(ln, sn, "int", help, false, "");
        int idx = self._options.size() - 1;
        self._options[idx].required = true;
    }
    /-
    Add a required int64 option.

    添加一个必填的 int64 选项。
    -/
    public void addOptInt64Required(string ln, string sn = "", string help = "") {
        self._addOption(ln, sn, "int64", help, false, "");
        int idx = self._options.size() - 1;
        self._options[idx].required = true;
    }

    // ---------- 选项：env 兜底 ----------
    /-
    Add a string option that falls back to an environment variable.
    Args:
     - ln (string): the long name
     - sn (string): the short name
     - help (string): the text shown in help
     - dft (string): the default when neither option nor env is set
     - envVar (string): the environment variable to read

    添加一个字符串选项，没写时会去读环境变量。
    参数：
     - ln (string)：长名
     - sn (string)：短名
     - help (string)：帮助里显示的说明
     - dft (string)：选项和环境变量都没有时的默认值
     - envVar (string)：要读取的环境变量名
    -/
    public void addOptStringEnv(string ln, string sn, string help,
                                 string dft, string envVar) {
        self._addOption(ln, sn, "string", help, true, dft);
        int idx = self._options.size() - 1;
        self._options[idx].envVar = envVar;
    }
    /-
    Add an int option that falls back to an environment variable.

    添加一个 int 选项，没写时会去读环境变量。
    -/
    public void addOptIntEnv(string ln, string sn, string help,
                              int dft, string envVar) {
        self._addOption(ln, sn, "int", help, true, string(dft));
        int idx = self._options.size() - 1;
        self._options[idx].envVar = envVar;
    }
    /-
    Add an int64 option that falls back to an environment variable.

    添加一个 int64 选项，没写时会去读环境变量。
    -/
    public void addOptInt64Env(string ln, string sn, string help,
                                int64 dft, string envVar) {
        self._addOption(ln, sn, "int64", help, true, string(dft));
        int idx = self._options.size() - 1;
        self._options[idx].envVar = envVar;
    }

    // ---------- 选项：choices ----------
    /-
    Add a string option restricted to a fixed set of choices.

    添加一个字符串选项，取值限定在固定的选项里。
    -/
    public void addOptStringChoices(string ln, string sn, string help,
                                     string dft, FinalList<string> choices) {
        self._addOption(ln, sn, "string", help, true, dft);
        int idx = self._options.size() - 1;
        self._options[idx].hasChoices = true;
        self._options[idx].choices = choices;
    }
    /-
    Add an int option restricted to a fixed set of choices.

    添加一个 int 选项，取值限定在固定的选项里。
    -/
    public void addOptIntChoices(string ln, string sn, string help,
                                  int dft, FinalList<string> choices) {
        self._addOption(ln, sn, "int", help, true, string(dft));
        int idx = self._options.size() - 1;
        self._options[idx].hasChoices = true;
        self._options[idx].choices = choices;
    }

    // ---------- 选项：append ----------
    /-
    Add a repeatable string option; every use appends one value.
    Args:
     - ln (string): the long name
     - sn (string): the short name
     - help (string): the text shown in help

    添加一个可重复的字符串选项，每出现一次就追加一个值。
    参数：
     - ln (string)：长名
     - sn (string)：短名
     - help (string)：帮助里显示的说明
    -/
    public void addOptStringAppend(string ln, string sn = "", string help = "") {
        self._addOption(ln, sn, "string", help, false, "");
        int idx = self._options.size() - 1;
        self._options[idx].isAppend = true;
    }
    /-
    Add a repeatable int option.

    添加一个可重复的 int 选项。
    -/
    public void addOptIntAppend(string ln, string sn = "", string help = "") {
        self._addOption(ln, sn, "int", help, false, "");
        int idx = self._options.size() - 1;
        self._options[idx].isAppend = true;
    }
    /-
    Add a repeatable int64 option.

    添加一个可重复的 int64 选项。
    -/
    public void addOptInt64Append(string ln, string sn = "", string help = "") {
        self._addOption(ln, sn, "int64", help, false, "");
        int idx = self._options.size() - 1;
        self._options[idx].isAppend = true;
    }
    /-
    Add a repeatable double option.

    添加一个可重复的 double 选项。
    -/
    public void addOptDoubleAppend(string ln, string sn = "", string help = "") {
        self._addOption(ln, sn, "double", help, false, "");
        int idx = self._options.size() - 1;
        self._options[idx].isAppend = true;
    }

    private void _addOption(string ln, string sn, string kind, string help,
                            bool hasDefault, string dftStr) {
        _ArgSpec s = new _ArgSpec();
        s.longName = ln;
        s.shortName = sn;
        s.kind = kind;
        s.help = help;
        s.isFlag = (kind == "bool");
        s.hasDefault = hasDefault;
        s.defaultStr = dftStr;

        s.dest = ln;
        if (s.dest.size() > 2 && s.dest[0] == '-' && s.dest[1] == '-') {
            s.dest = s.dest.substr(2, s.dest.size() - 2);
        } else if (s.dest.size() > 1 && s.dest[0] == '-') {
            s.dest = s.dest.substr(1, s.dest.size() - 1);
        }

        int idx = self._options.size();
        self._options.add(s);
        self._optMap.add(ln, idx);
        if (sn != "") { self._optMap.add(sn, idx); }
    }

    /-
    Check whether an option name is registered, long or short.
    Args:
     - name (string): the option name, e.g. `--verbose`
    Returns:
     - bool: true when it exists

    判断某个选项名（长名或短名）是否已经注册。
    参数：
     - name (string)：选项名，比如 `--verbose`
    返回：
     - bool：存在时返回 true
    -/
    public bool hasOption(string name) { return self._optMap.contains(name); }

    private string _exclusiveJoin(FinalList<string> names) {
        string r = "";
        int i = 0;
        while (i < names.size()) {
            if (i > 0) { r = r + ", "; }
            r = r + names[i];
            i = i + 1;
        }
        return r;
    }

    private int _addExclusiveGroup(FinalList<string> longNames, bool required) {
        FinalList<string> normalized = [];
        int i = 0;
        while (i < longNames.size()) {
            string ln = longNames[i];
            if (!self._optMap.contains(ln)) {
                raise ValueException("argparse: unknown option in mutually exclusive group: " + ln);
            }
            _ArgSpec s = self._options[self._optMap[ln]];
            string canonical = s.longName;
            bool seen = false;
            int k = 0;
            while (k < normalized.size()) {
                if (normalized[k] == canonical) { seen = true; break; }
                k = k + 1;
            }
            if (!seen) { normalized.add(canonical); }
            i = i + 1;
        }
        if (normalized.size() < 2) {
            raise ValueException("argparse: mutually exclusive group needs at least two distinct options");
        }
        i = 0;
        while (i < self._exclusiveGroups.size()) {
            _ExclusiveGroup eg = self._exclusiveGroups[i];
            int j = 0;
            while (j < normalized.size()) {
                int k = 0;
                while (k < eg.names.size()) {
                    if (eg.names[k] == normalized[j]) {
                        raise ValueException("argparse: option already belongs to a mutually exclusive group: " + normalized[j]);
                    }
                    k = k + 1;
                }
                j = j + 1;
            }
            i = i + 1;
        }
        _ExclusiveGroup g = new _ExclusiveGroup();
        g.names = normalized;
        g.required = required;
        self._exclusiveGroups.add(g);
        return self._exclusiveGroups.size() - 1;
    }

    /-
    Declare that at most one of the given registered option long names may be
    supplied on the command line. Returns the new group index.
    声明这些已注册选项（长名）在命令行中最多只能出现一个；返回组编号。
    -/
    public int addMutuallyExclusive(FinalList<string> longNames) {
        return self._addExclusiveGroup(longNames, false);
    }

    /-
    Declare that exactly one of the given registered option long names must be
    supplied on the command line. Returns the new group index.
    声明这些已注册选项（长名）中必须且只能出现一个；返回组编号。
    -/
    public int addMutuallyExclusiveRequired(FinalList<string> longNames) {
        return self._addExclusiveGroup(longNames, true);
    }

    // ---------- 子命令 ----------
    /-
    Register a subcommand parser under a name.
    Args:
     - name (string): the subcommand name as typed on the command line
     - sub (ArgumentParser): the parser for that subcommand

    把一个子命令解析器注册到某个名字下面。
    参数：
     - name (string)：命令行里输入的子命令名
     - sub (ArgumentParser)：该子命令的解析器
    -/
    public void addSubparser(string name, ArgumentParser sub) {
        if (sub.hasOption("--help")) {
            int idx = sub._optMap["--help"];
            sub._options[idx].help = "show help for '" + name + "'";
        }
        int idx = self._subparsers.size();
        self._subNames.add(name);
        self._subIdx.add(name, idx);
        self._subparsers.add(sub);
    }

    /-
    Check whether any subcommand was registered.
    Returns:
     - bool: true when at least one exists

    判断有没有注册过子命令。
    返回：
     - bool：至少有一个子命令时返回 true
    -/
    public bool hasSubparsers() { return self._subparsers.size() > 0; }

    // ---------- 解析 ----------
    /-
    Parse the process arguments from `vox_arg_list()`.
    Returns:
     - Namespace: the parsed values; check isDone() before using them

    解析进程参数，来源是 `vox_arg_list()`。
    返回：
     - Namespace：解析结果；用之前先看看 isDone()
    -/
    public Namespace parseArgs() {
        return self.parseArgs(vox_arg_list());
    }

    /-
    Parse a list of arguments; help and errors are reported and marked done
    instead of thrown.
    Args:
     - argv (FinalList<string>): the tokens to parse, program name excluded
    Returns:
     - Namespace: the parsed values

    解析一组参数；帮助和错误只做标记，不抛异常。
    参数：
     - argv (FinalList<string>)：要解析的 token，不含程序名
    返回：
     - Namespace：解析结果
    -/
    public Namespace parseArgs(FinalList<string> argv) {
        Namespace ns = new Namespace();
        Dict<string, bool> provided = {};

        // 1. 填默认值（含 env 兜底）
        int i = 0;
        while (i < self._options.size()) {
            _ArgSpec s = self._options[i];

            // env 兜底
            if (s.envVar != "" && !s.isFlag && !s.isAppend) {
                string envVal = vox_env_get(s.envVar);
                if (envVal != "") {
                    ns._set(s.dest, envVal);
                    i = i + 1;
                    continue;
                }
            }
            if (s.hasDefault) {
                ns._set(s.dest, s.defaultStr);
            } else if (s.isFlag) {
                ns._set(s.dest, "false");
            }
            // required 且无 env、无 default：保持未设置
            i = i + 1;
        }

        // 2. 定位子命令
        int subPos = -1;
        string subName = "";
        if (self._subparsers.size() > 0) {
            int subJ = 0;
            bool subNoMoreOpts = false;
            while (subJ < argv.size()) {
                string subTok = argv[subJ];
                if (!subNoMoreOpts && subTok == "--") {
                    subNoMoreOpts = true;
                    subJ = subJ + 1;
                    continue;
                }
                if (!subNoMoreOpts && self._isOption(subTok)) {
                    string subOptName = subTok;
                    int subEq = subTok.find("=");
                    bool subHasInline = (subEq >= 0);
                    if (subHasInline) { subOptName = subTok.substr(0, subEq); }
                    if (self._optMap.contains(subOptName)) {
                        _ArgSpec sp = self._options[self._optMap[subOptName]];
                        if (!sp.isFlag && !subHasInline) {
                            subJ = subJ + 2;
                            continue;
                        }
                    }
                    subJ = subJ + 1;
                } else {
                    if (self._subIdx.contains(subTok)) {
                        subPos = subJ;
                        subName = subTok;
                    } else {
                        return self._fail("unknown subcommand: '" + subTok + "'");
                    }
                    break;
                }
            }
        }

        // 3. 短选项合并展开（主 parser 部分）
        int rawMainEnd = (subPos >= 0) ? subPos : argv.size();
        FinalList<string> mainArgv = [];
        int expI = 0;
        bool expNoMoreOpts = false;
        while (expI < rawMainEnd) {
            string expTok = argv[expI];
            if (!expNoMoreOpts && expTok == "--") {
                mainArgv.add(expTok);
                expNoMoreOpts = true;
                expI = expI + 1;
                continue;
            }
            if (expNoMoreOpts) {
                mainArgv.add(expTok);
                expI = expI + 1;
                continue;
            }
            if (self._isShortBundle(expTok)) {
                FinalList<string> expanded = self._expandShortBundle(expTok);
                int m = 0;
                while (m < expanded.size()) {
                    mainArgv.add(expanded[m]);
                    m = m + 1;
                }
                expI = expI + 1;
                continue;
            }
            mainArgv.add(expTok);
            expI = expI + 1;
        }

        // 4. 主 parser 处理 mainArgv
        int mainEnd = mainArgv.size();
        List<string> posVals = [];
        i = 0;
        bool mainNoMoreOpts = false;

        while (i < mainEnd) {
            string tok = mainArgv[i];

            if (!mainNoMoreOpts && tok == "--") {
                mainNoMoreOpts = true;
                i = i + 1;
                continue;
            }

            if (!mainNoMoreOpts && self._isOption(tok)) {
                string optName = tok;
                string optValue = "";
                bool hasInline = false;

                int eq = tok.find("=");
                if (eq >= 0) {
                    optName = tok.substr(0, eq);
                    optValue = tok.substr(eq + 1, tok.size() - eq - 1);
                    hasInline = true;
                }

                if (!self._optMap.contains(optName)) {
                    return self._fail("unknown option: " + optName);
                }
                int oi = self._optMap[optName];
                _ArgSpec spec = self._options[oi];

                if (spec.isFlag) {
                    if (hasInline) {
                        return self._fail("option " + optName + " does not take a value");
                    }
                    ns._set(spec.dest, "true");
                    provided.add(spec.dest, true);
                    i = i + 1;
                } else {
                    if (!hasInline) {
                        if (i + 1 >= mainEnd) {
                            return self._fail("option " + optName + " requires a value");
                        }
                        optValue = mainArgv[i + 1];
                        i = i + 2;
                    } else {
                        i = i + 1;
                    }
                    if (!self._validate(spec, optValue)) {
                        return self._failInvalid(spec, optName, optValue);
                    }
                    if (spec.isAppend) {
                        ns._append(spec.dest, optValue);
                    } else {
                        ns._set(spec.dest, optValue);
                    }
                    provided.add(spec.dest, true);
                }
            } else {
                posVals.add(tok);
                i = i + 1;
            }
        }

        // 5. help
        if (ns.has("help") && ns.getBool("help")) {
            Debug.log(self.helpText());
            ns._markExit();
            return ns;
        }

        // 6. 位置参数（支持 variadic / optional）
        int consumed = 0;
        i = 0;
        while (i < self._positionals.size()) {
            _ArgSpec s = self._positionals[i];

            if (s.isVariadic) {
                if (consumed >= posVals.size()) {
                    if (subPos < 0) {
                        return self._fail("missing required argument: " + s.dest);
                    }
                } else {
                    while (consumed < posVals.size()) {
                        if (!self._validate(s, posVals[consumed])) {
                            return self._failInvalid(s, s.dest, posVals[consumed]);
                        }
                        ns._append(s.dest, posVals[consumed]);
                        consumed = consumed + 1;
                    }
                }
            } else {
                if (consumed < posVals.size()) {
                    if (!self._validate(s, posVals[consumed])) {
                        return self._failInvalid(s, s.dest, posVals[consumed]);
                    }
                    ns._set(s.dest, posVals[consumed]);
                    consumed = consumed + 1;
                } else if (s.isOptional) {
                    ns._set(s.dest, s.defaultStr);
                } else {
                    if (subPos < 0) {
                        return self._fail("missing required argument: " + s.dest);
                    }
                    break;
                }
            }
            i = i + 1;
        }

        // 多余位置参数检查
        if (consumed < posVals.size()) {
            bool hasVariadic = false;
            i = 0;
            while (i < self._positionals.size()) {
                if (self._positionals[i].isVariadic) { hasVariadic = true; break; }
                i = i + 1;
            }
            if (!hasVariadic) {
                return self._fail("too many positional arguments");
            }
        }

        // 7. required 选项检查
        i = 0;
        while (i < self._options.size()) {
            _ArgSpec s = self._options[i];
            if (s.required && !ns.has(s.dest)) {
                return self._fail("missing required option: " + s.longName);
            }
            i = i + 1;
        }

        // 7.1 互斥组检查（只统计命令行显式提供的选项，不受 env/default 影响）
        i = 0;
        while (i < self._exclusiveGroups.size()) {
            _ExclusiveGroup eg = self._exclusiveGroups[i];
            int count = 0;
            string first = "";
            string second = "";
            int k = 0;
            while (k < eg.names.size()) {
                _ArgSpec gs = self._options[self._optMap[eg.names[k]]];
                if (provided.contains(gs.dest)) {
                    count = count + 1;
                    if (count == 1) { first = eg.names[k]; }
                    else if (count == 2) { second = eg.names[k]; }
                }
                k = k + 1;
            }
            if (count > 1) {
                return self._fail("argument " + second + " not allowed with argument " + first);
            }
            if (eg.required && count == 0) {
                return self._fail("one of the arguments is required: " + self._exclusiveJoin(eg.names));
            }
            i = i + 1;
        }

        // 8. 子命令派发
        if (subPos >= 0) {
            ns._setSubcommand(subName);

            FinalList<string> subArgv = [];
            int j = subPos + 1;
            while (j < argv.size()) {
                subArgv.add(argv[j]);
                j = j + 1;
            }

            int subI = self._subIdx[subName];
            ArgumentParser subP = self._subparsers[subI];
            Namespace subNs = subP.parseArgs(subArgv);
            ns._setSubArgs(subNs);

            if (subNs.isDone()) { ns._markExit(); }
        }

        return ns;
    }

    // ---------- 帮助文本 ----------
    /-
    Build the usage and help text for this parser.
    Returns:
     - string: the full help text

    生成本解析器的 usage 和帮助文本。
    返回：
     - string：完整的帮助文本
    -/
    public string helpText() {
        string r = "";

        r = r + "usage: " + self._prog;
        if (self._options.size() > 0) { r = r + " [options]"; }
        int i = 0;
        while (i < self._positionals.size()) {
            _ArgSpec s = self._positionals[i];
            if (s.isVariadic) {
                r = r + " <" + s.dest + ">...";
            } else if (s.isOptional) {
                r = r + " [" + s.dest + "]";
            } else if (s.hasChoices) {
                r = r + " {" + self._joinChoices(s.choices) + "}";
            } else {
                r = r + " <" + s.dest + ">";
            }
            i = i + 1;
        }
        if (self._subparsers.size() > 0) { r = r + " <command> [args]"; }
        r = r + "\n";

        if (self._desc != "") { r = r + "\n" + self._desc + "\n"; }

        // positionals
        if (self._positionals.size() > 0) {
            r = r + "\npositional arguments:\n";
            i = 0;
            while (i < self._positionals.size()) {
                _ArgSpec s = self._positionals[i];
                string nm = s.dest;
                if (s.isVariadic) { nm = nm + "..."; }
                string suffix = "";
                if (s.hasChoices) {
                    suffix = " (choices: " + self._joinChoices(s.choices) + ")";
                }
                if (s.isOptional) {
                    suffix = suffix + " (default: " + s.defaultStr + ")";
                }
                r = r + self._emitRow(nm, s.help, suffix) + "\n";
                i = i + 1;
            }
        }

        // subcommands
        if (self._subparsers.size() > 0) {
            r = r + "\nsubcommands:\n";
            i = 0;
            while (i < self._subNames.size()) {
                string nm = self._subNames[i];
                ArgumentParser sp = self._subparsers[self._subIdx[nm]];
                r = r + self._emitRow(nm, sp.description(), "") + "\n";
                i = i + 1;
            }
            r = r + "\n  Run '" + self._prog
                  + " <command> --help' for more information on a specific command.\n";
        }

        // options
        if (self._options.size() > 0) {
            r = r + "\noptions:\n";
            i = 0;
            while (i < self._options.size()) {
                _ArgSpec s = self._options[i];
                string names = "";
                if (s.shortName != "") { names = s.shortName + ", "; }
                names = names + s.longName;
                if (!s.isFlag) {
                    if (s.hasChoices) {
                        names = names + " {" + self._joinChoices(s.choices) + "}";
                    } else {
                        names = names + " " + self._upper(s.dest);
                    }
                    if (s.isAppend) {
                        names = names + " ...";
                    }
                }
                string suffix = "";
                if (s.required) {
                    suffix = " (required)";
                } else if (s.hasDefault && !s.isFlag && s.defaultStr != "") {
                    suffix = " (default: " + s.defaultStr + ")";
                }
                if (s.envVar != "") {
                    suffix = suffix + " (env: " + s.envVar + ")";
                }
                r = r + self._emitRow(names, s.help, suffix) + "\n";
                i = i + 1;
            }
        }

        if (self._exclusiveGroups.size() > 0) {
            r = r + "\nmutually exclusive groups:\n";
            i = 0;
            while (i < self._exclusiveGroups.size()) {
                _ExclusiveGroup eg = self._exclusiveGroups[i];
                string line = "";
                int k = 0;
                while (k < eg.names.size()) {
                    if (k > 0) { line = line + " | "; }
                    line = line + eg.names[k];
                    k = k + 1;
                }
                if (eg.required) { line = line + " (required)"; }
                r = r + "  " + line + "\n";
                i = i + 1;
            }
        }

        return r;
    }

    // ---------- 内部工具 ----------
    private bool _isOption(string tok) {
        if (tok.size() < 2) { return false; }
        if (tok[0] != '-')  { return false; }
        if (tok == "--")    { return false; }
        char c = tok[1];
        if (c >= '0' && c <= '9') { return false; }
        return true;
    }

    // ★ 判断是否短选项合并：-abc 形式（不是 --foo，不是 -1）
    private bool _isShortBundle(string tok) {
        if (tok.size() < 3) { return false; }
        if (tok[0] != '-')  { return false; }
        if (tok[1] == '-')  { return false; }
        char c = tok[1];
        if (c >= '0' && c <= '9') { return false; }
        return true;
    }

    // ★ 展开 -vc3 → -v -c 3（追加到 out）
    private FinalList<string> _expandShortBundle(string tok) {
        FinalList<string> out = [];
        int k = 1;
        while (k < tok.size()) {
            string optStr = "-" + string(tok[k]);
            if (!self._optMap.contains(optStr)) {
                out.add("-" + tok.substr(k, tok.size() - k));
                return out;
            }
            int idx = self._optMap[optStr];
            _ArgSpec spec = self._options[idx];
            out.add(optStr);
            if (spec.isFlag) {
                k = k + 1;
            } else {
                if (k + 1 < tok.size()) {
                    string val = tok.substr(k + 1, tok.size() - k - 1);
                    out.add(val);
                }
                return out;
            }
        }
        return out;
    }

    private bool _validate(_ArgSpec s, string val) {
        if (s.hasChoices) {
            if (!self._inChoices(s.choices, val)) { return false; }
        }
        if (s.kind == "string") { return true; }
        if (s.kind == "bool")   { return val == "true" || val == "false"; }
        if (s.kind == "int" || s.kind == "int64") { return self._isIntStr(val); }
        if (s.kind == "double") { return self._isDoubleStr(val); }
        return true;
    }

    private bool _inChoices(FinalList<string> cs, string val) {
        int k = 0;
        while (k < cs.size()) {
            if (cs[k] == val) { return true; }
            k = k + 1;
        }
        return false;
    }

    private bool _isIntStr(string s) {
        if (s.byteSize() == 0) { return false; }
        int i = 0;
        if ((char)s.byteAt(0) == '-' || (char)s.byteAt(0) == '+') { i = 1; }
        if (i >= s.byteSize()) { return false; }
        while (i < s.byteSize()) {
            char c = (char)s.byteAt(i);
            if (c < '0' || c > '9') { return false; }
            i = i + 1;
        }
        return true;
    }

    private bool _isDoubleStr(string s) {
        if (s.byteSize() == 0) { return false; }
        int i = 0;
        if ((char)s.byteAt(0) == '-' || (char)s.byteAt(0) == '+') { i = 1; }
        if (i >= s.byteSize()) { return false; }
        bool hasDigit = false;
        bool hasDot = false;
        while (i < s.byteSize()) {
            char c = (char)s.byteAt(i);
            if (c >= '0' && c <= '9') { hasDigit = true; i = i + 1; }
            else if (c == '.' && !hasDot) { hasDot = true; i = i + 1; }
            else if ((c == 'e' || c == 'E') && hasDigit) {
                i = i + 1;
                if (i < s.byteSize() && ((char)s.byteAt(i) == '-' || (char)s.byteAt(i) == '+')) { i = i + 1; }
                while (i < s.byteSize() && (char)s.byteAt(i) >= '0' && (char)s.byteAt(i) <= '9') { i = i + 1; }
                return true;
            } else {
                return false;
            }
        }
        return hasDigit;
    }

    private string _joinChoices(FinalList<string> cs) {
        string r = "";
        int k = 0;
        while (k < cs.size()) {
            if (k > 0) { r = r + ", "; }
            r = r + cs[k];
            k = k + 1;
        }
        return r;
    }

    private string _pad(string s, int width) {
        string r = s;
        while (r.size() < width) { r = r + " "; }
        if (r.size() == s.size()) {
            r = r + " ";
        }
        return r;
    }

    private string _emitRow(string names, string help, string suffix) {
        int padW = 22;
        string prefix = "  ";
        if (names.size() > padW) {
            string indent = prefix;
            int k = 0;
            while (k < padW) {
                indent = indent + " ";
                k = k + 1;
            }
            return prefix + names + "\n" + indent + help + suffix;
        }
        return prefix + self._pad(names, padW) + help + suffix;
    }

    private string _upper(string s) {
        string r = "";
        int i = 0;
        while (i < s.byteSize()) {
            char c = (char)s.byteAt(i);
            if (c >= 'a' && c <= 'z') {
                r = r + string(char(int(c) - 32));
            } else {
                r = r + string(c);
            }
            i = i + 1;
        }
        return r;
    }

    private Namespace _fail(string msg) {
        Debug.error("error: ", msg);
        Debug.error("");
        Debug.error(self.helpText());
        Namespace ns = new Namespace();
        ns._markExit();
        return ns;
    }

    private Namespace _failInvalid(_ArgSpec s, string name, string val) {
        if (s.hasChoices && !self._inChoices(s.choices, val)) {
            return self._fail("invalid value for " + name + ": '" + val
                + "' (expected one of: " + self._joinChoices(s.choices) + ")");
        }
        return self._fail("invalid value for " + name + ": " + val);
    }
}

// ===================== 顶层便捷函数 =====================

/-
The raw process arguments, program name excluded.
Returns:
 - FinalList<string>: the tokens

原始的进程参数，不含程序名。
返回：
 - FinalList<string>：参数 token
-/
FinalList<string> rawArgs()    { return vox_arg_list(); }
/-
The program name the process was started with.
Returns:
 - string: the program name

进程启动时使用的程序名。
返回：
 - string：程序名
-/
string            programName(){ return vox_arg_program(); }
/-
How many raw arguments the process got, program name excluded.
Returns:
 - int: the argument count

进程拿到多少个原始参数，不含程序名。
返回：
 - int：参数个数
-/
int               rawArgCount(){ return vox_arg_count(); }
