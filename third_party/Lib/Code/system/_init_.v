/-
`system` – talk to the operating system: run commands, read environment variables,
inspect the machine, sleep, and juggle files and paths.

`system`——和操作系统打交道的小入口：跑命令、读环境变量、查看机器信息、休眠、操作文件和路径。
-/

using Code;
using voxSystemFor;

// ===================== 外部 C++ 绑定 =====================
extern {
    string    vox_sys_run_command(string cmd);
    int       vox_sys_run_command_exit_code(string cmd);
    string    vox_sys_get_system_type();
    string    vox_sys_get_env(string key);
    void      vox_sys_set_env(string key, string value);
    string    vox_sys_get_cwd();
    bool      vox_sys_chdir(string path);
    void      vox_sys_exit(int code);

    string    vox_sys_get_sep();
    string    vox_sys_get_pathsep();
    string    vox_sys_get_linesep();
    string    vox_sys_get_name();
    List<int> vox_sys_urandom(int size);
    string    vox_sys_get_temp_dir();
    int       vox_sys_get_pid();
    
    int       vox_sys_open_file(string path, int flags);
    void      vox_sys_close_file(int fd);
    string    vox_sys_read_fd(int fd, int size);

    // 环境变量扩展
    bool      vox_sys_has_env(string key);
    void      vox_sys_unset_env(string key);
    void      vox_sys_append_env(string name, string value, string sep);
    void      vox_sys_prepend_env(string name, string value, string sep);
    string    vox_sys_expand_env(string text);
    Dict<string, string> vox_sys_get_all_env();

    // 进程 / 命令行参数
    int       vox_sys_get_parent_pid();
    FinalList<string> vox_sys_get_args();
    int       vox_sys_get_arg_count();
    string    vox_sys_get_program_name();

    // 系统信息
    string    vox_sys_get_architecture();
    bool      vox_sys_is_64bit();
    int       vox_sys_get_cpu_count();
    int       vox_sys_get_page_size();
    int64     vox_sys_get_total_memory();
    int64     vox_sys_get_available_memory();
    int       vox_sys_get_screen_width();
    int       vox_sys_get_screen_height();
    int       vox_sys_get_screen_work_width();
    int       vox_sys_get_screen_work_height();
    int       vox_sys_get_screen_count();
    double    vox_sys_get_screen_scale();
    int64     vox_sys_get_uptime_ms();
    string    vox_sys_get_host_name();
    string    vox_sys_get_user_name();
    string    vox_sys_get_home_dir();
    string    vox_sys_get_config_dir();

    // 时间
    int64     vox_sys_now_millis();
    int64     vox_sys_now_micros();
    int64     vox_sys_now_nanos();
    int64     vox_sys_monotonic_millis();
    int64     vox_sys_monotonic_nanos();
    void      vox_sys_sleep_ms(int ms);
    void      vox_sys_sleep_micros(int us);

    // 文件系统
    bool      vox_sys_path_exists(string path);
    bool      vox_sys_is_file(string path);
    bool      vox_sys_is_directory(string path);
    bool      vox_sys_create_dir(string path);
    bool      vox_sys_create_dirs(string path);
    bool      vox_sys_remove_file(string path);
    bool      vox_sys_remove_dir(string path);
    bool      vox_sys_remove_all(string path);
    bool      vox_sys_rename_path(string from, string to);
    bool      vox_sys_copy_file(string from, string to, bool overwrite);
    bool      vox_sys_copy_dir(string from, string to);
    int64     vox_sys_file_size(string path);
    List<string> vox_sys_list_dir(string path);
    List<string> vox_sys_list_dir_recursive(string path);
    string    vox_sys_absolute_path(string path);
    string    vox_sys_canonical_path(string path);
    string    vox_sys_join_path(string a, string b);
    string    vox_sys_parent_path(string path);
    string    vox_sys_file_name(string path);
    string    vox_sys_file_extension(string path);
    string    vox_sys_file_stem(string path);

    // 标准输出 / 输入
    void      vox_sys_write_stdout(string text);
    void      vox_sys_write_stderr(string text);
    string    vox_sys_read_stdin_line();
}

