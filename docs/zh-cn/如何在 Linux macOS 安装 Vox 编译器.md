# 如何在 Linux / macOS 安装 Vox 编译器

本文对应 Vox **2.5.0**。Linux 使用 x86_64 ELF 主程序，macOS 使用 x86_64 Mach-O 主程序；Windows 的 `vox.exe` 安装程序（Inno Setup）不能用于这两个系统。

## 1. 下载安装包

从编译器的 `release/` 目录取得对应平台的压缩包（发布时由打包脚本生成）：

```text
release/
  VoxCompiler-2.5.0-linux-x64.tar.gz
  VoxCompiler-2.5.0-macos-x64.tar.gz
```

Linux 示例：把 `VoxCompiler-2.5.0-linux-x64.tar.gz` 下载/复制到目标机器，例如：

```sh
mkdir -p ~/vox-install
cd ~/vox-install
# 把 VoxCompiler-2.5.0-linux-x64.tar.gz 放到这个目录
ls VoxCompiler-2.5.0-linux-x64.tar.gz
```

## 2. 安装前准备

### Linux x86_64

Vox 的主机编译器来自系统 PATH，需要以下任一 C++ 编译器：

```sh
command -v g++ || command -v clang++ || command -v c++
```

Debian/Ubuntu 可安装：

```sh
sudo apt-get update
sudo apt-get install -y build-essential
```

如果要运行用 `Code.window` / `--gui` 构建的 Linux GUI 程序，目标系统需要 Wayland 桌面库（`libwayland-client.so.0`、`libxkbcommon.so.0`、`libdecor-0.so.0`）或 X11 运行库（`libX11.so.6`、`libXext.so.6`）；普通 Ubuntu GNOME 桌面两者都自带。SDL3 会优先使用原生 Wayland，也可在 X11/XWayland 下运行。只做无 GUI 的控制台程序则不需要这些库。

Linux 主机版（`vox-linux`）的 `window.Music` / `window.Sound` 真实播放和 `window.Video` 解码/绘制使用系统的 FFmpeg 库与 OpenGL。请在 Debian/Ubuntu 上安装对应开发包（当前已在 Ubuntu 26.04.1、FFmpeg 8.0.1 验证）：

```sh
sudo apt-get install -y libavformat-dev libavcodec-dev libavutil-dev libswscale-dev libswresample-dev libgl-dev
```

从 Windows 主机交叉构建的 Linux 程序同样使用真实 FFmpeg（构建时用包内导入库），目标系统需要 FFmpeg 8 共享运行库和 Mesa `libGL.so.1`，例如：

```sh
sudo apt-get install -y ffmpeg libgl1
```

Windows→Linux 交叉构建的 ELF GUI 已在 Ubuntu 26.04.1 上实测 WAV 音频播放、MP4 解码与窗口绘制。

### macOS x86_64

需要 Xcode Command Line Tools 提供的 `clang++`：

```sh
xcode-select --install
command -v clang++
```

当前构建包是 x86_64 Mach-O：Intel Mac 可直接运行；Apple Silicon 上需要通过 Rosetta 2 或自行重新构建，尚未验证原生 arm64。

macOS x86_64 主机版已使用真实的 FFmpeg 8.0.1 动态库与 SDL3.framework 音频后端（旧的 `libvox_avstub.a` 占位库已移除），不再需要系统另装 FFmpeg 才能运行 `window.Music`/`window.Sound`/`window.Video`；构建出的程序会把 FFmpeg dylibs 复制到可执行文件旁。已在 macOS 13.4.1 x86_64 真机验证 WAV 解码/播放（`music-playing true`）以及 H.264/AAC MP4 解码与帧绘制（`video-frame 320 240 nonblack 1040`）。Universal 控制台/GUI 已可手工用 `clang++ -arch arm64` 包装器 + lipo 构建（x86_64 slice 已运行；arm64 slice 仅编译/lipo 验证，尚未在 Apple Silicon 执行）；安装包当前仍为 x86_64。

## 3. 解压并运行安装脚本

Linux 和 macOS 的安装脚本用法相同：

```sh
tar -xzf VoxCompiler-2.5.0-linux-x64.tar.gz   # macOS 换成 -macos-x64.tar.gz
cd VoxCompiler-2.5.0-linux-x64                # 按实际解压出的目录名进入；若当前目录已经是解压内容则不需要 cd
sh install.sh
```

如果压缩包直接解压到了当前目录，确认当前目录能看到：

```text
install.sh
Lib/
Template/
vox
```

然后执行 `sh install.sh`。

### 默认安装路径

`install.sh` 默认做以下事情：

| 内容 | 默认路径 |
|---|---|
| 编译器主程序、运行时和模板 | `~/.local/share/vox/` |
| 所有 `Lib/` 运行时源码和跨平台库 | `~/.local/share/vox/Lib/` |
| 命令入口 | `~/.local/bin/vox` → `~/.local/share/vox/vox` 的符号链接 |

也可以自定义目录：

