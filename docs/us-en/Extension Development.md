# Vox Third-Party Extensions

Vox third-party extensions live under:

```text
Lib/extension/<extension-name>/
```

User code imports them with:

```vox
using Code;
using extension.<extension-name>;
```

This document covers the extension layout, the `vox.json` manifest, version/ABI checks, and cross-platform notes.

---

## 1. Minimal Extension

```text
Lib/extension/hello/
├─ _init_.v
└─ helloFor.cpp
```

`_init_.v`:

```vox
using Code;
using helloFor;

extern {
    string vox_hello();
}

string hello() {
    return vox_hello();
}
```

`helloFor.cpp`:

```cpp
#include <vox_runtime.h>

vox::String vox_hello() {
    return vox::String("hello from extension");
}
```

Use it:

```vox
using Code;
using extension.hello;

Debug.log(hello.hello());
```

`<vox_runtime.h>` is provided as a global include path, so extensions may include it directly.

---

## 2. `vox.json` Manifest

An extension may include a `vox.json`:

```json
{
  "vox": "2.1.0",
  "abi": 1,
  "include": ["include"],
  "lib": ["lib"],
  "link": ["foo"],
  "sources": ["src/helper.cpp"],
  "platform": {
    "windows": {
      "link": ["foo_win"]
    },
    "linux": {
      "link": ["foo_linux"]
    },
    "macos": {
      "link": ["foo_macos"]
    }
  }
}
```

Fields:

| Field | Type | Description |
|---|---|---|
| `vox` | string | Minimum Vox version; `"2.1.0"` or `">=2.1.0"` |
| `abi` | int | Extension C++ ABI version, currently `1` |
| `include` | string[] | Extra include directories relative to the extension root |
| `lib` | string[] | Extra library directories relative to the extension root |
| `link` | string[] | Library names to link (`-l<name>`) |
| `sources` | string[] | C/C++ sources to compile and link automatically |
| `platform` | object | Extra settings merged for `windows` / `linux` / `macos` |

### Automatic rules

- If `include/` exists, it is added even when `include` is omitted.
- If `lib/` exists, it is added even when `lib` is omitted.
- These directories are also scanned automatically:
  ```text
  vendor/include
  vendor/lib
  vendor/<platform>/include
  vendor/<platform>/lib
  ```
- `lib*.a` files under `vendor` are discovered and linked automatically.

### Version and ABI checks

At the start of a build, the compiler scans every extension manifest:

- if `vox` requires a newer compiler, the build fails;
- if `abi` does not match the compiler's `VOX_EXTENSION_ABI`, the build fails.

Example:

```text
extension 'verfail' requires Vox >= 99.0.0 (current 2.1.0)
```

ABI is the C++ interface version between extensions and `vox_runtime.h`.  
**When changing public C++ runtime interfaces, increment `VOX_EXTENSION_ABI`.**

---

## 3. C/C++ Sources

Files in `sources` are compiled automatically:

- `.c` → `gcc`
- `.cpp` / `.cc` → `g++`

The objects are placed in a temporary directory and linked into the final executable.

Notes:

- `sources` are separate translation units. Do not define the same symbols again in a `.cpp` included through `using xxxFor;`.
- Extension C++ code may include `<vox_runtime.h>`.
- Prefer relative includes for extension headers:
  ```cpp
  #include "include/foo.h"
  ```

---

## 4. Platform Configuration

Settings inside `platform` are merged with the top-level settings:

```json
{
  "link": ["common"],
  "platform": {
    "windows": { "link": ["foo_win"] },
    "linux":   { "link": ["foo_linux"] },
    "macos":   { "link": ["foo_macos"] }
  }
}
```

On Windows the link line becomes:

```text
common foo_win
```

On Linux:

```text
common foo_linux
```

Platform-specific files can also live directly under:

```text
vendor/windows/lib/libfoo_win.a
vendor/linux/lib/libfoo_linux.a
```

---

## 5. Cross-Platform Status

The compiler now:

- finds `g++` / `clang++` / `c++` on `PATH`;
- uses `.exe` on Windows and no suffix elsewhere;
- separates Windows link flags from POSIX `-pthread -lm -ldl`;
- supports `platform` sections in extension manifests.

Full cross-platform support is still limited by:

- `Lib/Code/vendor` SDL3 / FFmpeg / freetype binaries are Windows builds;
- Windows resources (`.rc`, icons, `windres`) are Windows-only;
- there is no Linux/macOS CI verification yet;
- third-party libraries must provide per-platform `include` / `lib` / DLL or `.so`.

For portable extensions:

1. use standard C++ and avoid Windows APIs;
2. place platform libraries under `vendor/<platform>/`;
3. declare different `link` entries in `platform`;
4. keep platform differences in the extension's C++ layer, not in the Vox API.

---

## 6. Suggested Extension Layout

```text
Lib/extension/mylib/
├─ _init_.v
├─ vox.json
├─ include/
│  └─ mylib.h
├─ src/
│  └─ mylib.cpp
├─ lib/
│  └─ libthirdparty.a
└─ vendor/
   ├─ windows/
   │  ├─ include/
   │  └─ lib/
   └─ linux/
      ├─ include/
      └─ lib/
```

---

## 7. Current Limitations

- The manifest supports fixed fields only; arbitrary build scripts are not supported.
- There is no dependency resolution between extensions.
- Dependencies are not downloaded automatically.
- Only ABI is checked; broader API compatibility is not.
- Automatic deployment of dynamic libraries is not implemented.
- Windows/MinGW is still the primary development and verification platform.

These are the next areas to address for a mature extension ecosystem.