// ===================== 对外 API =====================

/-
Runs a shell command and returns everything it printed.

Args:
 - command (string): the command line to run

Returns:
 - string: the command's terminal output

执行系统命令，并返回命令的终端输出结果。

参数：
 - command (string)：要执行的命令行

返回：
 - string：命令的终端输出
-/
string runCommand(string command) {
    return vox_sys_run_command(command);
}

/-
Runs a shell command, drops its output, and gives you the exit code (0 usually means success).

Args:
 - command (string): the command line to run

Returns:
 - int: the process exit code

执行系统命令，忽略输出，返回退出码（0 通常表示成功）。

参数：
 - command (string)：要执行的命令行

返回：
 - int：进程的退出码
-/
int runCommandExitCode(string command) {
    return vox_sys_run_command_exit_code(command);
}

/-
Tells which operating system you are on: "windows", "linux", "macos", "android" or "ios".

Returns:
 - string: the operating system name

获取当前操作系统类型（"windows", "linux", "macos", "android", "ios"）。

返回：
 - string：操作系统名
-/
string getSystemType() {
    return vox_sys_get_system_type();
}

/-
Reads an environment variable; a missing one comes back as an empty string.

Args:
 - key (string): the variable name

Returns:
 - string: the value, or "" when it is not set

获取环境变量，不存在时返回空字符串。

参数：
 - key (string)：变量名

返回：
 - string：变量的值，不存在时为空字符串
-/
string getEnv(string key) {
    return vox_sys_get_env(key);
}

/-
Sets an environment variable for the current process.

Args:
 - key (string): the variable name
 - value (string): the value to store

设置环境变量。

参数：
 - key (string)：变量名
 - value (string)：要设置的值
-/
void setEnv(string key, string value) {
    vox_sys_set_env(key, value);
}

/-
Returns the current working directory as an absolute path.

Returns:
 - string: the working directory

获取当前工作目录的绝对路径。

返回：
 - string：当前工作目录
-/
string getCwd() {
    return vox_sys_get_cwd();
}

/-
Switches the process working directory.

Args:
 - path (string): the directory to switch to

Returns:
 - bool: true when the switch worked

切换当前工作目录。

参数：
 - path (string)：要切换到的目录

返回：
 - bool：切换成功时为 true
-/
bool chdir(string path) {
    return vox_sys_chdir(path);
}

// ===================== 系统常量 =====================
/-
The path separator for this platform: "/" or a backslash.
路径分隔符："/" 或反斜杠。
-/
const string systemSep = vox_sys_get_sep();

/-
The separator between entries in environment lists such as PATH: ":" or ";".
环境变量列表（如 PATH）里的分隔符：":" 或 ";"。
-/
const string systemPathsep = vox_sys_get_pathsep();

/-
The line ending for this platform: a newline or a carriage return plus newline.
换行符：换行（LF）或回车加换行（CRLF）。
-/
const string systemLinesep = vox_sys_get_linesep();

/-
The low-level OS family name: "posix" or "nt".
操作系统族名："posix" 或 "nt"。
-/
const string systemName = vox_sys_get_name();

// ===================== 系统 API =====================

/-
Generates cryptographically secure random bytes.

Args:
 - size (int): how many bytes you want

Returns:
 - int[]: the random bytes, as a binary string

生成指定长度的加密安全随机字节（返回二进制字符串）。

参数：
 - size (int)：需要的字节数

返回：
 - int[]：随机字节，二进制字符串形式
-/
int[] urandom(int size) {
    return vox_sys_urandom(size);
}

/-
Returns the operating system's temporary directory.

Returns:
 - string: the temp directory path

获取当前操作系统的临时目录。

