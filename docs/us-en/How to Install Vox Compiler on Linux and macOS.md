# How to Install the Vox Compiler on Linux / macOS

This guide is for Vox **2.5.0**. Linux uses the x86_64 ELF compiler and macOS uses the x86_64 Mach-O compiler; the Windows `vox.exe` Inno Setup installer cannot be used on either system.

## 1. Download the package

Get the archive for the target system from the compiler's `release/` directory:

```text
release/
  VoxCompiler-2.5.0-linux-x64.tar.gz
  VoxCompiler-2.5.0-macos-x64.tar.gz
```

Linux example: copy `VoxCompiler-2.5.0-linux-x64.tar.gz` to the target machine:

```sh
mkdir -p ~/vox-install
cd ~/vox-install
# copy VoxCompiler-2.5.0-linux-x64.tar.gz into this directory
ls VoxCompiler-2.5.0-linux-x64.tar.gz
```

## 2. Host prerequisites

### Linux x86_64

Vox uses the host C++ compiler from PATH; one of these must be available:

```sh
command -v g++ || command -v clang++ || command -v c++
```

On Debian/Ubuntu:

```sh
sudo apt-get update
sudo apt-get install -y build-essential
```

For Linux GUI programs built with `Code.window` / `--gui`, the target system needs Wayland desktop libraries (`libwayland-client.so.0`, `libxkbcommon.so.0`, `libdecor-0.so.0`) or X11 runtime libraries (`libX11.so.6`, `libXext.so.6`); a normal Ubuntu GNOME desktop provides both. SDL3 prefers native Wayland and can also run on X11/XWayland. Console-only programs do not need them.

Real `window.Music` / `window.Sound` playback and `window.Video` decoding/rendering on the native Linux host (`vox-linux`) use the system FFmpeg and OpenGL libraries. Install the corresponding Debian/Ubuntu development packages (verified on Ubuntu 26.04.1 with FFmpeg 8.0.1):

```sh
sudo apt-get install -y libavformat-dev libavcodec-dev libavutil-dev libswscale-dev libswresample-dev libgl-dev
```

Linux programs cross-built from a Windows host also use real FFmpeg (the import libraries are bundled); the target system needs the FFmpeg 8 shared runtime and Mesa `libGL.so.1`, for example:

```sh
sudo apt-get install -y ffmpeg libgl1
```

A Windows→Linux cross-built ELF GUI was verified on Ubuntu 26.04.1 with real WAV audio playback, MP4 decoding and window rendering.

### macOS x86_64

Install the Xcode Command Line Tools, which provide `clang++`:

```sh
xcode-select --install
command -v clang++
```

The current package is x86_64 Mach-O: it runs directly on Intel Macs. Apple Silicon would need Rosetta 2 or a native rebuild, which has not been verified yet.

The x86_64 macOS host uses real bundled FFmpeg 8.0.1 dylibs and the SDL3.framework audio backend (the old `libvox_avstub.a` placeholder was removed), so `window.Music`/`window.Sound`/`window.Video` do not need a system FFmpeg install; built programs copy the FFmpeg dylibs beside the executable. On a real macOS 13.4.1 x86_64 VM, WAV decode/play (`music-playing true`) and H.264/AAC MP4 decode/frame drawing (`video-frame 320 240 nonblack 1040`) passed. Universal console/GUI binaries can be built manually with a `clang++ -arch arm64` wrapper plus lipo (the x86_64 slice runs; the arm64 slice is compile/lipo-checked only and has not run on Apple Silicon); the installer package is still x86_64.

## 3. Extract and run the installer script

The same installer script is used on Linux and macOS:

```sh
tar -xzf VoxCompiler-2.5.0-linux-x64.tar.gz   # use the -macos-x64.tar.gz file on macOS
cd VoxCompiler-2.5.0-linux-x64                # enter the directory actually extracted; skip if already inside it
sh install.sh
```

If the archive was extracted directly into the current directory, check that these entries are visible:

```text
install.sh
Lib/
Template/
vox
```

Then run `sh install.sh`.

### Default installation paths

`install.sh` installs:

| Item | Default path |
|---|---|
| Compiler executable, runtime and templates | `~/.local/share/vox/` |
| All `Lib/` runtime sources and cross-platform libraries | `~/.local/share/vox/Lib/` |
| Command entry | `~/.local/bin/vox` → symlink to `~/.local/share/vox/vox` |

Custom paths are supported:

