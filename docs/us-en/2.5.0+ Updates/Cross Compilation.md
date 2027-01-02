# Cross-Compilation and Toolchain Selection (2.5.0)

2.5.0 adds the `vox compile` subcommand. On a Windows x64 host it can create `compile/` next to `vox.exe`, download and install a cross toolchain, and make `vox build` use the selected compiler.

See the full reference: [Cross Compilation](../Cross%20Compilation.md).

For complete Linux/macOS installation steps, see [How to Install Vox Compiler on Linux and macOS](../How%20to%20Install%20Vox%20Compiler%20on%20Linux%20and%20macOS.md).

## Commands

```text
vox compile install linux        # download Zig 0.17.1 and install the Linux x64 cross compiler into compile/
vox compile install macos        # reuse Zig and install the macOS x64 cross compiler
vox compile choice linux         # select Linux compiler (affects vox build only)
vox compile choice macos         # select macOS compiler
vox compile choice default       # restore the local Windows compiler
vox compile choice               # show current choice and installation status
vox compile list                 # list target status
```

All files go under `compile/` next to the **current `vox.exe`**:

```text
compile/
  choice.txt
  zig-x86_64-windows-0.17.1/
    zig.exe
    lib/
    vox-cxx-linux.exe
    vox-cxx-macos.exe
```

The first install downloads `https://ziglang.org/download/0.17.1/zig-x86_64-windows-0.17.1.zip` (about 100 MB), verifies its SHA-256, extracts it and uses MinGW g++ to build a `zig c++` compiler wrapper. The `vox` CLI ships with its own MinGW64 (`mingw64/bin/g++.exe` next to `vox.exe`) and uses that bundled compiler automatically, so **no system-installed g++ or MinGW is required**. A path set with `vox config cpp` takes priority. On a Windows x64 host the only remaining prerequisites for the download are network access and the system-provided Windows 10/11 tools `curl.exe`, `tar.exe`, `powershell.exe`.

`default` means the current host OS, not a fixed Windows: on Windows it equals `windows`, on Linux `linux`, and on macOS `macos`. `vox compile choice windows` / `linux` / `macos` select a target explicitly; if the chosen target matches the host (for example `choice windows` on Windows or `choice linux` on Linux), the host compiler is used and **no cross compiler download/install is needed**. `vox compile install <target>` likewise returns immediately without downloading when the target equals the host.

The installer selects Zig by host: Windows downloads `zig-x86_64-windows-0.17.1.zip`, Linux downloads `zig-x86_64-linux-0.17.1.tar.xz` (about 57 MB), and macOS downloads `zig-x86_64-macos-0.17.1.tar.xz` (about 59 MB). Linux/macOS hosts extract with system `tar` and create POSIX `sh` wrappers (Windows still creates `.exe` wrappers). The Vox compiler is also cross-platform: the compiler root contains `vox-linux` (ELF) and `vox-macos` (Mach-O) host executables, kept beside `Lib/`; host builds on those systems use `g++` / `clang++` / `c++` from PATH (or `vox config cpp`). Real Ubuntu 26.04.1 and macOS 13.4.1 x86_64 VMs verified host runs, `--hot`, `--point-check`, and cross-target builds from those hosts.

## Target Status

| Target | Status | Output |
|---|---|---|
| Windows x64 | CLI-bundled MinGW64; the default target on Windows hosts (non-Windows hosts need a cross compiler) | `.exe` |
| Linux x64 | Zig + bundled SDL3/FreeType/FFmpeg 8; console and `Code.window` GUI (native Wayland / X11) supported; real audio output and `window.video` playback verified on Ubuntu 26.04.1 | No extension (ELF); `--gui` adds a `.desktop` |
| macOS x64 | Zig + bundled universal SDL3.framework + FreeType + real FFmpeg 8.0.1; console and `Code.window` GUI supported; WAV decode/play, H.264/AAC MP4 decode/frame drawing and SDL3 native audio output verified on a real macOS 13.4.1 x86_64 VM | Mach-O; `--gui` creates a `.app` |
| Android | Not supported yet (runtime/window not ported) | — |
| iOS / iPhone | Not supported yet (requires macOS/Xcode and UIKit runtime) | — |