返回：
 - string：临时目录路径
-/
string getTempDir() {
    return vox_sys_get_temp_dir();
}

/-
Returns the current process id.

Returns:
 - int: this process's id

获取当前进程 ID。

返回：
 - int：当前进程的 ID
-/
int getPid() {
    return vox_sys_get_pid();
}

/-
Opens a file and hands back a file descriptor.

Args:
 - path (string): the file to open
 - flags (int): 0 = read-only, 1 = write, 2 = read/write

Returns:
 - int: the file descriptor

打开文件并返回文件描述符（flag 0=只读，1=写，2=读写）。

参数：
 - path (string)：要打开的文件
 - flags (int)：0=只读，1=写，2=读写

返回：
 - int：文件描述符
-/
int openFile(string path, int flags=0) {
    return vox_sys_open_file(path, flags);
}

/-
Closes a file descriptor.

Args:
 - fd (int): the descriptor to close

关闭文件描述符。

参数：
 - fd (int)：要关闭的描述符
-/
void closeFile(int fd) {
    vox_sys_close_file(fd);
}

/-
Reads bytes from an open file descriptor.

Args:
 - fd (int): the descriptor returned by `openFile`
 - size (int): how many bytes to read

Returns:
 - string: the bytes that were read

从文件描述符读取指定字节数。

参数：
 - fd (int)：`openFile` 返回的描述符
 - size (int)：要读取的字节数

返回：
 - string：读到的字节内容
-/
string readFd(int fd, int size) {
    return vox_sys_read_fd(fd, size);
}

/-
Ends the program immediately with the given status code.

Args:
 - code (int): the exit status; 0 usually means success

立即退出程序，并返回状态码。

参数：
 - code (int)：退出状态码，0 通常表示成功
-/
void exit(int code) {
    vox_sys_exit(code);
}

// ===================== 环境变量扩展 =====================

/-
Tells whether an environment variable exists.

Args:
 - key (string): the variable name

Returns:
 - bool: true when it is set

判断环境变量是否存在。

参数：
 - key (string)：变量名

返回：
 - bool：存在时为 true
-/
bool hasEnv(string key) {
    return vox_sys_has_env(key);
}

/-
Removes an environment variable.

Args:
 - key (string): the variable name

删除环境变量。

参数：
 - key (string)：变量名
-/
void unsetEnv(string key) {
    vox_sys_unset_env(key);
}

/-
Appends `value` to the environment variable `name`, skipping it when already present.

Args:
 - name (string): the variable name
 - value (string): the text to append
 - sep (string): separator to use; the system PATH separator by default

把 value 追加到环境变量 name 的末尾（默认使用系统 PATH 分隔符；已存在则不重复添加）。

参数：
 - name (string)：变量名
 - value (string)：要追加的内容
 - sep (string)：分隔符，默认使用系统 PATH 分隔符
-/
void appendEnv(string name, string value, string sep="") {
    vox_sys_append_env(name, value, sep);
}

/-
Puts `value` at the front of the environment variable `name`, skipping it when already present.

Args:
 - name (string): the variable name
 - value (string): the text to prepend
 - sep (string): separator to use; the system PATH separator by default

把 value 插到环境变量 name 的最前面（默认使用系统 PATH 分隔符；已存在则不重复添加）。

参数：
 - name (string)：变量名
 - value (string)：要插入的内容
 - sep (string)：分隔符，默认使用系统 PATH 分隔符
-/
void prependEnv(string name, string value, string sep="") {
    vox_sys_prepend_env(name, value, sep);
}

/-
Expands %VAR% / $VAR / ${VAR} placeholders inside `text`.

Args:
 - text (string): text that may contain variable placeholders

Returns:
 - string: the expanded text

展开字符串中的 %VAR% / $VAR / ${VAR} 环境变量。

参数：
 - text (string)：可能包含变量占位符的文本

返回：
 - string：展开后的文本
