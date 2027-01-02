/-
## log (module)

Structured logging with levels, timestamps, colored console output, file output,
log rotation and pass / fail counters. Everything is a plain function, so you can
call it from anywhere. 😊

Features:
- Levels: TRACE, DEBUG, INFO, WARN, ERROR, OFF
- Timestamps and level labels can be switched on or off
- Colored console output (ERROR red, WARN yellow, TRACE gray)
- File output in append or overwrite mode
- Automatic rotation when the log file grows past a size limit
- assert helpers that count pass / fail
- section() prints a separator line

**中文**

## log（日志）
结构化日志模块 —— 带级别、时间戳、彩色控制台、文件输出、日志轮转、计数统计

### 示例
```vox
using Code;
using Code.log;

// 1. 基本级别
log.setLevel(log.TRACE);
log.trace("tracing...");
log.info("程序启动");

// 2. section 分隔线
log.section("测试开始");
log.section("第一组测试");

// 3. assert（自动计数）
log.assert(1 + 1 == 2, "basic addition");
log.assert(2 > 3, "2 should not be > 3");   // ← 抛异常并记 fail

// 4. 计数统计
Debug.log("PASS: ", log.count());
Debug.log("FAIL: ", log.fail());
Debug.log("TOTAL: ", log.total());
log.resetCount();

// 5. 文件输出（append / write）
log.toFile(new File("./app.log"), "append");
log.info("写到文件");
log.toFile(new File("./app.log"), "write");   // 覆盖
log.toConsole();

// 6. 日志轮转：超过 10MB 自动改名
log.setMaxFileSizeMB(10.0);
log.toFile(new File("./app.log"), "append");
```

### 级别
- TRACE (0) / DEBUG (1) / INFO (2) / WARN (3) / ERROR (4) / OFF (5)

### 特性
- 时间戳、级别标签可开关
- 彩色控制台（ERROR 红、WARN 黄、TRACE 灰）
- 文件输出：append / write（mode 用限定表达式校验）
- 日志轮转：超过指定大小自动加时间戳后缀
- assert 自动累加 pass / fail 计数
- section 打印分隔线

### 依赖
- C++ 提供 `vox_now_string()` —— 见 `debugFor.cpp`
- `Code.edit`（用于 toFile 的 mode 限定表达式）

### “失败就停” / “重大错误”
如果哪天要"失败就停"
用 `assertFatal`：

```vox
log.assertFatal(重要条件, "无法继续");
```
-/

using Code;
using Code.edit;
using debugFor;

extern {
    string vox_now_string();
    bool   vox_log_open(string path, bool append);
    bool   vox_log_is_open();
    void   vox_log_write(string line);
    void   vox_log_flush();
    void   vox_log_close();
    void   vox_log_count_pass();
    void   vox_log_count_fail();
    int64  vox_log_pass_count();
    int64  vox_log_fail_count();
    void   vox_log_reset_counts();
}

// ============ 级别常量 ============
const int TRACE = 0;
const int DEBUG = 1;
const int INFO  = 2;
const int WARN  = 3;
const int ERROR = 4;
const int OFF   = 5;

// ============ 格式常量 ============
const int TEXT = 0;
const int JSON = 1;

// ============ 内部状态 ============
private int    _level        = 2;
private string _file         = "";
private bool   _useTimestamp = true;
private bool   _useLevelName = true;
private int    _format       = 0;
private int64  _maxFileSize  = 0;

// ============ 配置 ============
/-
Sets the minimum level that actually gets printed.
设置最低输出级别，低于它的日志会被忽略。
参数：
 - lvl (int)：TRACE / DEBUG / INFO / WARN / ERROR / OFF 之一
-/
void  setLevel(int lvl)     { _level = lvl; }
/-
Returns the current level.
返回当前级别。
返回：
 - int：当前的最低输出级别
-/
int   getLevel()            { return _level; }
/-
Turns the timestamp on each line on or off.
开关每行前面的时间戳。
参数：
 - on (bool)：true 显示时间戳
-/
void  setTimestamp(bool on) { _useTimestamp = on; }
/-
Turns the level label like [INFO] on or off.
开关每行前面的级别标签（比如 [INFO]）。
参数：
 - on (bool)：true 显示级别标签