Non-Windows builds switch to target link flags (Linux: `-pthread -lm -ldl`; macOS: `-pthread -lm` plus an `@loader_path` rpath) and omit the `.exe` suffix.

**`Code.window` GUI cross support (new in this release)**: Linux/macOS `--gui` and `using Code.window;` builds now use the SDL3 + FreeType backend and produce real GUI output:

- Linux `--gui`: an ELF executable plus `.desktop`; the target needs `libX11.so.6` and SDL3 uses the X11 dynamic backend and software renderer.
- macOS `--gui`: a `.app` bundle with `SDL3.framework` copied into `Contents/MacOS/` and an `@loader_path` rpath; plain Mach-O builds also get the framework directory beside them.
- Window creation, events, buttons, shapes, images and text/font drawing cross-compile; the full PlaneWar game was successfully cross-built as both a Linux ELF and a macOS Mach-O.
- Linux and x86_64 macOS now use real FFmpeg 8.0.1 shared libraries instead of the old failure-return stub (macOS `libvox_avstub.a` was removed). Linux real audio/video was verified on the real VM; macOS 13.4.1 was verified for WAV decode/play (`music-meta 1 44100 44100 2 88200`, `music-playing true`) and H.264/AAC MP4 decode/frame drawing (`video-meta 320 240 2 15`, `video-frame 320 240 nonblack 1040`). macOS FileDialog was verified for open, cancel, file `/Users/watermelonjuicecode/vox-mac-test/hello.v` and folder `/Users/watermelonjuicecode/vox-mac-test` return paths. Native macOS titlebar drag/left-edge snap was verified (`isDragging()` true→false, 320x200 → content 512×658/frame 512×686); native right-edge resize 320→440 then reports `isResizing()` true on the first poll after the native resize returns and false on the next poll. skip-taskbar/click-through use NSWindow collectionBehavior/activationPolicy/ignoresMouseEvents and were state-readback verified.

## Cross-Platform Runtime Work in This Release

- `FinalList` / `FinalDict` now use public inheritance and `typename` type aliases, so they compile with Zig's Clang + libc++ as well as MinGW GCC.
- File paths and `Code.File` continue to use `std::filesystem` and can be used in Linux/macOS cross builds.
- Fixed the macOS `vox_exe_path()` failure caused by including `<mach-o/dyld.h>` inside a function body.
- Implemented non-Windows `vox_window_sync_size()`, so the window library's SDL3 rendering path can actually create Linux/macOS GUI programs.
- GUI cross libraries ship in `Lib/Code/vendor/cross/linux/lib` (static SDL3, FreeType, real FFmpeg import/runtime libs) and `Lib/Code/vendor/cross/macos/lib` (FFmpeg 8 dylibs, FreeType, SDL3, Lua) + `runtime/SDL3.framework`.
- Linux ELF, macOS Mach-O, Linux `.desktop` and macOS `.app` generation were tested; Android/iOS are not supported yet. macOS SDL3/FreeType/Lua/FFmpeg dependencies are now x86_64+arm64 universal; using a `clang++ -arch arm64` wrapper and lipo, universal console/GUI binaries were built and verified (arm64 slice compiled/linked, not executed on this Intel VM); the CLI does not yet expose an automatic universal target option.

## Installers

Inno Setup only creates Windows `.exe` setup programs and cannot build Linux/macOS installers. Windows keeps using `D:\Inno Setup Programs\Vox.iss` (update its `MyAppVersion`, still 2.4.1, and versioned information-file paths before release). Linux/macOS use `scripts/package-host-installers.ps1`, which creates `release/VoxCompiler-2.5.0-linux-x64.tar.gz` and `VoxCompiler-2.5.0-macos-x64.tar.gz` with an `install.sh`. Running `sh install.sh` installs under `~/.local/share/vox` and links `~/.local/bin/vox`. Native `.deb`/AppImage and macOS `.pkg`/`.dmg` must be built and signed on their respective systems.

## Example

```powershell
.\vox.exe compile install linux
.\vox.exe compile choice linux
.\vox.exe build main.v --gui    # output main (ELF) + main.desktop
# with macos selected: Mach-O executable or .app containing SDL3.framework
.\vox.exe compile choice default
```

`choice` only affects `vox build`; `vox run` and `vox warm` still use the host compiler. A conflicting `vox build --system <os>` reports a Vox error instead of silently using the wrong target.