-/
string expandEnv(string text) {
    return vox_sys_expand_env(text);
}

/-
Returns every environment variable as a key-to-value map.

Returns:
 - Dict<string, string>: all environment variables

获取全部环境变量（键 → 值）。

返回：
 - Dict<string, string>：所有环境变量
-/
Dict<string, string> getAllEnv() {
    return vox_sys_get_all_env();
}

// ===================== 进程 / 命令行参数 =====================

/-
Returns the parent process id (Toolhelp on Windows, getppid on POSIX).

Returns:
 - int: the parent process id

获取父进程 ID（Windows 使用 Toolhelp，POSIX 使用 getppid）。

返回：
 - int：父进程 ID
-/
int getParentPid() {
    return vox_sys_get_parent_pid();
}

/-
Returns the command line arguments, without the program's own path.

Returns:
 - FinalList<string>: the arguments

获取命令行参数（不包含程序自身路径）。

返回：
 - FinalList<string>：命令行参数
-/
FinalList<string> getArgs() {
    return vox_sys_get_args();
}

/-
Returns how many command line arguments were given, not counting the program itself.

Returns:
 - int: the argument count

获取命令行参数数量（不包含程序自身）。

返回：
 - int：参数数量
-/
int getArgCount() {
    return vox_sys_get_arg_count();
}

/-
Returns argv[0] as the program saw it — possibly relative, possibly absolute.

Returns:
 - string: the program name as launched

获取程序启动时的 argv[0]（可能是相对路径，也可能是完整路径）。

返回：
 - string：启动时的程序名
-/
string getProgramName() {
    return vox_sys_get_program_name();
}

// ===================== 系统信息 =====================

/-
Returns the CPU architecture: x86_64 / x86 / arm64 / arm / unknown.

Returns:
 - string: the architecture name

获取 CPU 架构（x86_64 / x86 / arm64 / arm / unknown）。

返回：
 - string：架构名
-/
string getArchitecture() {
    return vox_sys_get_architecture();
}

/-
Tells whether this process is 64-bit.

Returns:
 - bool: true for a 64-bit process

当前进程是否 64 位。

返回：
 - bool：64 位进程时为 true
-/
bool is64Bit() {
    return vox_sys_is_64bit();
}

/-
Returns the number of logical CPU cores.

Returns:
 - int: the core count

获取逻辑 CPU 核心数。

返回：
 - int：核心数
-/
int getCpuCount() {
    return vox_sys_get_cpu_count();
}

/-
Returns the memory page size in bytes.

Returns:
 - int: the page size

获取内存页大小（字节）。

返回：
 - int：页大小
-/
int getPageSize() {
    return vox_sys_get_page_size();
}

/-
Returns the total physical memory in bytes.

Returns:
 - int64: total memory in bytes

获取物理内存总量（字节）。

返回：
 - int64：总内存字节数
-/
int64 getTotalMemory() {
    return vox_sys_get_total_memory();
}

/-
Returns the currently available physical memory in bytes.

Returns:
 - int64: available memory in bytes

获取当前可用物理内存（字节）。

返回：
 - int64：可用内存字节数
-/
int64 getAvailableMemory() {
    return vox_sys_get_available_memory();
}

/-
Returns the used physical memory in bytes, computed from total minus available.

Returns:
 - int64: used memory in bytes, or 0 when it cannot be read

获取已用物理内存（字节；无法获取时返回 0）。

返回：
 - int64：已用内存字节数，无法获取时为 0
-/
int64 getUsedMemory() {
    int64 total = vox_sys_get_total_memory();
    int64 available = vox_sys_get_available_memory();
    if (total <= 0 || available < 0) return 0;
    int64 used = total - available;
    return used < 0 ? 0 : used;
}

/-
Returns the primary display width in pixels.

返回主显示器宽度（像素）。
-/
int getScreenWidth() {
    return vox_sys_get_screen_width();
}

