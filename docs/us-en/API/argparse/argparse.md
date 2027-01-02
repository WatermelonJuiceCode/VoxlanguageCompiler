# Command-Line Arguments (argparse.v)

`Code.argparse` is an `argparse`-style command-line parser: declare positional arguments, options, flags and subcommands, then call `parseArgs()` to get a `Namespace`. Help text, `-h` / `--help`, short-option bundling, environment fallbacks and nested subcommands are built in.

```vox
using Code;
using Code.argparse;
```

> Call through the `argparse.` prefix, e.g. `argparse.ArgumentParser` or `argparse.Namespace`.

## 1. Minimal Example

```vox
using Code;
using Code.argparse;

argparse.ArgumentParser p = new argparse.ArgumentParser("greet", "Say hello");
p.addArgString("name", "who to greet");
p.addFlag("--shout", "-s", "upper-case the greeting");
p.addOptInt("--times", "-n", "how many times", 1);

argparse.Namespace args = p.parseArgs();
if (!args.isDone()) {
    string line = "Hello, " + args.getString("name") + "!";
    if (args.getBool("shout")) { line = line.toUpper(); }

    int n = args.getInt("times");
    for (int i = 0; i < n; i++) { Debug.log(line); }
}
```

Running `greet Alice -s -n 2` prints the upper-cased greeting twice. With no arguments or with `--help`, the parser prints an error or the help and makes `isDone()` return `true`.

## 2. Creating a Parser

```vox
argparse.ArgumentParser p1 = new argparse.ArgumentParser("mytool");
argparse.ArgumentParser p2 = new argparse.ArgumentParser("mytool", "Do something useful");
```

| Method | Returns | Description |
|---|---|---|
| `prog()` | `string` | Program name used in usage text |
| `description()` | `string` | Description shown in help |
| `hasOption(string name)` | `bool` | Whether a long or short name is registered |

Every parser automatically registers `-h` / `--help`; do not add it yourself.

## 3. Positional Arguments

Positionals consume non-option tokens in declaration order.

| Method | Description |
|---|---|
| `addArgString / addArgInt / addArgInt64 / addArgDouble(name, help="")` | Required string / int / int64 / double |
| `addArgStringOptional / addArgIntOptional / addArgInt64Optional / addArgDoubleOptional(name, help, dft)` | Optional with a default |
| `addArgStringVariadic / addArgIntVariadic(name, help="")` | List swallowing all remaining tokens; read with `getList()` |
| `addArgStringChoices / addArgIntChoices(name, help, choices)` | Required and restricted to `choices` |
| `addArgStringOptionalChoices(name, help, dft, choices)` | Optional, defaulted and restricted |

```vox
p.addArgString("input", "input file path");
p.addArgStringOptional("target", "build target", "all");
p.addArgStringVariadic("files", "one or more input files");

FinalList<string> files = args.getList("files");
string target = args.getString("target");
```

- A variadic positional consumes every remaining token, so declare it last.
- An optional positional before a required one takes the first token and can starve the required one. Use required → optional → variadic order.
- `choices` is a `FinalList<string>` even for integer positionals; write `"1"`, `"2"`, and so on.

## 4. Options and Flags

### 4.1 Regular Options

| Method | Description |
|---|---|
| `addOptString(ln, sn="", help="", dft="")` | String option |
| `addOptInt(ln, sn="", help="", dft=0)` | `int` option |
| `addOptInt64(ln, sn="", help="", dft=0)` | `int64` option |
| `addOptDouble(ln, sn="", help="", dft=0.0)` | `double` option |
| `addFlag(ln, sn="", help="")` | Boolean flag with no value |

```vox
p.addOptString("--output", "-o", "output path", "out.txt");
p.addOptInt("--count", "-c", "repeat count", 1);
p.addOptDouble("--ratio", "-r", "scale ratio", 1.0);
p.addFlag("--verbose", "-v", "verbose output");
```

- The long name `--output` becomes the `Namespace` key `output`; short names are only for matching.
- Values may be written as `--name value` or `--name=value`.
- Flags accept only the bare form. `--verbose=true` is an error.

### 4.2 Required, Environment and Restricted Options

