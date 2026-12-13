# `vox fmt` — Source Formatter

## Usage

```powershell
vox fmt main.v                 # format in place
vox fmt main.v --check         # check only; exit code 1 if the file would change (CI friendly)
vox fmt main.v --diff          # show which lines --check would change
vox fmt main.v --stdout        # print to stdout instead of writing
vox fmt main.v --verify        # verify that formatting is token-safe (never writes)
vox fmt main.v --braces        # add braces around single-statement if/else/loop bodies
vox fmt a.v b.v game.v         # format several files at once
```

## What it does

- Normalizes indentation (4 spaces) and line breaks after `;`, `{`, `}`
- Normalizes spacing: `Debug.log( "x" )` → `Debug.log("x")`, `a==b` → `a == b`
- Control-flow spacing: `if(x)` → `if (x)`
- `ref const` → `const ref`
- Line comments: `//print` → `// print`
- Keeps blank lines (collapses runs to one)


`--check` also prints the reason, e.g. `(missing trailing newline)` or `3 line(s) changed`.

## What it deliberately does not do

Formatting **only changes whitespace and layout, never the code itself**:

- **No renaming.** `Test_OuTPut` stays `Test_OuTPut`. Renaming is a refactor: it can
  collide with existing names, affect other files or break public API — it belongs in a
  separate `vox lint --fix` / `vox rename` command.
- No statements are added or removed, and string/char/comment contents are preserved
  (line comments only gain a single space).
- Single-statement `if` / `for` bodies do not get braces by default; pass `--braces`
  to add them (only braces are inserted, no other token changes).

## Safety guarantee

Before writing, `vox fmt` re-lexes the original source and the formatted result and
compares every token (type + raw text). If a single token differs, it refuses to write
and reports an internal check failure. Interpolated strings (`$"..."`), triple-quoted
strings, raw strings and `/- ... -/` comments are preserved verbatim.

## Example

Before:

```vox
using  Code  ;
//print Hello World!
  Debug.log( "Hello World!");
if(x==1) Debug.log("one");
else Debug.log("other");
```

After:

```vox
using Code;
// print Hello World!
Debug.log("Hello World!");
if (x == 1) Debug.log("one");
else Debug.log("other");
```


## Long lists and dictionaries

A list or dictionary literal longer than 100 columns with top-level commas is expanded:

```vox
File[] files = [
    new File("./zip/AstNodes.h"),
    new File("./zip/exception.h"),
    new File("./zip/Parser.h")
];
```

Short literals stay on one line; commas inside nested calls do not trigger wrapping.


Block expressions wrap on semicolons, not commas:

```vox
int value = (
    string first = "one";
    string second = "two";
    Debug.log(first, second);
    first + second
);
```

Commas inside calls or lambdas such as `Debug.log(a, 2)` stay on one line.


## Separator rules

`vox fmt` distinguishes literal types instead of splitting every comma:

| Syntax | Separator | Behavior |
|---|---|---|
| List literal | `,` | Splits only top-level elements |
| Dictionary literal | `,` | Splits only top-level entries |
| Block expression | `;` | `(a = 1; b = 2; a + b)` wraps by statements |
| Function call arguments | none | `Debug.log(a, b)` stays on one line |
| Lambda parameters | none | `(int a, int b) => ...` stays on one line |

### Lambda commas

```vox
List<int(int)> fs = [
    (int a) => Debug.log(a, 2),
    (int b) => Debug.log(b, 3)
];
```

The comma inside `Debug.log(a, 2)` does not trigger a line break.

### Block expression

```vox
int value = (
    string first = "one";
    string second = "two";
    Debug.log(first, second);
    first + second
);
```

Block expressions wrap on semicolons; `Debug.log(first, second)` stays on one line.

### When wrapping happens

- The line is longer than 100 columns;
- A list/dictionary has at least one top-level comma;
- A block expression has at least one top-level semicolon;
- Short literals stay on one line.

`vox fmt` only changes whitespace/layout. It does not repair missing commas, parentheses, or invalid `.new` syntax; the compiler still reports those errors.

Running `vox fmt --check` again should report `unchanged`.