/-
Returns the primary display height in pixels.

返回主显示器高度（像素）。
-/
int getScreenHeight() {
    return vox_sys_get_screen_height();
}

/-
Returns the usable desktop width (excluding the taskbar).

返回可用桌面宽度（不含任务栏）。
-/
int getScreenWorkWidth() {
    return vox_sys_get_screen_work_width();
}

/-
Returns the usable desktop height (excluding the taskbar).

返回可用桌面高度（不含任务栏）。
-/
int getScreenWorkHeight() {
    return vox_sys_get_screen_work_height();
}

/-
Returns the number of connected displays.

返回已连接显示器数量。
-/
int getScreenCount() {
    return vox_sys_get_screen_count();
}

/-
Returns the primary display scale factor (1.0 = 96 DPI).

返回主显示器缩放比例（1.0 = 96 DPI）。
-/
double getScreenScale() {
    return vox_sys_get_screen_scale();
}

/-
Returns how long the system has been running, in milliseconds.

Returns:
 - int64: uptime in milliseconds

获取系统已运行时间（毫秒）。

返回：
 - int64：运行时长（毫秒）
-/
int64 getUptimeMs() {
    return vox_sys_get_uptime_ms();
}

/-
Returns the system boot time as a Unix timestamp in milliseconds.

Returns:
 - int64: the boot timestamp, or 0 when it cannot be read

获取系统启动时间（Unix 毫秒时间戳；无法获取时返回 0）。

返回：
 - int64：启动时间戳，无法获取时为 0
-/
int64 getBootTimeMs() {
    int64 up = vox_sys_get_uptime_ms();
    if (up <= 0) return 0;
    return vox_sys_now_millis() - up;
}

/-
Returns the computer's host name.

Returns:
 - string: the host name

获取计算机名。

返回：
 - string：计算机名
-/
string getHostName() {
    return vox_sys_get_host_name();
}

/-
Returns the current user's name.

Returns:
 - string: the user name

获取当前用户名。

返回：
 - string：用户名
-/
string getUserName() {
    return vox_sys_get_user_name();
}

/-
Returns the user's home directory.

Returns:
 - string: the home directory path

获取用户主目录。

返回：
 - string：主目录路径
-/
string getHomeDir() {
    return vox_sys_get_home_dir();
}

/-
Returns the user's config directory: %APPDATA% on Windows, $XDG_CONFIG_HOME or
~/.config on Unix-like systems.

Returns:
 - string: the config directory path

获取用户配置目录（Windows: %APPDATA%；类 Unix: $XDG_CONFIG_HOME 或 ~/.config）。

返回：
 - string：配置目录路径
-/
string getConfigDir() {
    return vox_sys_get_config_dir();
}

// ===================== 时间 =====================

/-
Returns the current Unix timestamp in milliseconds.

Returns:
 - int64: milliseconds since the Unix epoch

当前 Unix 时间戳（毫秒）。

返回：
 - int64：Unix 纪元以来的毫秒数
-/
int64 nowMillis() {
    return vox_sys_now_millis();
}

/-
Returns the current Unix timestamp in microseconds.

Returns:
 - int64: microseconds since the Unix epoch

当前 Unix 时间戳（微秒）。

返回：
 - int64：Unix 纪元以来的微秒数
-/
int64 nowMicros() {
    return vox_sys_now_micros();
}

/-
Returns the current Unix timestamp in nanoseconds.

Returns:
 - int64: nanoseconds since the Unix epoch

当前 Unix 时间戳（纳秒）。

返回：
 - int64：Unix 纪元以来的纳秒数
-/
int64 nowNanos() {
    return vox_sys_now_nanos();
}

/-
Returns a monotonic clock reading in milliseconds, great for measuring elapsed time.

Returns:
 - int64: monotonic milliseconds

单调时钟（毫秒，适合测耗时）。

返回：
 - int64：单调递增的毫秒数
