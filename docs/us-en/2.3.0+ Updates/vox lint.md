# `vox lint` — Naming Check / Fix

## Usage

```powershell
vox lint main.v           # check only; exit code 1 when naming issues exist
vox lint main.v --fix     # rename in place (file-local)
vox lint a.v b.v          # check several files
```

## Rules

| Name shape | Suggestion |
|---|---|
| contains `_` (e.g. `Test_OuTPut`, `my_var`) | variable/function/field → `testOutput`, `myVar` |
| ALL-CAPS with length ≥ 4 (e.g. `FUNC2`) | function → `func2` |
| `class` / `interface` / `enum` / `struct` names | type → PascalCase (`My_Class` → `MyClass`) |
| starts with `_` (e.g. `_init_`, `_index_`) | skipped (internal) |
| already camelCase / PascalCase | untouched |

## Safety

- Only identifiers **in this file** are renamed; strings, comments and `using` / `from`
  import statements are left alone.
- If the target name is already used in the file (e.g. renaming `my_name` to `myName`
  while `myName` already exists), it reports an error and **does not write** the file:

  ```
  main.v:3: error: cannot rename 'my_name' to 'myName': name already used
  ```

- A proposed name that collides with a keyword (e.g. `class`) is also rejected.

## Note

`--fix` is **file-local**: if a class/function is referenced from other files, run
`vox lint --fix` on all project files or update callers manually. Renaming public API
breaks external callers — review the diff before committing.

## Example

```vox
class My_Class {
    public int My_Field = 0;
    public void Do_Thing() { self.My_Field = 1; }
}
void FUNC2() { Debug.log("hi"); }
```

After `vox lint --fix`:

```vox
class MyClass {
    public int myField = 0;
    public void doThing() { self.myField = 1; }
}
void func2() { Debug.log("hi"); }
```
