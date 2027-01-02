# Vox Cross-Compilation and Toolchain Selection

Starting in 2.5.0, `vox` provides a `compile` command for installing cross toolchains and choosing the compiler used by `vox build`.

> This is the full reference. For the 2.5.0 release note, see [Cross Compilation (2.5.0)](2.5.0+%20Updates/Cross%20Compilation.md).

> For extracting the archive, `install.sh`, default install paths and PATH setup on Linux/macOS, see [How to Install Vox Compiler on Linux and macOS](How%20to%20Install%20Vox%20Compiler%20on%20Linux%20and%20macOS.md).

## 1. Commands

```text
vox compile install <target>    Download and install a cross compiler
vox compile choice [target]     Show or choose the compiler used by vox build
vox compile list                Show the current choice and installed targets
```

`vox compile choice default` restores the local compiler. `vox compile choice linux` selects the Linux cross compiler, and `vox compile choice macos` selects the macOS cross compiler.

## 2. Installation Directory

All cross-compilation files live under `compile/` next to the **current `vox.exe`**:

```text
<VoxCompiler>/
  vox.exe
  compile/
    choice.txt                       # current choice: default / linux / macos
    zig-x86_64-windows-0.17.1/
      zig.exe
      lib/
      vox-cxx-linux.exe              # Linux cross-compiler wrapper
      vox-cxx-macos.exe              # macOS cross-compiler wrapper
```

On the first `vox compile install linux` or `vox compile install macos`, Vox:

1. Downloads the Zig 0.17.1 Windows x64 archive (about 100 MB) from the official Zig website
2. Verifies its SHA-256 checksum
3. Extracts it to `compile/zig-x86_64-windows-0.17.1/`
4. Generates a `vox-cxx-<target>.exe` wrapper that lets `vox build` call `zig c++` like `g++`
5. Reuses the same Zig installation when installing the other desktop target

The `vox` CLI ships with its own MinGW64 (`mingw64/bin/g++.exe` next to `vox.exe`). Building the cross-compiler wrapper uses that bundled g++ automatically, so **no system-installed g++ or MinGW is required**. If a path was previously set with `vox config cpp <MinGW-root>`, that configured compiler is preferred; otherwise it falls back to the bundled `mingw64`.

`vox compile install` installs a cross compiler only for a target other than the host, and chooses the Zig archive by host platform:

- Windows host: downloads `zig-x86_64-windows-0.17.1.zip` (about 100 MB) using the system-provided `curl.exe`, `tar.exe`, `powershell.exe` (Windows 10/11); `install windows` uses the bundled MinGW64 directly and downloads nothing.
- Linux host: downloads `zig-x86_64-linux-0.17.1.tar.xz` (about 57 MB, built-in SHA-256 check), extracts with system `tar` and creates POSIX `sh` wrappers; `install linux` uses the local compiler and downloads nothing.
- macOS host: downloads `zig-x86_64-macos-0.17.1.tar.xz` (about 59 MB), extracts with system `tar` and creates POSIX `sh` wrappers; `install macos` uses the local compiler and downloads nothing.
- `vox compile choice default` always means the **current host OS**: equivalent to `windows` on Windows, `linux` on Linux, and `macos` on macOS.

### Using Vox on Other Hosts

The Vox compiler executable itself is also built cross-platform:

- The compiler root includes `vox-linux` (x86_64 ELF) and `vox-macos` (x86_64 Mach-O) host executables; keep them beside `Lib/`. They can be rebuilt from Windows with `scripts/build-host-binaries.ps1` in the compiler directory.
- On Linux/macOS hosts, `vox` does not rely on the Windows `mingw64` folder: host builds use `g++`, `clang++` or `c++` from PATH (or a root set with `vox config cpp <root>`), while cross targets use Zig from `compile/` and its shell wrapper.
- From Linux you can run `vox compile install windows` / `macos`, and from macOS `vox compile install windows` / `linux`: the installer downloads the Zig archive for that host and generates the target wrapper. The host binary and installer code have been verified on real Ubuntu 26.04.1 and macOS 13.4.1 x86_64 VMs for host runs, hot reload and cross-target compilation.

## 3. Choosing a Compiler

`choice` only affects **`vox build`**. `vox run` and `vox warm` still use the local compiler.

```powershell
# Show the current choice and installation status
vox compile choice
vox compile list

# Install and select the Linux cross compiler
vox compile install linux
vox compile choice linux

# Build with the selected compiler
vox build main.v

# Restore the local Windows compiler
vox compile choice default
```