-/
int64 monotonicMillis() {
    return vox_sys_monotonic_millis();
}

/-
Returns a monotonic clock reading in nanoseconds, great for measuring elapsed time.

Returns:
 - int64: monotonic nanoseconds

单调时钟（纳秒，适合测耗时）。

返回：
 - int64：单调递增的纳秒数
-/
int64 monotonicNanos() {
    return vox_sys_monotonic_nanos();
}

/-
Pauses the program for the given number of milliseconds.

Args:
 - ms (int): how long to sleep

休眠指定毫秒。

参数：
 - ms (int)：休眠时长（毫秒）
-/
void sleepMs(int ms) {
    vox_sys_sleep_ms(ms);
}

/-
Pauses the program for the given number of microseconds.

Args:
 - us (int): how long to sleep

休眠指定微秒。

参数：
 - us (int)：休眠时长（微秒）
-/
void sleepMicros(int us) {
    vox_sys_sleep_micros(us);
}

// ===================== 文件系统 =====================

/-
Checks whether a path exists — file, directory, symlink, anything.

Args:
 - path (string): the path to check

Returns:
 - bool: true when something is there

路径是否存在（文件、目录、符号链接等）。

参数：
 - path (string)：要检查的路径

返回：
 - bool：存在时为 true
-/
bool pathExists(string path) {
    return vox_sys_path_exists(path);
}

/-
Checks whether a path is a regular file.

Args:
 - path (string): the path to check

Returns:
 - bool: true when it is a regular file

是否是普通文件。

参数：
 - path (string)：要检查的路径

返回：
 - bool：是普通文件时为 true
-/
bool isFile(string path) {
    return vox_sys_is_file(path);
}

/-
Checks whether a path is a directory.

Args:
 - path (string): the path to check

Returns:
 - bool: true when it is a directory

是否是目录。

参数：
 - path (string)：要检查的路径

返回：
 - bool：是目录时为 true
-/
bool isDirectory(string path) {
    return vox_sys_is_directory(path);
}

/-
Creates a single directory; the parent must already exist.

Args:
 - path (string): the directory to create

Returns:
 - bool: true on success

创建单个目录（父目录必须存在）。

参数：
 - path (string)：要创建的目录

返回：
 - bool：成功时为 true
-/
bool createDir(string path) {
    return vox_sys_create_dir(path);
}

/-
Creates a directory and any missing parents, like `mkdir -p`.

Args:
 - path (string): the directory to create

Returns:
 - bool: true on success

递归创建目录（等价于 mkdir -p）。

参数：
 - path (string)：要创建的目录

返回：
 - bool：成功时为 true
-/
bool createDirs(string path) {
    return vox_sys_create_dirs(path);
}

/-
Deletes a regular file.

Args:
 - path (string): the file to delete

Returns:
 - bool: true on success

删除普通文件。

参数：
 - path (string)：要删除的文件

返回：
 - bool：成功时为 true
-/
bool removeFile(string path) {
    return vox_sys_remove_file(path);
}

/-
Deletes an empty directory (use `removeAll` for non-empty ones).

Args:
 - path (string): the directory to delete

Returns:
 - bool: true on success

删除空目录（非空请用 `removeAll`）。

参数：
 - path (string)：要删除的目录

返回：
 - bool：成功时为 true
-/
bool removeDir(string path) {
    return vox_sys_remove_dir(path);
}

/-
Recursively deletes a directory or a file.

Args:
 - path (string): what to delete

Returns:
 - bool: true on success

递归删除目录或文件。

参数：
 - path (string)：要删除的目标

返回：
 - bool：成功时为 true
-/
bool removeAll(string path) {
    return vox_sys_remove_all(path);
}

/-
Renames or moves a file or directory.

Args:
 - from (string): the current path
 - to (string): the new path

Returns:
 - bool: true on success

重命名/移动文件或目录。

