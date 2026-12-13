# FileDialog (2.3.0)

`FileDialog` is a native file/folder picker in `Code.window.ui`, next to `SystemMessageBox`.

## Pick a file

```vox
using Code;
using Code.window.ui;

ui.FileDialog dialog = new ui.FileDialog(
    false,
    ["*.v", "*.vox"],
    "Select a Vox file"
);

File file = dialog.open();
if (file.path() != "") {
    Debug.log(file.path());
}
```

## Pick a folder

```vox
ui.FileDialog dialog = new ui.FileDialog(true, [], "Select project folder");
File folder = dialog.open();
```

Extensions are ignored in folder mode.

## Arguments

- `isFolder` (bool): false for files, true for folders;
- `extensions` (List<string>): filters such as `["*.v", "*.vox"]`; empty means all files;
- `title` (string, optional): dialog title, default `"Open"`.

## Result

`open()` returns the selected `File`. Canceling returns `new File("")`.