The selection is stored in `compile/choice.txt`. `default` means the host target (not a hard-coded Windows), while the three desktop targets can be chosen explicitly; choosing the target equal to the host never downloads a cross compiler:

- `vox compile choice default`: current host target (Windows → windows, Linux → linux, macOS → macos), using the host compiler
- `vox compile choice windows`: explicit Windows target; on Windows uses the bundled MinGW64 directly with no download/install; on Linux/macOS a Windows cross compiler has to be installed separately
- `vox compile choice linux`: on Linux equal to default (uses host compiler); on Windows requires `vox compile install linux` first
- `vox compile choice macos`: on macOS equal to default; on Windows requires `vox compile install macos` first
- `vox compile choice android` / `ios`: currently reports that these targets are not supported

`vox compile list` lists `default`, `windows`, `linux` and `macos`, marking which target uses the host toolchain and which target is installed. On a given host `choice linux` and `choice default` (on Linux) both use the local g++, with no download; the same holds for `choice windows` on Windows, but the choice file records the explicit target name instead of `default`.

If `vox build --system <os>` conflicts with the selected target, Vox reports an error and asks you to align them with `vox compile choice`. Calling `vox build --system linux` without selecting Linux (and when the host is not Linux) is also rejected explicitly instead of silently producing a Windows binary with the host g++.

## 4. Target Support Matrix