参数：
 - from (string)：当前路径
 - to (string)：新路径

返回：
 - bool：成功时为 true
-/
bool renamePath(string from, string to) {
    return vox_sys_rename_path(from, to);
}

/-
Copies a file; with `overwrite` false it fails when the destination exists.

Args:
 - from (string): the source file
 - to (string): the destination file
 - overwrite (bool): whether an existing destination may be replaced

Returns:
 - bool: true on success

复制文件（overwrite=false 时目标存在则失败）。

参数：
 - from (string)：源文件
 - to (string)：目标文件
 - overwrite (bool)：是否允许覆盖已存在的目标

返回：
 - bool：成功时为 true
-/
bool copyFile(string from, string to, bool overwrite=true) {
    return vox_sys_copy_file(from, to, overwrite);
}

/-
Recursively copies a directory.

Args:
 - from (string): the source directory
 - to (string): the destination directory

Returns:
 - bool: true on success

递归复制目录。

参数：
 - from (string)：源目录
 - to (string)：目标目录

返回：
 - bool：成功时为 true
-/
bool copyDir(string from, string to) {
    return vox_sys_copy_dir(from, to);
}

/-
Returns a file's size in bytes.

Args:
 - path (string): the file to measure

Returns:
 - int64: the size in bytes, or -1 when it cannot be read

获取文件大小（字节；失败返回 -1）。

参数：
 - path (string)：要测量大小的文件

返回：
 - int64：字节数，读取失败时为 -1
-/
int64 fileSize(string path) {
    return vox_sys_file_size(path);
}

/-
Lists a directory's entries as full paths.

Args:
 - path (string): the directory to list

Returns:
 - List<string>: the entries, as full paths

列出目录内容（返回完整路径列表）。

参数：
 - path (string)：要列出的目录

返回：
 - List<string>：目录项，都是完整路径
-/
List<string> listDir(string path) {
    return vox_sys_list_dir(path);
}

/-
Returns the absolute path without resolving symlinks.

Args:
 - path (string): the path to resolve

Returns:
 - string: the absolute path

获取绝对路径（不解析符号链接）。

参数：
 - path (string)：要转换的路径

返回：
 - string：绝对路径
-/
string absolutePath(string path) {
    return vox_sys_absolute_path(path);
}

/-
Returns the canonical path, resolving symlinks and removing "." and ".." parts.

Args:
 - path (string): the path to resolve

Returns:
 - string: the canonical path

获取规范路径（解析符号链接、去除 . 和 ..）。

参数：
 - path (string)：要转换的路径

返回：
 - string：规范路径
-/
string canonicalPath(string path) {
    return vox_sys_canonical_path(path);
}

/-
Joins two path pieces into one path.

Args:
 - a (string): the first piece
 - b (string): the second piece

Returns:
 - string: the joined path

拼接两个路径片段。

参数：
 - a (string)：第一段
 - b (string)：第二段

返回：
 - string：拼接后的路径
-/
string joinPath(string a, string b) {
    return vox_sys_join_path(a, b);
}

/-
Joins three path pieces into one path.

Args:
 - a (string): the first piece
 - b (string): the second piece
 - c (string): the third piece

Returns:
 - string: the joined path

拼接三个路径片段。

参数：
 - a (string)：第一段
 - b (string)：第二段
 - c (string)：第三段

返回：
 - string：拼接后的路径
-/
string joinPath(string a, string b, string c) {
    return vox_sys_join_path(vox_sys_join_path(a, b), c);
}

/-
Joins four path pieces into one path.

Args:
 - a (string): the first piece
 - b (string): the second piece
 - c (string): the third piece
 - d (string): the fourth piece

Returns:
 - string: the joined path

拼接四个路径片段。

参数：
 - a (string)：第一段
 - b (string)：第二段
 - c (string)：第三段
 - d (string)：第四段

返回：
 - string：拼接后的路径