| Method | Description |
|---|---|
| `addOptStringRequired / addOptIntRequired / addOptInt64Required(ln, sn="", help="")` | Error when missing |
| `addOptStringEnv / addOptIntEnv / addOptInt64Env(ln, sn, help, dft, envVar)` | Command line > environment > default |
| `addOptStringChoices(ln, sn, help, dft, choices)` | String option restricted to a set |
| `addOptIntChoices(ln, sn, help, dft, choices)` | Integer option restricted to a set (choices are strings) |

```vox
p.addOptStringRequired("--api-key", "-k", "API key (required)");
p.addOptIntEnv("--port", "-p", "listen port", 8080, "MY_PORT");
p.addOptStringChoices("--level", "-l", "log level", "info",
                      ["debug", "info", "warn", "error"]);
```

- An empty environment variable is treated as unset.
- **Environment values bypass type and `choices` validation.** They go straight into the `Namespace`, and `getInt()` raises `TypeException` if the text is not numeric.
- The default is not checked against `choices`; make sure it is valid yourself.

### 4.3 Repeatable Options

| Method | Description |
|---|---|
| `addOptStringAppend / addOptIntAppend / addOptInt64Append / addOptDoubleAppend(ln, sn="", help="")` | Append one value per occurrence |

```vox
p.addOptStringAppend("--file", "-f", "input file (repeatable)");
// command line: tool -f a.txt -f b.txt
FinalList<string> files = args.getList("file");
```

Repeatable options have no single value; read them with `getList()`, not `getString()` (which returns `""`).

### 4.4 Short Bundles and `--`

```vox
// -v is a flag, -c takes a value
// -vc3  ->  -v -c 3
// -vn2  ->  -v -n 2
```

The parser walks characters from the second one. When it meets an option that needs a value, the rest of the token becomes that value. So `-cv` becomes `-c v` when `-c` takes a value, not `-c -v`. A token whose second character is a digit (such as `-5`) is not an option. A bare `--` makes everything after it positional, which is handy for filenames beginning with `-`.

### 4.5 Mutually Exclusive Groups

```vox
p.addFlag("--json", "", "JSON output");
p.addFlag("--yaml", "", "YAML output");
p.addFlag("--text", "", "text output");
p.addMutuallyExclusive(["--json", "--yaml", "--text"]);          // at most one
// p.addMutuallyExclusiveRequired(["--host", "--port"]);        // exactly one
```

| Method | Description |
|---|---|
| `addMutuallyExclusive(FinalList<string> longNames)` | At most one of these registered options may appear on the command line; returns the group index |
| `addMutuallyExclusiveRequired(FinalList<string> longNames)` | Exactly one of these registered options must appear |

- Group members are registered long option names. An unknown name, fewer than two distinct options, or adding an option to two groups raises `ValueException`.
- Only options **explicitly supplied in argv** count; environment variables and defaults neither trigger conflicts nor satisfy a required group.
- A conflict prints `error: argument ... not allowed with argument ...` and sets `isDone()` to true; a required group with no member also reports an error (it does not throw).
- Repeating the same option on the command line is not treated as two distinct members.
- `helpText()` lists each group and its `(required)` marker.

## 5. Subcommands

```vox
argparse.ArgumentParser addCmd = new argparse.ArgumentParser("add", "add a remote");
addCmd.addArgString("name", "remote name");
addCmd.addArgString("url",  "remote url");

argparse.ArgumentParser remoteCmd = new argparse.ArgumentParser("remote", "manage remotes");
remoteCmd.addSubparser("add", addCmd);

argparse.ArgumentParser git = new argparse.ArgumentParser("git", "A tiny git");
git.addSubparser("remote", remoteCmd);

argparse.Namespace args = git.parseArgs();
if (!args.isDone() && args.hasSubcommand()) {
    argparse.Namespace sub = args.getSubArgs();
    if (sub.getSubcommand() == "add") {
        argparse.Namespace leaf = sub.getSubArgs();
        Debug.log(leaf.getString("name"));
    }
}
```