```sh
VOX_INSTALL_DIR="$HOME/opt/vox" VOX_BIN_DIR="$HOME/bin" sh install.sh
```

`VOX_INSTALL_DIR` 是安装目录，`VOX_BIN_DIR` 是放 `vox` 命令链接的目录。

## 4. 让 `vox` 进入 PATH

如果 `~/.local/bin` 已经在 PATH 中，直接检查：

```sh
vox --version
```

否则把下面一行加入 shell 配置（Bash 用 `~/.bashrc`，Zsh 用 `~/.zshrc`）：

```sh
export PATH="$HOME/.local/bin:$PATH"
```

然后重新打开终端，或运行：

```sh
source ~/.bashrc    # Zsh 用 source ~/.zshrc
```

确认：

```sh
vox --version       # 应输出 2.5.0
vox compile list
```

`vox compile list` 应显示当前主机目标为 `linux` 或 `macos`，且 `default` 使用 host 编译器。

## 5. 安装后如何构建

主机目标（例如在 Linux 上构建 Linux、macOS 上构建 macOS）不需要再下载交叉编译器：

```sh
vox build main.v
vox build main.v --gui
```

Linux GUI 支持原生 Wayland 和 X11/XWayland，分别需要对应的桌面运行库；macOS GUI 输出会生成 `.app` 并把 `SDL3.framework` 复制到其 `Contents/MacOS/` 目录。

### 在当前主机上运行和热重载

Linux 主机上的 `vox run` 与 `vox run --hot` 已在真实 Ubuntu 26.04.1 x86_64（GCC 15.2）中验证：普通控制台程序和 `Code.window` GUI 都可以编译、显示窗口并运行；`--hot` 使用 POSIX runner 和 `vox_app_*.so`，修改源码后会在当前程序运行期间重启并执行新版本（控制台 3 秒循环程序输出切换为 `hot-v2`/`done-v2`，GUI 窗口从 v1 红色变为 v2 绿色）；`--point-check` 能捕获故意制造的悬空指针 SIGSEGV 并输出 `PointCheckException`，`--hot --point-check` 同样可用；GUI 的 `--point-check` 以及 `--hot --point-check` 均能正常映射窗口并在修改源码后重载。

第一次运行会在当前主机重新编译模块缓存（安装包故意不包含 Windows 的 `prebuilt` / `.voxcache`），之后同一程序通常很快。macOS 的 POSIX 热宿主、`.dylib` 和 `-dynamiclib` 路径也已在真实 macOS 13.4.1 x86_64 VM 上验证：`--hot` 能监听源码、重新编译并重启程序，`--point-check` 及 `--hot --point-check` 可运行，GUI 可正常显示窗口；首次运行重建模块缓存会比较慢。

需要交叉构建另一个桌面目标时：

```sh
# Linux 主机上构建 Windows 目标
vox compile install windows
vox compile choice windows
vox build main.v

# macOS 主机上构建 Linux 目标
vox compile install linux
vox compile choice linux
vox build main.v

vox compile choice default   # 回到当前主机目标
```

`vox compile install` 会下载当前主机对应的 Zig 包并生成 shell 包装器到 `~/.local/share/vox/compile/`。

交叉方向也已实测：Windows 主机（`vox compile choice linux`）构建的控制台和 `Code.window` GUI ELF 都在 Ubuntu 上成功运行；Ubuntu 主机用官方 Zig 0.17.1 的 `vox compile install windows` + `vox compile choice windows` 构建的控制台和 GUI exe 都能在 Windows 10 上运行，GUI 能创建响应正常的窗口。

**Linux与Windows已完成互测试：通过。**

## 6. 卸载

```sh
rm -rf ~/.local/share/vox
rm -f ~/.local/bin/vox
```

如果使用了自定义的 `VOX_INSTALL_DIR` / `VOX_BIN_DIR`，请删除对应的目录和链接。

## 7. 打包这些安装包（维护者）

在 Windows 编译器目录 `D:\VSCode Programs\C++\VoxCompiler` 执行：

```powershell
cd "D:\VSCode Programs\C++\VoxCompiler"
.\scripts\build-host-binaries.ps1
.\scripts\package-host-installers.ps1
```

也可以直接运行打包脚本；它要求根目录已经有 `vox-linux` 和 `vox-macos`。输出目录为：

```text
D:\VSCode Programs\C++\VoxCompiler\release\
  VoxCompiler-2.5.0-linux-x64.tar.gz
  VoxCompiler-2.5.0-macos-x64.tar.gz
```

每个包都包含 `vox`、`Lib/`、`Template/`、`Licence`、Logo 和 `install.sh`。打包脚本会排除 `Lib/Code/prebuilt`、`.voxcache` 和 `*.bak`（这些预编译缓存绑定 Windows 环境，不能给 Linux/macOS host 使用）。

Windows 的 `.exe` 安装程序仍由 Inno Setup 工程生成，路径为 `D:\Inno Setup Programs\Vox.iss`；发布前更新其中的 `MyAppVersion` 和版本信息文件路径。Windows 和 Linux/macOS 安装包是相互独立的产物。
