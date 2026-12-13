# From Import

Starting with 2.3.0, Vox supports `from ... using ...`. It lets you pull **only the names you need** out of a module or package, so you can use them without a `Module.` prefix.

It is closer to Python's `from module import name` than to `import module` — the latter corresponds to Vox's `using module;`.

---

## The three ways to import

| Form | What it brings in | How to use it |
|------|-------------------|---------------|
| `using A;` | The module A itself (a namespace) | `A.foo()`, `new A.Bar()` (prefixed) |
| `using A.*;` | Every public top-level symbol of A | `foo()`, `new Bar()` (unprefixed) |
| `from A using foo;` | The **named** public symbols of A | `foo()` (unprefixed) |

`from` does not dump the whole module into your file the way `.*` does, so name clashes are rarer and it is easier to see where each name comes from.

---

## Basic syntax

```vox
from <module path> using <name>;
```

You can import one name, several names, or everything with `*`:

```vox
using Code;

from Code.random using Random;                 // one name
from Code.random using (Random, shuffle);      // several names
from Code.time using now, sleep;               // parentheses are optional
from Code.time using (                         // parentheses are required for
    now,                                       // a multi-line list
    sleep
);
from Code.random using *;                      // wildcard: same as using Code.random.*;
```

> Module paths may use `.` or `/` (filesystem style):
> `from Code/window using Color;` is the same as `from Code.window using Color;`,
> and `using Code/window.*;` is the same as `using Code.window.*;`.
> An optional `.v` / `.voxs` suffix is ignored.

After importing, use the name directly — no prefix:

```vox
from Code.time using now;

int64 t = now();
```

### Rules for the name list

- Separate names with commas.
- Parentheses may be omitted; but **if you break the list across lines, use parentheses**.
- `*` means "all public top-level symbols" and is equivalent to `using <module path>.*;`.

---

## Three kinds of module paths

### 1. Dotted module paths (most common)

```vox
from Code.window using Window;
from window.screen using Screen, ScreenGroup;
from Code.window.screen using Screen;
```

- The full path `Code.window.screen` always works.
- After `using Code.window;`, the shorter `window.screen` also works (alias expansion).
- The `Code.` prefix may be omitted: the compiler falls back to `Code.window.screen`.

### 2. Relative directories (based on the current file's directory)

| Form | Meaning |
|------|---------|
| `.` | The package in the current directory (`_init_.v`, or `<dirname>.v`) |
| `.sub` | The `sub` submodule in the current directory (`sub.v` or `sub/`) |
| `..` | The package in the parent directory |
| `../..` | The package two levels up |
| `../../..` | Three levels up, and so on |
| `..sub` / `../sub` | The `sub` submodule in the parent directory |

```vox
from . using rootFn;          // rootFn from the current directory package
from .sub using subFn;        // subFn from ./sub
from .. using rootFn;         // rootFn from the parent directory package
from ../.. using topFn;       // two levels up
from ..utils using utilFn;    // ../utils
```

### 3. Relative files / submodules

```vox
from ..GameNode using GameNode;     // ../GameNode.v
from .Player using Player;          // ./Player.v
from ..levels.level1 using Level1;  // ../levels/level1.v
```

Resolution order:

- For a submodule path such as `.sub` or `..GameNode`: first `<path>.v`, then `<path>/_init_.v` (if the directory has no `_init_`, then `<path>/<dirname>.v`).
- For a package path such as `.` or `..`: the `_init_.v` inside that directory (or `<dirname>.v`).

---

## Common questions

### Does `from .. using GameNode;` import a module?

No. It takes the **symbol named `GameNode`** (a class, function, constant, enum, ...) out of **the package in the parent directory** (`../_init_.v`, or `../<dirname>.v`), and the symbol is then used without a prefix.

```vox
from .. using GameNode;

GameNode n = new GameNode();   // direct use
n.update();
```

This requires the parent package to actually export `GameNode`. Otherwise you get:

```text
NameException: module '..' has no public symbol 'GameNode'
```

If your `GameNode` lives in `../GameNode.v` (a file, not in the parent package's `_init_.v`), use the form below.

### Does `from ..GameNode using GameNode;` take GameNode out of the GameNode file?

Yes. The module path is `..GameNode`, i.e. `../GameNode.v` (or the `GameNode/` package) in the parent directory; `using GameNode` brings the `GameNode` symbol from that module into the current file.

```vox
from ..GameNode using GameNode;

GameNode n = new GameNode();   // direct use, no prefix
n.update();
```

The difference:

- `from .. using X` → takes `X` from **the parent directory package**
- `from ..GameNode using X` → takes `X` from **the GameNode module in the parent directory**

### How do I keep the `GameNode.` prefix?

`from` is the unprefixed form. To keep a prefix, use `using`:

```vox
using GameNode;

GameNode.GameNode n = new GameNode.GameNode();   // the module name is the namespace
n.say();
```

Note: `using` does **not** accept relative paths. `using ..GameNode;` fails with `Cannot find module '..GameNode'`. Relative paths are only available in `from`. So if a file in a subdirectory wants "module + prefix", either put the module on a searchable path, or write `using sub.GameNode;` from a file at the project root.

### Are imported names global?

They are **file-scoped**: they only apply to the current `.v` file (its functions, classes and top-level code). Other files do not see them and must import what they need. This matches Python.

### Do imported names override a local definition?

No. A clash is a compile-time error:

```text
NameException: name 'foo' is defined more than once:
  - this file
  - module 'mod_a'
```

Importing the same module twice (for example `using X.*;` plus `from X using a;`) is not a conflict.

### Can I import private symbols?

No. `private` functions, classes and variables never appear in the importable list:

```text
NameException: module 'mod_a' has no public symbol 'secretFn'
```

---

## Full example

Layout:

```text
game/
  _init_.v
  GameNode.v
  Bird.v
  levels/
    level1.v
  main.v
```

`game/_init_.v` (this package exposes `boot`):

```vox
using Code;

void boot() { }
```

`game/GameNode.v`:

```vox
using Code;

class GameNode {
    public int id = 0;
    public void update() { }
}

void spawn(GameNode parent) { }
```

`game/levels/level1.v` (in a subdirectory, reaching upwards):

```vox
using Code;

from ..GameNode using GameNode, spawn;   // ../GameNode.v
from .. using boot;                      // the parent directory package

GameNode n = new GameNode();
n.update();
spawn(n);
boot();
```

`game/main.v` (same directory, using `.`):

```vox
using Code;

from .GameNode using GameNode;   // ./GameNode.v
from .Bird using Bird;

GameNode root = new GameNode();
Bird bird = new Bird();
```

---

## Common errors

| Error | Cause | Fix |
|-------|-------|-----|
| `Cannot find module 'xxx'` | Wrong module path, the file does not exist, or the path points at a C++ header (`from` only imports Vox modules) | Check the directory layout; `using` does not accept relative paths |
| `module 'xxx' has no public symbol 'yyy'` | The module has no such public symbol | Check the spelling; make sure it is not `private` |
| `name 'foo' is defined more than once` | Two sources define the same name | Rename one, or use the prefixed `using` form |

---

## Summary

- `from <path> using <name>;` imports the named public symbols, **without a prefix**.
- `from <path> using *;` is equivalent to `using <path>.*;`.
- Paths may be dotted modules (`window.screen`) or relative (`.sub`, `..`, `../..`).
- `from .. using X` takes `X` from **the parent package**; `from ..GameNode using X` takes `X` from **the parent module**.
- Imports are file-scoped; `private` symbols cannot be imported; name clashes are compile-time errors.