| Target | Toolchain | Status | Output |
|---|---|---|---|
| Windows x64 | CLI-bundled MinGW64 (host target on Windows); non-Windows hosts need a cross compiler | Fully supported (the Windows host's default target) | `.exe` |
| Linux x64 | Zig 0.17.1 + SDL3/FreeType/FFmpeg 8 cross libraries shipped with the compiler | Console and `Code.window` GUI supported (native Wayland / X11), with real audio output and `window.video` playback (target needs FFmpeg 8 runtime and libGL) | No extension (ELF); `--gui` also writes a `.desktop` |
| macOS x64 | Zig 0.17.1 + bundled SDL3.framework (x86_64+arm64 universal) + FreeType + real FFmpeg 8.0.1 libraries | Console and `Code.window` GUI supported; real audio/video decoding and drawing (WAV decode/play and H.264/AAC MP4 decode/frame draw verified on macOS 13.4.1); SDL3 native audio output verified | No extension (Mach-O); `--gui` creates a `.app` with `Contents/MacOS/SDL3.framework` |
| Android | — | Not supported yet (runtime/window not ported) | — |
| iOS / iPhone | — | Not supported yet (requires macOS/Xcode and UIKit runtime) | — |
| ARM64 targets | — | No install target yet | — |

For non-Windows targets, `vox build` uses target-appropriate link libraries and standard runtime flags (POSIX uses `-pthread -lm -ldl` instead of `opengl32`, `gdi32`, `winmm`, etc.), and adjusts the output extension accordingly.

## 5. Cross-Platform Work Completed

- Runtime containers `FinalList` / `FinalDict` now inherit publicly and use `typename` aliases, so they compile with Zig's Clang + libc++ as well as MinGW GCC.
- File operations and path joining use `std::filesystem` / `Code.File`, which are usable in Linux/macOS cross builds.
- The macOS branch of `vox_exe_path()` now includes `<mach-o/dyld.h>` at file scope, fixing the Clang compilation failure.
- **window GUI now cross-compiles**: `Lib/Code/window/voxWindowFor.h` gained the non-Windows `vox_window_sync_size` implementation. Window creation, events, buttons, drawing, images and FreeType text now follow the SDL3 + FreeType path; `Code.window` and `--gui` are no longer rejected for Linux/macOS.
- Linux uses the bundled static `libSDL3.a` (dynamic Wayland + X11 video and PulseAudio/ALSA audio backends, software renderer), `libfreetype.a`, and ELF import libraries for FFmpeg 8 and `libGL.so` under `Lib/Code/vendor/cross/linux/lib/`. At runtime the Wayland path needs `libwayland-client.so.0`, `libxkbcommon.so.0`, `libdecor-0.so.0` and related desktop libraries (normally present on Ubuntu GNOME); the X11/XWayland path needs `libX11.so.6`, `libXext.so.6` (X11 extensions for skip-taskbar/click-through); both paths need FFmpeg 8 runtime libraries (Ubuntu 26.04: `libavformat62`, `libavcodec62`, `libavutil60`, `libswscale9`, `libswresample6`) and Mesa `libGL.so.1`.
- Both native Linux builds (`vox-linux`) and Windows→Linux cross builds link real FFmpeg (`avformat`/`avcodec`/`avutil`/`swscale`/`swresample`) and OpenGL. On Ubuntu 26.04.1 with FFmpeg 8.0.1 this was verified with real WAV audio output, MP4 decoding, frame capture and `window.draw.video` rendering for a Windows-cross-built Linux GUI; native Linux builds also passed. Native builds need the system development packages (see the install guide); cross builds use the bundled import libraries and need the runtime libraries on the target.
- macOS uses universal (x86_64+arm64) SDL3.framework, FreeType, Lua and FFmpeg 8.0.1 dylibs; `--gui` creates `ProjectName.app`, copies `SDL3.framework` and FFmpeg dylibs beside the output and uses an `@loader_path` rpath. An ad-hoc `codesign --force --deep --sign -` bundle passed `codesign --verify --deep --strict` and ran on the VM; real Developer ID signing/notarization needs Apple certificates/notary credentials and was not performed.
- Linux `--gui` produces an ELF executable plus `.desktop`; macOS `--gui` produces a `.app` bundle. Both compile/link paths were tested with the real PlaneWar game. Linux GUI runtime rendering has now been executed on Ubuntu 26.04.1, including hot reload; macOS GUI was verified on a real macOS 13.4.1 x86_64 VM for a normal window, font rendering, --hot, --point-check, --hot --point-check, and a Linux-host-built ProjectName.app executed on macOS.
- Core programs using `Code.File`, `List`, `Dict`, strings, user classes and methods still produce ELF/Mach-O files.

## 6. Installers and Inno Setup

Inno Setup can only produce **Windows setup executables**; it cannot directly create Linux or macOS installers. Distribution is therefore split by host:

- **Windows**: continue using the existing Inno Setup project `D:\Inno Setup Programs\Vox.iss`. It packages `vox.exe`, DLLs, `mingw64`, `Lib`, `Template`, the VSIX and other Windows release content; it does not include the old `vox_dbg.exe` or `vox_prev.exe`. Before a release, update `MyAppVersion` (still 2.4.1 in that script) and the matching versioned information files.
- **Linux/macOS**: run `scripts/package-host-installers.ps1` from the compiler directory. It renames `vox-linux` / `vox-macos` to `vox`, stages `Lib/`, `Template/`, licence and logos, and creates:
  - `release/VoxCompiler-2.5.0-linux-x64.tar.gz`
  - `release/VoxCompiler-2.5.0-macos-x64.tar.gz`

  Both archives include `install.sh`: `sh install.sh` installs under `${VOX_INSTALL_DIR:-$HOME/.local/share/vox}` and creates the executable link `${VOX_BIN_DIR:-$HOME/.local/bin}/vox`. `Lib/Code/prebuilt`, `.voxcache` and source backups are excluded from host packages because they are tied to the Windows ABI.

The Linux/macOS packages are currently tar.gz + `install.sh`. Native `.deb`/AppImage or macOS `.pkg`/`.dmg` installers should be built and signed on their corresponding host (macOS `.pkg`/`.dmg` requires `pkgbuild`/`hdiutil` on macOS). The Windows Inno project is independent of these host packages.

## 7. Current Limitations

- **Media works on both Linux and macOS**: native Linux and Windows→Linux cross-built `Code.window` programs use real FFmpeg decoding and SDL3 PulseAudio/ALSA audio backends. `window.Music`/`window.Sound` and `window.video` were verified on Ubuntu 26.04.1; targets need FFmpeg 8 runtime libraries and Mesa OpenGL. The x86_64 macOS target removed the `libvox_avstub.a` placeholder and now uses real bundled FFmpeg 8.0.1 dylibs with the SDL3.framework audio backend. On a real macOS 13.4.1 x86_64 VM: WAV decoding/playback (`music-meta 1 44100 44100 2 88200`, `music-playing true`) and H.264/AAC MP4 decoding/frame drawing (`video-meta 320 240 2 15`, `video-frame 320 240 nonblack 1040`) passed. Runtime outputs copy `libav*`/`libsw*` dylibs and `SDL3.framework`.
- **FileDialog, skip-taskbar, click-through and native window dragging/resizing are implemented and verified on both Linux and macOS**: non-Windows `FileDialog` uses the native dialog API. Linux uses XDG Desktop Portal (file selection, cancel returning empty path, and folder selection verified on Ubuntu 26.04.1). macOS uses the native system file panel and was verified on the VM for open, cancel, file `/Users/watermelonjuicecode/vox-mac-test/hello.v` and folder `/Users/watermelonjuicecode/vox-mac-test` return paths. Linux X11 `setSkipTaskbar` uses EWMH and `setClickThrough` uses an empty XShape input region. macOS skip-taskbar uses NSWindow collectionBehavior plus Accessory activation policy, and click-through uses NSWindow ignoresMouseEvents; both were verified by state readback on the real macOS VM. Non-Windows dragging is handled by the window manager: on Linux under Xvfb + Openbox native titlebar drag verified `isDragging()` and left-half snap, and native right-border drag verified `isResizing()` (320→440). On macOS the VM verified native titlebar drag `isDragging()` true→false and left-edge snap (content 512×658, frame 512×686); native right-edge resize 320→440 reports `isResizing()` true on the first poll after the native resize returns, then false on the next poll (the AppKit tracking loop blocks the main loop while dragging).
- **Linux enables SDL3 Wayland + X11 dynamic video backends with the software renderer**: native Wayland is used when available (needs `libwayland-client.so.0`, `libxkbcommon.so.0`, `libdecor-0.so.0`, etc.), with X11/XWayland fallback (needs `libX11.so.6`, `libXext.so.6`). Vox still explicitly uses the software renderer, not the OpenGL/Vulkan renderers. Verified on Ubuntu 26.04.1 GNOME: a native Vox window under Wayland, and a Windows-cross-built ELF creating/exiting cleanly under both Wayland and Xvfb X11. macOS needs the generated `SDL3.framework`/`.app` and FFmpeg dylibs distributed with the executable; SDL3/FreeType/Lua/FFmpeg dependencies are x86_64+arm64 universal, and universal console/GUI binaries were built by a `clang++ -arch arm64` wrapper plus lipo (the x86_64 slices ran in the VM; arm64 slices were compile/lipo-checked only, never executed on Apple Silicon); the CLI has no automatic universal target option. An ad-hoc signed `.app` was verified; real signing/notarization still needs Apple Developer credentials.
- **Android / iOS are not implemented**: `vox compile install android` / `ios` return an explicit unsupported message instead of downloading a fake toolchain; ARM64 desktop targets are not provided yet.
- **macOS cross target is x86_64**: Windows/Linux hosts produce x86_64 Mach-O/`.app`; x86_64 Mach-O and `.app` outputs, including a Linux-host-built `.app`, were executed on a real macOS 13.4.1 VM. The arm64 slice was not run on Apple Silicon; final signing/notarization belongs on macOS with an Apple Developer ID.
- **Linux target uses Zig's glibc target** (`x86_64-linux-gnu`); the target system needs a compatible glibc version. The result is an x86_64 ELF file, not a Windows `.exe`.
- `vox-linux` / `vox-macos` host executables are provided (cross-built on Windows). On Linux (real Ubuntu 26.04.1 x86_64 with GCC 15.2), ordinary `vox run` and `vox run --hot` (including restart after source edits) have been verified end-to-end; host-side `compile install` downloads, cross builds, and actual macOS host run/hot reload have not been verified on real macOS/Linux hardware yet. GUI cross libraries ship with the compiler under `Lib/Code/vendor/cross/linux/lib` and `Lib/Code/vendor/cross/macos/lib`; the macOS runtime framework lives under `Lib/Code/vendor/cross/macos/runtime/SDL3.framework`.

- Linux and Windows have completed cross-testing in both directions: PASS.

## 8. Example: Building a Linux Console Program from Windows

```powershell
cd "D:\VSCode Programs\C++\VoxCompiler"
.\vox.exe compile install linux
.\vox.exe compile choice linux
.\vox.exe build "D:\projects\hello.v"
# Output: hello in the same directory (ELF, no .exe suffix)

.\vox.exe compile choice default   # back to the local Windows compiler
```

Vox programs can use console/core facilities (`Debug.log`, `List`, `Dict`, `File`, ordinary classes), and can also `using Code.window;` for GUI code. Adding `--gui` creates a Linux `.desktop` or a macOS `.app`. Cross-building the real PlaneWar game's `scripts/main.v` to Linux and macOS has been verified.

```powershell
.\vox.exe compile choice linux
.\vox.exe build "D:\VSCode Programs\Games\PlaneWar\PlaneWarRelease\scripts\main.v" --gui --nowarning
.\vox.exe compile choice default
```
