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

## Linux / macOS

Non-Windows platforms now implement `FileDialog.open()` with the SDL3 native dialog API: Linux uses XDG Desktop Portal (requires a working desktop session and DBus, normally present on Ubuntu desktop; verified on a real Ubuntu 26.04.1 GNOME desktop for file selection, cancel returning an empty path, and folder selection), while macOS uses the system file panel, which has not yet been verified on real macOS hardware.

The Linux portal dialog is asynchronous; `vox_open_file_dialog` waits for the SDL callback while pumping events, then returns once the user chooses or cancels, preserving the original blocking `FileDialog.open()` contract.
