# Variable Read/Write Accessors (2.4.0)

2.4.0 adds `read` / `write` accessors to variable declarations for local variables, global variables, and class fields (including static fields).

```vox
string a : read, write; // readable and writable (default)
string b : read;        // read-only
string c : write;       // write-only
```

Custom read/write bodies:

```vox
int raw = 0;
int count : read { return raw; }, write { raw = value; } = 0;

count = 5;
count += 2;
count++;
Debug.log(count); // 7
```

A `read { ... }` body must return the declared type; a `write { ... }` body has an implicit `value` parameter. Inside an accessor body, referring to the variable itself (or `self.field` for fields) means raw storage and does not recurse into the accessor. Initialization does not invoke custom `write`.

Example:

```vox
string text : read { return "Haha"; }, write { text = value; } = "init";
Debug.log(text); // Haha
text = "changed"; // executes write
```

Assigning to a read-only variable or reading a write-only variable reports a Vox `NameException` pointing at the variable name. Full details: `docs/us-en/Some Syntax/Variable Read-Write Accessors.md`.

## Conflict with constraint expressions

A read/write accessor list (after `:`) cannot be combined with a constraint expression (`->`) on the same variable declaration. `int count : read, write -> edit.Range[0, 100] = 50;` is rejected with a Vox `TypeException` at `->`; only `int count -> edit.Range[0, 100] = 50;` is valid.