-/
void  setLevelName(bool on) { _useLevelName = on; }
/-
Chooses between plain text lines and JSON lines.
选择输出格式：纯文本行还是 JSON 行。
参数：
 - fmt (int)：TEXT (0) 或 JSON (1)
-/
void  setFormat(int fmt)    { _format = fmt; }
/-
Sets the rotation threshold in bytes; 0 disables rotation.
用字节设置日志轮转阈值，0 表示不轮转。
参数：
 - bytes (int64)：文件大小上限
-/
void  setMaxFileSize(int64 bytes) { _maxFileSize = bytes; }
/-
Same as setMaxFileSize, but you pass megabytes.
和 setMaxFileSize 一样，只是单位换成 MB。
参数：
 - mb (double)：文件大小上限（MB）
-/
void  setMaxFileSizeMB(double mb) { _maxFileSize = (int64)(mb * 1024.0 * 1024.0); }

// ============ 计数 ============
/-
How many assertions have passed so far.
到目前为止通过了多少次断言。
返回：
 - int：通过计数
-/
int  count()      { return (int)vox_log_pass_count(); }
/-
How many assertions have failed so far.
到目前为止失败了多少次断言。
返回：
 - int：失败计数
-/
int  fail()       { return (int)vox_log_fail_count(); }
/-
Pass plus fail — the number of assertions seen.
通过数加失败数，也就是一共跑了多少条断言。
返回：
 - int：断言总数
-/
int  total()      { return (int)(vox_log_pass_count() + vox_log_fail_count()); }
/-
Sets both counters back to zero.
把通过和失败两个计数器都清零。
-/
void resetCount() { vox_log_reset_counts(); }

/-
Puts every setting back to its default and closes the log file.
恢复所有默认设置，并关闭日志文件。
-/
void reset() {
    _level        = INFO;
    _file         = "";
    _useTimestamp = true;
    _useLevelName = true;
    _format       = TEXT;
    _maxFileSize  = 0;
    vox_log_reset_counts();
    vox_log_close();
}

// ============ 拼接 ============
private string _join(List<string> parts) {
    string r = "";
    int i = 0;
    while (i < parts.size()) {
        if (i > 0) { r = r + " "; }
        r = r + parts[i];
        i = i + 1;
    }
    return r;
}

// ============ JSON 转义 ============
private string _jsonEsc(string s) {
    string r = "";
    int i = 0;
    while (i < s.byteSize()) {
        char c = (char)s.byteAt(i);
        if      (c == '"')  { r = r + "\\\""; }
        else if (c == '\\') { r = r + "\\\\"; }
        else if (c == '\n') { r = r + "\\n"; }
        else if (c == '\r') { r = r + "\\r"; }
        else if (c == '\t') { r = r + "\\t"; }
        else                { r = r + string(c); }
        i = i + 1;
    }
    return r;
}

// ============ 时间戳安全化（用于文件名） ============
private string _safeStamp(string t) {
    string r = "";
    int i = 0;
    while (i < t.byteSize()) {
        char c = (char)t.byteAt(i);
        if (c == ':' || c == ' ' || c == '.' || c == '/' || c == '\\') {
            r = r + "_";
        } else {
            r = r + string(c);
        }
        i = i + 1;
    }
    return r;
}

// ============ 日志轮转 ============
private void _rotateIfNeeded(string path) {
    if (_maxFileSize <= 0) { return; }
    File f = new File(path);
    if (!f.isExists()) { return; }
    if (f.size() < _maxFileSize) { return; }
    vox_log_flush();
    vox_log_close();
    f.rename(path + "." + _safeStamp(vox_now_string()) + ".bak");
    vox_log_open(path, true);
}

// ============ 行格式化 ============
private string _formatLine(string lvlName, string msg) {
    if (_format == 1) {
        return "{\"time\":\"" + _jsonEsc(vox_now_string()) + "\""
             + ",\"level\":\"" + lvlName + "\""
             + ",\"msg\":\"" + _jsonEsc(msg) + "\"}";
    }
    string r = "";
    if (_useTimestamp) { r = r + "[" + vox_now_string() + "] "; }
    if (_useLevelName) { r = r + "[" + lvlName + "] "; }
    return r + msg;
}