```sh
VOX_INSTALL_DIR="$HOME/opt/vox" VOX_BIN_DIR="$HOME/bin" sh install.sh
```

`VOX_INSTALL_DIR` is the installation directory; `VOX_BIN_DIR` is where the `vox` command link is placed.

## 4. Put `vox` on PATH

If `~/.local/bin` is already on PATH, check directly:

```sh
vox --version
```

Otherwise add this line to your shell profile (`~/.bashrc` for Bash, `~/.zshrc` for Zsh):

```sh
export PATH="$HOME/.local/bin:$PATH"
```

Then restart the terminal or run:

```sh
source ~/.bashrc    # source ~/.zshrc for Zsh
```

Confirm:

```sh
vox --version       # should print 2.5.0
vox compile list
```

`vox compile list` should show the host target as `linux` or `macos`, and `default` as the host compiler.

## 5. Building after installation

The host target needs no downloaded cross compiler:

```sh
vox build main.v
vox build main.v --gui
```

Linux GUI programs support native Wayland and X11/XWayland, with the corresponding desktop runtime libraries. macOS `--gui` builds create a `.app` and copy `SDL3.framework` into its `Contents/MacOS/` directory.

### Running and hot reload on the host

On Linux, `vox run` and `vox run --hot` have been verified on real Ubuntu 26.04.1 x86_64 with GCC 15.2: console programs and `Code.window` GUIs compile, display real windows and run. `--hot` uses a POSIX runner and `vox_app_*.so`; editing the source of a running program restarts it and executes the new version (a 3-second console loop switched to `hot-v2`/`done-v2`, and a GUI changed from v1 red to v2 green). `--point-check` caught a deliberate dangling-pointer SIGSEGV and printed a `PointCheckException`; `--hot --point-check` also works. GUI `--point-check` and `--hot --point-check` both mapped windows and reloaded after source edits. The first run rebuilds the host module cache because the host installer intentionally excludes Windows `prebuilt`/`.voxcache`; later runs are much faster.

The macOS POSIX hot host, `.dylib`, and `-dynamiclib` paths were also executed on a real macOS 13.4.1 x86_64 VM: `--hot` watches source, rebuilds and restarts the program, `--point-check` and `--hot --point-check` work, and GUI windows display normally. The first run rebuilds the module cache and is slower.

To cross-build another desktop target:

```sh
# Linux host building a Windows target
vox compile install windows
vox compile choice windows
vox build main.v

# macOS host building a Linux target
vox compile install linux
vox compile choice linux
vox build main.v

vox compile choice default   # back to the host target
```

`vox compile install` downloads the Zig archive for the current host and creates shell wrappers under `~/.local/share/vox/compile/`.

Both cross directions have been verified: console and `Code.window` GUI ELFs built on Windows with `vox compile choice linux` ran on Ubuntu; console and GUI exes built on Ubuntu with official Zig 0.17.1 via `vox compile install windows` + `vox compile choice windows` ran on Windows 10, with the GUI creating a responsive window.

**Linux and Windows have completed cross-testing in both directions: PASS.**

## 6. Uninstall

```sh
rm -rf ~/.local/share/vox
rm -f ~/.local/bin/vox
```

If custom `VOX_INSTALL_DIR` / `VOX_BIN_DIR` paths were used, remove those directories/links instead.

## 7. Building these installer packages (maintainers)

From the Windows compiler directory `D:\VSCode Programs\C++\VoxCompiler`:

```powershell
cd "D:\VSCode Programs\C++\VoxCompiler"
.\scripts\build-host-binaries.ps1
.\scripts\package-host-installers.ps1
```

The packaging script can be run directly if `vox-linux` and `vox-macos` already exist in the compiler root. Output goes to:

```text
D:\VSCode Programs\C++\VoxCompiler\release\
  VoxCompiler-2.5.0-linux-x64.tar.gz
  VoxCompiler-2.5.0-macos-x64.tar.gz
```

Each archive contains `vox`, `Lib/`, `Template/`, `Licence`, the logos and `install.sh`. The packaging script excludes `Lib/Code/prebuilt`, `.voxcache` and `*.bak` because those prebuilt caches are tied to Windows and cannot be used by a Linux/macOS host.

The Windows `.exe` installer is still produced by the Inno Setup project at `D:\Inno Setup Programs\Vox.iss`; update its `MyAppVersion` and versioned information-file paths before release. Windows and Linux/macOS installers are independent artifacts.
