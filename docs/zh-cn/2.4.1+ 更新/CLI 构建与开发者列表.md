# CLI 构建、开发者列表与诊断名称（2.4.1）

2.4.1 改了 `vox build` 的默认优化、让开发者元数据支持团队，并继续改进命令行与诊断消息。

## `vox build` 默认启用 O2

```powershell
vox build main.v
```

现在 `vox build` 默认使用 `-O2` 编译 C++ 再生成目标可执行文件，不需要再手动附加优化参数；`-O`、`--op`、`-O2`、`--O2` 仍然接受。

`vox run` 仍然默认使用 O0（方便快速迭代）；需要优化时使用 `vox run main.v -O`。`vox run` 的 `-v` 详细日志及其模式子命令 `source`、`ast`、`c`、`all` 保持不变：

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