-/
string joinPath(string a, string b, string c, string d) {
    return vox_sys_join_path(vox_sys_join_path(vox_sys_join_path(a, b), c), d);
}

/-
Returns the parent directory of a path.

Args:
 - path (string): the path to inspect

Returns:
 - string: the parent path

获取父目录路径。

参数：
 - path (string)：要查看的路径

返回：
 - string：父目录路径
-/
string parentPath(string path) {
    return vox_sys_parent_path(path);
}

/-
Returns the file name of a path, extension included.

Args:
 - path (string): the path to inspect

Returns:
 - string: the file name

获取文件名（含扩展名）。

参数：
 - path (string)：要查看的路径

返回：
 - string：文件名
-/
string fileName(string path) {
    return vox_sys_file_name(path);
}

/-
Returns the extension of a path, dot included.

Args:
 - path (string): the path to inspect

Returns:
 - string: the extension such as ".txt", or "" when there is none

获取扩展名（含点，如 ".txt"；无扩展名返回空串）。

参数：
 - path (string)：要查看的路径

返回：
 - string：类似 ".txt" 的扩展名，没有时为空字符串
-/
string fileExtension(string path) {
    return vox_sys_file_extension(path);
}

/-
Returns the file name with its extension removed.

Args:
 - path (string): the path to inspect

Returns:
 - string: the name without the extension

获取去掉扩展名的文件名。

参数：
 - path (string)：要查看的路径

返回：
 - string：不含扩展名的文件名
-/
string fileStem(string path) {
    return vox_sys_file_stem(path);
}

// ===================== 标准输出 / 输入 =====================

/-
Writes text to standard output and flushes it right away.

Args:
 - text (string): the text to write

向标准输出写文本（自动 flush）。

参数：
 - text (string)：要写入的文本
-/
void writeStdout(string text) {
    vox_sys_write_stdout(text);
}

/-
Writes text to standard error and flushes it right away.

Args:
 - text (string): the text to write

向标准错误写文本（自动 flush）。

参数：
 - text (string)：要写入的文本
-/
void writeStderr(string text) {
    vox_sys_write_stderr(text);
}

/-
Reads one line from standard input, printing `prompt` first when it is not empty.

Args:
 - prompt (string): optional text shown before reading

Returns:
 - string: the line the user typed

从标准输入读一行；可以先输出提示文字。

参数：
 - prompt (string)：读取前显示的提示文字，可以留空

返回：
 - string：用户输入的一行
-/
string readLine(string prompt="") {
    if (prompt.size() > 0) vox_sys_write_stdout(prompt);
    return vox_sys_read_stdin_line();
}

/-
Sets the variable when it is missing, otherwise appends the value with the separator.
It is an alias of `appendEnv`.

Args:
 - name (string): the variable name
 - value (string): the text to add
 - sep (string): separator to use; the system PATH separator by default

addEnv 是 appendEnv 的别名：不存在则设置，存在则按分隔符追加（已存在则不重复）。

参数：
 - name (string)：变量名
 - value (string)：要添加的内容
 - sep (string)：分隔符，默认使用系统 PATH 分隔符
-/
void addEnv(string name, string value, string sep="") {
    appendEnv(name, value, sep);
}

/-
Removes an environment variable; it is an alias of `unsetEnv`.

Args:
 - name (string): the variable name

removeEnv 是 unsetEnv 的别名。

参数：
 - name (string)：变量名
-/
void removeEnv(string name) {
    unsetEnv(name);
}
/-
Recursively lists every file and folder under a directory, as full paths.

Args:
 - path (string): the directory to walk

Returns:
 - List<string>: every entry, as full paths

递归列出目录下所有子文件和子文件夹（返回完整路径列表）。

参数：
 - path (string)：要遍历的目录

返回：
 - List<string>：所有条目，都是完整路径
-/
List<string> listDirRecursive(string path) {
    return vox_sys_list_dir_recursive(path);
}