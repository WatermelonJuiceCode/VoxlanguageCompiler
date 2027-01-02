# 文件对话框 FileDialog（2.3.0）

`FileDialog` 是基于系统原生对话框的文件/文件夹选择器，位于 `Code.window.ui`，与 `SystemMessageBox` 放在同一模块。

## 选择文件

```vox
using Code;
using Code.window.ui;

ui.FileDialog dialog = new ui.FileDialog(
    false,
    ["*.v", "*.vox"],
    "选择 Vox 文件"
);

File file = dialog.open();
if (file.path() != "") {
    Debug.log(file.path());
}
```

## 选择文件夹

```vox
ui.FileDialog dialog = new ui.FileDialog(true, [], "选择项目文件夹");
File folder = dialog.open();
```

文件夹模式忽略扩展名过滤。

## 参数

- `isFolder`（bool）：`false` 选文件，`true` 选文件夹；
- `extensions`（List<string>）：文件过滤器，例如 `["*.v", "*.vox"]`；空列表表示全部文件；
- `title`（string，可选）：对话框标题，默认 `"Open"`。

## 返回值

`open()` 返回选中的 `File`。

取消时返回：

```vox
new File("")
```

因此可判断：

```vox
if (file.path() == "") {
    // 用户取消
}
```

## Linux / macOS

非 Windows 平台现在使用 SDL3 的原生文件对话框 API 实现 `FileDialog.open()`：Linux 通过 XDG Desktop Portal（需要可用的桌面会话和 DBus，普通 Ubuntu 桌面自带；在 Ubuntu 26.04.1 真实 GNOME 桌面上实测了文件选择、取消返回空路径、文件夹选择），macOS 使用系统文件面板；2.3.0 当时尚未验证，后续 2.5.0 已在 macOS 13.4.1 真机验证（见下方注记）。

Linux 下的 Portal 对话框是异步的；`vox_open_file_dialog` 会等待 SDL 回调并自行泵送事件，用户完成选择或取消后才返回，保持 `FileDialog.open()` 原本的阻塞接口不变。

> 注：以上为 2.3.0 当时的状态。后续已在 macOS 13.4.1 真机验证 macOS 原生 FileDialog 打开、取消、文件与文件夹选择；详见 [2.5.0 交叉编译](<交叉编译.md>)。
