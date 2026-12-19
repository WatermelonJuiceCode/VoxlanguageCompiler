# Program Arguments for vox run (2.4.0)

`vox run` now forwards arguments after the source file to the Vox program, like Python:

```powershell
vox run testArgparse.v --hot input.txt output.txt --verbose --count 3 --name "Water Melon"
```

Output:

```text
input   =  input.txt
output  =  output.txt
verbose =  true
count   =  3
name    =  Water Melon
```

## Rules

- Vox options before the first program argument are still recognized (`--hot`, `--debug`, `-O`, `-v`, ...).
- From the first non-option argument onward, **all** remaining arguments are passed to the program verbatim.
- Use `--` for program arguments that begin with `-`:

```powershell
vox run showargs.v --hot -- --verbose -d "a b"
```

- `vox build` does not run the program and keeps rejecting program arguments.
- Normal runs and `--hot` use the same forwarding logic.
