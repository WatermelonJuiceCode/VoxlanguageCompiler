# Asset Relative Paths

Since 2.3.0, **relative paths used for reading assets** are resolved in this order:

1. Relative to the **current working directory** (where the process was started);
2. If not found, relative to the **main source file's directory** (next to `main.v` / the entry `.v`).

So both of these work:

```powershell
cd "D:\VSCode Programs\Vox Game Engine"
vox run "VoxEngine\scripts\engine.v"
```

```powershell
cd "D:\VSCode Programs\Vox Game Engine\VoxEngine\scripts"
vox run engine.v
```

`new File("../resources/Vox Logo.png")` finds `VoxEngine/resources/Vox Logo.png` either way.

## Scope

- `Image` / `SVG` loading paths;
- `Audio` (`Music` / `Sound`) and `Video` media loading paths (since 2.4.0);
- `File` read APIs: `exists`, `isDir`, `isFile`, `size`, `readAll`, `readLines`, `readChars`, `readBytes`;
- Bundled resources still resolve by their packaged relative path first.

## Notes

- **Writing / creating files** does not fall back to the source directory; writes stay relative
  to the current working directory (so logs/saves don't end up in the source tree);
- Absolute paths are used as-is;
- If neither location exists, the error still reports the original relative path.

## `File` path mode

`File` has a new second constructor argument:

```vox
File data = new File("./data.json");          // default: relative to the .v source directory
File save = new File("./save.json", true);    // true: relative to the executable CWD
```

- default `false`: `create()` / `write()` also land next to the `.v` file, regardless of where the process was launched from;
- `true`: keeps the original CWD behavior, useful for save files/logs that should follow the exe location;
- if the source directory is unavailable on the target machine (shipped exe), the default mode falls back to the CWD;
- `resolvedPath()` shows the resolved path.