| Method | Returns | Description |
|---|---|---|
| `addSubparser(string name, ArgumentParser sub)` | — | Register a subcommand |
| `hasSubparsers()` | `bool` | Whether any subcommand is registered |
| `getSubcommand()` | `string` | Chosen subcommand name, or `""` |
| `hasSubcommand()` | `bool` | Whether a subcommand was chosen |
| `getSubArgs()` | `Namespace` | Parsed subcommand result; empty `Namespace` if none |

- Tokens before the subcommand name are handled by the parent; everything after goes to the child. Nesting works.
- Once a subcommand is registered, do not rely on parent positionals. The first non-option token is treated as a subcommand name, and an unknown one is an error.
- If the child prints help or fails, the parent's `isDone()` also becomes `true`.

## 6. Parsing and Help

| Method | Returns | Description |
|---|---|---|
| `parseArgs()` | `Namespace` | Parse process arguments (`vox_arg_list()`) |
| `parseArgs(FinalList<string> argv)` | `Namespace` | Parse the given tokens, program name excluded |
| `helpText()` | `string` | Build the usage and help text |

```vox
argparse.Namespace args = p.parseArgs();
if (args.isDone()) {
    // help or an error was already printed; stop here
}

// Tests can supply their own arguments
argparse.Namespace testArgs = p.parseArgs(["--count", "3", "input.txt"]);
```

- Rough order: fill defaults/environment → locate subcommand → expand bundles → parse options → handle help → assign positionals → check required → dispatch subcommand.
- Errors do **not** throw. The parser prints `error: ...` plus help to stderr and returns an empty result whose `isDone()` is `true`.
- `-h` / `--help` prints help to stdout and marks `isDone()`.
- `helpText()` can be called at any time if you want to control help display yourself.

## 7. `argparse.Namespace`

Results are read by destination name (long name without `--`, or the positional name).

| Method | Returns | When missing |
|---|---|---|
| `has(string dest)` | `bool` | `false` |
| `getString(string dest)` | `string` | `""` |
| `getInt(string dest)` | `int` | `0` |
| `getInt64(string dest)` | `int64` | `0` |
| `getDouble(string dest)` | `double` | `0.0` |
| `getBool(string dest)` | `bool` | `false` |
| `getList(string dest)` | `FinalList<string>` | Empty list |
| `keys()` | `FinalList<string>` | Destinations currently holding scalar values |
| `isDone()` | `bool` | Whether help or an error was handled |

- Options are filled with defaults even when absent, so `has()` is usually `true`. It does **not** report whether the user supplied the option. Use a sentinel default such as `""` or `-1` when provenance matters.
- `keys()` lists scalar destinations only; lists collected purely through `append` do not appear. When `isDone()` is true it may also contain the internal `__exit__` marker.
- `getInt()` on a missing destination returns 0; if the destination exists but holds non-numeric text (for example from an environment fallback), conversion raises `TypeException`.

## 8. Top-level Helpers

| Function | Returns | Description |
|---|---|---|
| `rawArgs()` | `FinalList<string>` | Raw process arguments, program name excluded |
| `programName()` | `string` | Program name the process was started with |
| `rawArgCount()` | `int` | Raw argument count, program name excluded |

Use these for simple cases where a full parser is overkill.

## 9. Notes & Limitations

- **Errors do not throw**: they are reported through stderr plus `isDone()`. Forgetting to check `isDone()` means continuing with an empty result.
- **Automatic help**: every parser owns `-h` / `--help`; do not register those names again.
- **Environment values bypass validation**: `*Env` values skip type and `choices` checks, so validate them after reading.
- **No `double` required / env / choices variants**: accept those as strings and convert yourself.
- **Defaults hide provenance**: `has()` is true for any option with a default. Use a sentinel when provenance matters.
- **Do not mix parent positionals with subcommands**: after registering subcommands, parent positionals are effectively unusable.
- **Bundling edge case**: `-cv` means `-c v` when `-c` takes a value; only consecutive flags expand into separate flags.
- **Fixed help layout**: names longer than 22 characters wrap onto their own line. There is no custom width or section-title API.
- **Names only**: no alias lists, negatable flags, or custom argument/heading groups; mutually exclusive groups are available via `addMutuallyExclusive` / `addMutuallyExclusiveRequired`.
