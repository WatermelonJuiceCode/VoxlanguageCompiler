# CLI 构建、开发者列表与诊断名称（2.4.1）

2.4.1 调整了 `vox build` 的 O2 选项、让开发者元数据支持团队，并继续改进命令行与诊断消息。

## `vox build` 的 O2 选项

```powershell
vox build main.v        # 正常构建（O0）
vox build main.v -O     # 显式启用 O2
```

需要优化时显式附加 `-O`、`--op`、`-O2` 或 `--O2`。2.5.0 起 `vox build` 不再默认启用 O2，恢复为与 `vox run` 相同的普通构建；未加优化参数时不会使用 `-O2`。

`vox run` 默认使用 O0（方便快速迭代）；需要优化时使用 `vox run main.v -O`。`vox run` 的 `-v` 详细日志及其模式子命令 `source`、`ast`、`c`、`all` 保持不变：

```powershell
vox run main.v -v
vox run main.v -v source
vox run main.v -v ast
vox run main.v -v c
vox run main.v -v all
```

## 开发者列表支持团队

`vox config developers` 现在接受多个人名，支持逗号分隔、引号、方括号列表和多次参数：

```powershell
vox config developers WatermelonCode, People
vox config developers "[WatermelonCode, People]"
vox config developers "WatermelonCode, People"
vox config developers WatermelonCode People
```

保存和读取都会使用逗号分隔的列表：

```powershell
vox config developers
# WatermelonCode, People
```

`vox build --dev` 同样支持多个开发者：

```powershell
vox build main.v --dev "WatermelonCode, People"
vox build main.v --dev WatermelonCode, People
vox build main.v --dev WatermelonCode --dev People
```

这些名字会进入 Windows 可执行文件的版本信息（`Comments`）；从配置创建的 `vox.json` 也会把所有名字写入 `Developers` 数组。

## `vox run` 选项清理

- `-w` / `--window` 不再作为 `vox run` 的选项；它只属于 `vox build`（`vox build --window`）。
- `-k` / `--keepgoing` 只对 `vox run` 生效。
- `-v` / `--verbose` 的模式子命令 `source`、`ast`、`c`、`all` 保留。

## 诊断名称

编译器诊断现在使用 Vox 中的短名称，而不是内部生成的 `vox_mod_...` / `vox_g_...` 名称。例如：

```vox
using Code;
using Code.window;
window.Window w = window.init(unknowName=123);
```

现在会提示：

```text
ArgumentException: no matching overload for 'window.init' with the supplied arguments
```

而不是 `vox_mod_Code_window.init`。导入类型的错误同样会显示 `window.Window` 这样的 Vox 名称。

`vox --version` 输出为 `2.4.1`。


## 构建产物的跨平台元数据

项目 `vox.json`（或命令行 `--company/--url/--icon/--version/--note/--dev`）的元数据会随 `vox build` 的产物一起走：

- **所有目标的可执行文件**都会内嵌一条可移植文本记录：
  `VOX_BUILD_METADATA_V1|{"schema":"vox.build.metadata.v1","name":...,"version":...,"companyName":...,"companyUrl":...,"note":...,"icon":...,"targetSystem":...,"developers":[...]}`
  它位于可执行文件的只读数据中，可用 `strings` 找到；不依赖 `.desktop`、`Info.plist` 或 Windows 资源。
- **Windows exe**：还有 PE `VERSIONINFO`（`ProductName`、`CompanyName`、`FileVersion`、`FileDescription`、`Comments` 等）和图标。原生 Windows 构建用 MinGW `windres`；Linux/macOS 主机交叉构建 Windows 时改用 Zig 自带的 `zig rc`，所以版本信息/公司/开发者/图标不会因跨平台宿主而丢失。
- **Linux `--gui`**：额外生成 `.desktop`，包含 `Name`、`Comment`、`Version`、`Exec` 和 `Icon`。普通 ELF 没有系统级版本属性，但可移植记录仍在 ELF 里。
- **macOS `--gui`**：额外生成带 `Info.plist` 的 `.app`（`CFBundleName`、`CFBundleIdentifier`、版本、图标等）以及 `SDL3.framework`；普通 Mach-O 仍带可移植记录。

注意：Linux 的 ELF/Mach-O 没有 Windows 那种统一的文件属性版本信息；可移植记录是跨平台最可靠的部分，GUI 包额外使用各系统的包/资源格式。

已实测：Windows 主机构建 Windows exe、Linux 主机交叉构建 Windows exe 都同时带 PE 版本信息与可移植记录（Windows 上 `ProductName=VoxMetaDemo`、`CompanyName=Acme Labs`、`FileVersion=2.3.4`、`Comments=Alice, Bob` 等）；Windows 主机交叉构建的 Linux GUI ELF + `.desktop` 与 ELF 内可移植记录也通过。