// ============ 输出核心 ============
private void _emit(int lvl, string lvlName, string msg) {
    string line = _formatLine(lvlName, msg);

    if (_file != "") {
        _rotateIfNeeded(_file);
        vox_log_write(line + "\n");
        return;
    }

    if      (lvl >= ERROR) { Debug.error(line); }
    else if (lvl >= WARN)  { Debug.warning(line); }
    else if (lvl >= INFO)  { Debug.log(line); }
    else                   { Debug.trace(line); }
}

private void _write(int lvl, string lvlName, string msg) {
    if (lvl < _level) { return; }
    _emit(lvl, lvlName, msg);
}

// ============ 便捷接口 ============
/-
Logs a TRACE line; several arguments are joined with spaces.
输出一条 TRACE 日志，多个参数用空格拼起来。
参数：
 - parts (*string)：要打印的内容
-/
void trace(*string parts) { _write(TRACE, "TRACE", _join(parts)); }
/-
Logs a DEBUG line.
输出一条 DEBUG 日志。
参数：
 - parts (*string)：要打印的内容
-/
void debug(*string parts) { _write(DEBUG, "DEBUG", _join(parts)); }
/-
Logs an INFO line.
输出一条 INFO 日志。
参数：
 - parts (*string)：要打印的内容
-/
void info (*string parts) { _write(INFO,  "INFO",  _join(parts)); }
/-
Logs a WARN line.
输出一条 WARN 日志。
参数：
 - parts (*string)：要打印的内容
-/
void warn (*string parts) { _write(WARN,  "WARN",  _join(parts)); }
/-
Logs an ERROR line.
输出一条 ERROR 日志。
参数：
 - parts (*string)：要打印的内容
-/
void error(*string parts) { _write(ERROR, "ERROR", _join(parts)); }

// ============ section ============
/-
Prints a "=== title ===" separator line.
打印一行 "=== 标题 ===" 分隔线。
参数：
 - parts (*string)：分隔线中间的标题
-/
void section(*string parts) {
    _emit(INFO, "INFO", "=== " + _join(parts) + " ===");
}

// ============ assert（不抛） ============
/-
Counts a pass or a fail; it never throws, so the test keeps running.
记一次断言的通过或失败，不会抛异常，测试可以继续跑。
参数：
 - cond (bool)：断言条件
 - parts (*string)：失败时打印的说明
-/
void assert(bool cond, *string parts) {
    if (cond) {
        vox_log_count_pass();
        return;
    }
    vox_log_count_fail();
    _emit(ERROR, "ERROR", "ASSERTION FAILED: " + _join(parts));
}

// ============ assertFatal（抛） ============
/-
Like assert, but a failure raises ValueException right away.
和 assert 一样，但失败会立刻抛 ValueException，适合"失败就停"。
参数：
 - cond (bool)：断言条件
 - parts (*string)：失败时打印的说明
异常：
 - ValueException：断言失败时抛出
-/
void assertFatal(bool cond, *string parts) {
    if (cond) {
        vox_log_count_pass();
        return;
    }
    vox_log_count_fail();
    string msg = _join(parts);
    _emit(ERROR, "ERROR", "ASSERTION FAILED: " + msg);
    raise ValueException("assertion failed: " + msg);
}

// ============ 文件输出（异步） ============
/-
Sends the log to a file; mode must be "append" or "write".
把日志写到文件，mode 只能是 "append" 或 "write"。
参数：
 - file (File)：目标文件
 - mode (string)：append 追加，write 覆盖
-/
void toFile(File file,
            string mode -> edit.Literal["append", "write"]
                         & edit.Equal["append", "write"]) {
    string path = file.path();
    if (mode == "write") {
        file.write("");
    } else {
        if (!file.isExists()) { file.create(); }
    }
    if (!vox_log_open(path, mode == "append")) {
        _file = "";
        raise IOException("log: cannot open log file: " + path);
    }
    _file = path;
}

/-
True when a log file is currently open for output.
当前是否已经打开了日志文件。
-/
bool isFileOpen() {
    if (_file == "") { return false; }
    return vox_log_is_open();
}

/-
Switches output back to the console and closes the log file.
切回控制台输出，并关闭日志文件。
-/
void toConsole() {
    if (_file != "") {
        vox_log_close();
        _file = "";
    }
}

// 手动 flush（一般不用——后台线程每 100ms 自动 flush）
/-
Forces buffered lines out to disk; usually you do not need this.
把缓冲区里的日志立刻写盘，一般不需要手动调用。
-/
void flush() {
    vox_log_flush();
}
