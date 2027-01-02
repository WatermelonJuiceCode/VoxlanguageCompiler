# Hot Reload: Statement-Level Incremental Compilation (2.5.0)

In 2.5.0, `vox run file.v --hot` no longer recompiles the whole app part for every edit. Suitable Vox statements are generated as small independent translation units and their object files are cached by content. Only changed statements, the enclosing control-flow skeleton whose call list changed, and refreshed runtime line metadata are recompiled.

## Covered cases

For apps not using `fullApp`:

- Statements in the top-level `main` flow (including top-level `while` / `if`)
- Statements inside top-level loop/conditional blocks
- Statements inside zero-argument app free functions
- Editing one leaf statement such as `window.draw.*`, an assignment, or a call reuses all other statement units

## Not split (falls back to the previous path — still correct, just not statement-incremental)

- Projects defining `class` / `struct` / exception classes, or using `Dynamic`, `Signal`, `Reactive`, `Task`/coroutines that require `fullApp`
- Statements inside lambdas, nested functions, `for` / `foreach` / `try` blocks (to preserve local scopes)
- Statements containing `return` / `break` / `continue` directly; they stay in their original function/loop while adjacent simple statements can still be split
- Free functions with parameters, and class methods

## Behavior and limitations

- Statement units have stable path-based names. Editing only an expression inside an existing statement recompiles that statement helper, not the enclosing control-flow skeleton.
- Adding/removing a statement changes the paths of following siblings, so the parent control-flow skeleton and following statement units are recompiled; previously compiled states hit the cache.
- Runtime traceback file/line/source metadata is refreshed on every rebuild; statement units never keep stale line numbers.
- Existing hot-reload behavior (window restart, hot-exit fix, GPU/DLL handling) is preserved; `vox build` is unaffected.

## Measured reference

On this Windows machine, a small `Code.window` program (fill + draw.text + loop):

| Operation | Old hot reload | Statement-level incremental (warm cache) |
|---|---|---|
| Edit the string in an existing draw statement | about 11–12 s | about 4.7–5.1 s |
| Add one draw.rect line | about 11–12 s | about 6–7 s first time; switching back can hit cache in about 2–3 s |
| Remove the added draw.rect line | about 11–12 s | about 2–3 s (cache hit) |

Statement helpers now compile directly from the prefix header by default instead of generating/loading the ~200 MB prefix PCH. On this machine, a small `Code.time` program measured about 14.9 s -> 6.1 s for cold first compile and about 5.7 s -> 2.6 s for a rebuild after editing the split loop. The table above was measured with the earlier PCH path and was not re-run for large window projects. Set `VOX_HOT_USE_PCH=1` to restore the old PCH route for very large module sets. Absolute times depend on project size and compiler cache state.

## Related docs

[How to Install Vox Compiler on Linux and macOS](../How%20to%20Install%20Vox%20Compiler%20on%20Linux%20and%20macOS.md) · [Cross Compilation](../Cross%20Compilation.md) · [Compiler Environment Variables](../Environment%20Variables.md)

## fullApp progress and macOS prefix PCH

Class/struct programs take the fullApp path. `--hot` now prints flushed stages such as `[vox hot] preparing hot reload build ...`, `[vox hot] compiling and linking hot application (fullApp)...` and `[vox hot] hot application built in ...s` so a long compile is distinguishable from a hang. On macOS the stable fullApp prefix is cached as a content-hashed Clang PCH (`vox_fullapp_prefix_<hash>.hpp.gch`), so later edits normally recompile only the changing program suffix. The first edit builds the PCH (a few extra seconds); later rebuilds were about 12 s versus 15-18 s for the full TU, depending on VM load. Set `VOX_HOT_NO_FULL_PCH=1` to disable it. The fullApp pre-build also skips module chunk objects that its DLL link never uses. With the Windows module cache moved aside to simulate a cold start, the first `test-104.v --hot` took about 26.4 s total (`modbuild=0.01s`, hot application 15.97 s, `compile=22.28s`), less than the same environment's `vox build` at about 32.8 s.
