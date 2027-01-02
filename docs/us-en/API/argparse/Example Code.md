# argparse Example Code

This page is a companion to the [argparse API reference](argparse.md). It covers every public method of `ArgumentParser`, `Namespace`, and the top-level helpers in `Code.argparse`. Examples assume:

```vox
using Code;
using Code.argparse;
```

> Call through the `argparse.` prefix, e.g. `argparse.ArgumentParser` or `argparse.Namespace`. Every parser automatically registers `-h` / `--help`.

## 1. Minimal Runnable Example

```vox
using Code;
using Code.argparse;

argparse.ArgumentParser p = new argparse.ArgumentParser("greet", "Say hello");
p.addArgString("name", "who to greet");       // required positional
p.addFlag("--shout", "-s", "upper-case the greeting");
p.addOptInt("--times", "-n", "how many times", 1);

// parseArgs() reads process arguments; isDone() is true after a parse error or --help
argparse.Namespace args = p.parseArgs();
if (!args.isDone()) {
    string line = "Hello, " + args.getString("name") + "!";
    if (args.getBool("shout")) { line = line.toUpper(); }

    int n = args.getInt("times");
    for (int i = 0; i < n; i++) { Debug.log(line); }
}
```

Save it as `greet.v`, then run `vox run greet.v Alice -s -n 2` to print the upper-cased greeting twice. With no arguments it prints an error to stderr; with `--help` it prints help, and `isDone()` is `true` in both cases.

## 2. Creating a Parser and Reading Metadata

```vox
using Code;
using Code.argparse;

argparse.ArgumentParser p1 = new argparse.ArgumentParser("mytool");
argparse.ArgumentParser p2 = new argparse.ArgumentParser("mytool", "Do something useful");
p2.addOptString("--output", "-o", "output path", "out.txt");

Debug.log(p2.prog());          // mytool
Debug.log(p2.description());   // Do something useful
Debug.log(string(p2.hasOption("--output")));   // true: the long name is registered
Debug.log(string(p2.hasOption("-o")));         // true: the short name is registered too
Debug.log(string(p2.hasOption("--verbose")));  // false
Debug.log(p2.helpText());      // get the usage/help text yourself
```

`prog()` and `description()` return the constructor texts. `hasOption(name)` checks both long and short names. `helpText()` can be called at any time without actually parsing anything.

## 3. Positional Arguments

### 3.1 Required Positionals

```vox
using Code;
using Code.argparse;

argparse.ArgumentParser p = new argparse.ArgumentParser("job");
p.addArgString("name", "job name");
p.addArgInt("count", "repeat count");
p.addArgInt64("size", "size in bytes");
p.addArgDouble("ratio", "scale ratio");

argparse.Namespace a = p.parseArgs(["demo", "3", "9000000000", "1.5"]);
if (!a.isDone()) {
    Debug.log(a.getString("name"));        // demo
    Debug.log(string(a.getInt("count")));  // 3
    Debug.log(string(a.getInt64("size"))); // 9000000000
    Debug.log(string(a.getDouble("ratio"))); // 1.5
    Debug.log(string(a.has("name")));      // true
}
```

Positionals take non-option tokens in declaration order. `getList()` is only for variadic positionals and repeatable options.

### 3.2 Optional Positionals with Defaults

```vox
using Code;
using Code.argparse;

argparse.ArgumentParser p = new argparse.ArgumentParser("optional-positional");
p.addArgStringOptional("label", "label", "default");
p.addArgIntOptional("jobs", "worker count", 4);
p.addArgInt64Optional("limit", "size limit", 100);
p.addArgDoubleOptional("scale", "scale ratio", 0.5);

argparse.Namespace a = p.parseArgs([]);   // all omitted: defaults are used
Debug.log(a.getString("label"));
Debug.log(string(a.getInt("jobs")));
Debug.log(string(a.getInt64("limit")));
Debug.log(string(a.getDouble("scale")));
```

Declare in the order required → optional → variadic. An optional positional placed before a required one takes the first token and can starve the required argument.

### 3.3 Variadic Positionals

```vox
using Code;
using Code.argparse;

argparse.ArgumentParser stringList = new argparse.ArgumentParser("pack");
stringList.addArgStringVariadic("files", "input files");
argparse.Namespace sa = stringList.parseArgs(["a.txt", "b.txt"]);
FinalList<string> files = sa.getList("files");
Debug.log(string(files.size()), " ", files[0]);   // 2   a.txt

argparse.ArgumentParser intList = new argparse.ArgumentParser("sum");
intList.addArgIntVariadic("nums", "numbers");
argparse.Namespace na = intList.parseArgs(["1", "2", "3"]);
FinalList<string> nums = na.getList("nums");    // still read as strings
Debug.log(string(nums.size()), " ", nums[2]);    // 3   3
```

A variadic positional consumes every remaining positional token, so declare it last.

### 3.4 Positionals with Restricted Values

```vox
using Code;
using Code.argparse;

argparse.ArgumentParser modes = new argparse.ArgumentParser("mode");
modes.addArgStringChoices("mode", "build mode", ["fast", "slow"]);
argparse.Namespace ma = modes.parseArgs(["fast"]);
Debug.log(ma.getString("mode"));

argparse.ArgumentParser levels = new argparse.ArgumentParser("level");
levels.addArgIntChoices("level", "level number", ["1", "2"]);
argparse.Namespace la = levels.parseArgs(["2"]);
Debug.log(string(la.getInt("level")));

argparse.ArgumentParser formats = new argparse.ArgumentParser("format");
formats.addArgStringOptionalChoices("format", "output format", "text", ["text", "json"]);
argparse.Namespace fa = formats.parseArgs([]);   // omitted: default text is used
Debug.log(fa.getString("format"));
```

`choices` has type `FinalList<string>`; write integer choices as strings such as `"1"` and `"2"`.

## 4. Options and Flags

### 4.1 Regular Options and Flags

```vox
using Code;
using Code.argparse;

argparse.ArgumentParser p = new argparse.ArgumentParser("basic");
p.addOptString("--output", "-o", "output path", "out.txt");
p.addOptInt("--count", "-c", "repeat count", 1);
p.addOptInt64("--limit", "-l", "size limit", 100);
p.addOptDouble("--ratio", "-r", "scale ratio", 1.0);
p.addFlag("--verbose", "-v", "verbose output");

argparse.Namespace a = p.parseArgs([
    "--output", "result.txt", "--count=3", "--limit", "9000000000",
    "--ratio", "2.5", "-v"
]);
Debug.log(a.getString("output"));
Debug.log(string(a.getInt("count")));
Debug.log(string(a.getInt64("limit")));
Debug.log(string(a.getDouble("ratio")));
Debug.log(string(a.getBool("verbose")));
```

The long name `--output` becomes the destination key `output`; short names only match on the command line. Values may be written as `--name value` or `--name=value`. Flags accept only the bare form (`--verbose=true` is an error).

### 4.2 Required Options

```vox
using Code;
using Code.argparse;

argparse.ArgumentParser p = new argparse.ArgumentParser("auth");
p.addOptStringRequired("--token", "-t", "API token");
p.addOptIntRequired("--count", "-c", "retry count");
p.addOptInt64Required("--limit", "-l", "size limit");

argparse.Namespace a = p.parseArgs([
    "--token", "demo-token", "--count", "2", "--limit", "9000000000"
]);
Debug.log(a.getString("token"));
Debug.log(string(a.getInt("count")));
Debug.log(string(a.getInt64("limit")));
```

If any of these options is missing, the parser prints `error: ...` plus help to stderr and returns an empty result whose `isDone()` is `true`. There is no `double` required variant; accept it as a string and convert yourself when needed.

### 4.3 Environment Fallbacks

```vox
using Code;
using Code.argparse;

argparse.ArgumentParser p = new argparse.ArgumentParser("server");
p.addOptStringEnv("--home", "", "home directory", ".", "VOX_DOCS_HOME");
p.addOptIntEnv("--port", "-p", "listen port", 8080, "VOX_DOCS_PORT");
p.addOptInt64Env("--limit", "-l", "request limit", 100, "VOX_DOCS_LIMIT");

// Precondition: these environment variables are unset or empty; otherwise their values are read
argparse.Namespace a = p.parseArgs([]);
Debug.log(a.getString("home"));
Debug.log(string(a.getInt("port")));
Debug.log(string(a.getInt64("limit")));
```

Precedence is command line > environment variable > default. An empty environment variable counts as unset. **Environment values bypass type and `choices` validation** and go straight into the `Namespace`, so validate them yourself. Defaults are not checked against `choices` either.

### 4.4 Options with Restricted Values

```vox
using Code;
using Code.argparse;

argparse.ArgumentParser p = new argparse.ArgumentParser("logging");
p.addOptStringChoices("--level", "-l", "log level", "info",
                      ["debug", "info", "warn", "error"]);
p.addOptIntChoices("--retries", "-r", "retry count", 1, ["1", "2", "3"]);

argparse.Namespace a = p.parseArgs(["--level", "warn", "--retries", "2"]);
Debug.log(a.getString("level"));
Debug.log(string(a.getInt("retries")));
```

Integer option `choices` are also written as strings. There is no `double` choices variant.

### 4.5 Repeatable Options

```vox
using Code;
using Code.argparse;

argparse.ArgumentParser p = new argparse.ArgumentParser("collect");
p.addOptStringAppend("--file", "-f", "input file");
p.addOptIntAppend("--number", "-n", "number");
p.addOptInt64Append("--big", "-b", "large number");
p.addOptDoubleAppend("--ratio", "-r", "ratio");

argparse.Namespace a = p.parseArgs([
    "-f", "a.txt", "-f", "b.txt", "-n", "1", "-n", "2",
    "-b", "10", "-b", "20", "-r", "0.5", "-r", "1.5"
]);
FinalList<string> files = a.getList("file");
FinalList<string> numbers = a.getList("number");
FinalList<string> bigNumbers = a.getList("big");
FinalList<string> ratios = a.getList("ratio");
Debug.log(string(files.size()), " ", files[0], " ", files[1]);
Debug.log(numbers[0], " ", numbers[1]);
Debug.log(bigNumbers[0], " ", bigNumbers[1]);
Debug.log(ratios[0], " ", ratios[1]);
```

A repeatable option appends one string per occurrence and must be read with `getList()`. `getString()` returns `""` for it.

## 5. Subcommands

```vox
using Code;
using Code.argparse;

argparse.ArgumentParser addCmd = new argparse.ArgumentParser("add", "add a remote");
addCmd.addArgString("name", "remote name");
addCmd.addArgString("url", "remote url");

argparse.ArgumentParser remoteCmd = new argparse.ArgumentParser("remote", "manage remotes");
remoteCmd.addSubparser("add", addCmd);

argparse.ArgumentParser git = new argparse.ArgumentParser("git", "A tiny git");
git.addSubparser("remote", remoteCmd);

Debug.log(string(git.hasSubparsers()));   // true
argparse.Namespace args = git.parseArgs([
    "remote", "add", "origin", "https://example.com/repo.git"
]);
if (!args.isDone() && args.hasSubcommand()) {
    argparse.Namespace remote = args.getSubArgs();
    if (remote.hasSubcommand() && remote.getSubcommand() == "add") {
        argparse.Namespace leaf = remote.getSubArgs();
        Debug.log(leaf.getString("name"), " ", leaf.getString("url"));
    }
}
```

`addSubparser(name, sub)` registers a subcommand; `hasSubparsers()` tells whether any were registered. After parsing, use the parent `Namespace`'s `hasSubcommand()`, `getSubcommand()`, and `getSubArgs()` to descend. Nesting works. Once subcommands are registered, do not rely on parent positionals: the first non-option token is treated as a subcommand name.

## 6. Parsing and Help

```vox
using Code;
using Code.argparse;

argparse.ArgumentParser p = new argparse.ArgumentParser("count");
p.addOptInt("--count", "-c", "repeat count", 1);

argparse.Namespace fromProcess = p.parseArgs();   // parse the real process arguments
if (!fromProcess.isDone()) {
    Debug.log(string(fromProcess.getInt("count")));
}

argparse.Namespace fromList = p.parseArgs(["--count", "3"]);   // test tokens; program name excluded
if (!fromList.isDone()) {
    Debug.log(string(fromList.getInt("count")));               // 3
}

argparse.Namespace help = p.parseArgs(["--help"]);   // help goes to stdout
if (help.isDone()) {
    Debug.log("help has already been printed; do not use the result");
}

Debug.log(p.helpText());   // get the help text yourself at any time
```

Errors do not throw: the parser prints an error and help to stderr, then returns an empty result with `isDone() == true`. `-h` / `--help` prints help to stdout and marks `isDone()`.

## 7. Reading a Namespace

```vox
using Code;
using Code.argparse;

argparse.ArgumentParser p = new argparse.ArgumentParser("read");
p.addArgString("name", "name");
p.addFlag("--verbose", "-v", "verbose output");
p.addOptInt("--count", "-c", "count", 1);
p.addOptInt64("--limit", "-l", "limit", 100);
p.addOptDouble("--ratio", "-r", "ratio", 1.0);
p.addOptStringAppend("--tag", "-t", "tag");

argparse.Namespace a = p.parseArgs(["vox", "-v", "-t", "a", "-t", "b"]);
Debug.log(string(a.has("name")));         // true
Debug.log(a.getString("name"));           // vox
Debug.log(string(a.getInt("count")));     // 1 (default)
Debug.log(string(a.getInt64("limit")));   // 100 (default)
Debug.log(string(a.getDouble("ratio")));  // 1 (default)
Debug.log(string(a.getBool("verbose")));  // true
FinalList<string> tags = a.getList("tag");
Debug.log(string(tags.size()));           // 2

FinalList<string> ks = a.keys();
foreach (string k; k in ks) {
    Debug.log("key: ", k);                // scalar destinations only
}
Debug.log(string(a.isDone()));            // false
```

- `has()` is usually `true` for options with defaults, so it does **not** prove the user supplied the option. Use a sentinel default such as `""` or `-1` when provenance matters.
- `getList()` reads variadic positionals and append options; `getString()` does not read lists.
- `keys()` lists scalar destinations only. When `isDone()` is `true`, the list may include the internal `__exit__` marker.
- For a missing destination, `getString()` returns `""`, numeric getters return `0`, `getBool()` returns `false`, and `getList()` returns an empty list. If the destination exists but holds non-numeric text (for example from an environment fallback), `getInt()` raises `TypeException`.

## 8. Top-Level Helpers

```vox
using Code;
using Code.argparse;

// These three helpers read the current process arguments directly; no ArgumentParser is needed
FinalList<string> raw = argparse.rawArgs();   // program name excluded
string program = argparse.programName();      // program name used to start the process
int count = argparse.rawArgCount();           // raw argument count, program name excluded

Debug.log(program);
Debug.log(string(count));
Debug.log(string(raw.size()));
if (count > 0) { Debug.log(raw[0]); }
```

## 9. Coverage Check

This module exposes no public constants; defaults come from the `add*` method parameters. Every method below appears in a `vox` code block above:

| Group | Methods covered | Example sections |
|---|---|---|
| `ArgumentParser` construction and metadata | `new argparse.ArgumentParser(prog)`, `new argparse.ArgumentParser(prog, desc)`, `prog`, `description`, `hasOption`, `helpText` | 1, 2, 6 |
| Required positionals | `addArgString`, `addArgInt`, `addArgInt64`, `addArgDouble` | 3.1 |
| Optional positionals | `addArgStringOptional`, `addArgIntOptional`, `addArgInt64Optional`, `addArgDoubleOptional` | 3.2 |
| Variadic positionals | `addArgStringVariadic`, `addArgIntVariadic` | 3.3 |
| Restricted positionals | `addArgStringChoices`, `addArgIntChoices`, `addArgStringOptionalChoices` | 3.4 |
| Regular options and flags | `addOptString`, `addOptInt`, `addOptInt64`, `addOptDouble`, `addFlag` | 1, 4.1 |
| Required options | `addOptStringRequired`, `addOptIntRequired`, `addOptInt64Required` | 4.2 |
| Environment fallbacks | `addOptStringEnv`, `addOptIntEnv`, `addOptInt64Env` | 4.3 |
| Restricted options | `addOptStringChoices`, `addOptIntChoices` | 4.4 |
| Repeatable options | `addOptStringAppend`, `addOptIntAppend`, `addOptInt64Append`, `addOptDoubleAppend` | 4.5 |
| Parsing and subcommand registration | `parseArgs()`, `parseArgs(argv)`, `addSubparser`, `hasSubparsers` | 1, 5, 6 |
| `Namespace` | `has`, `getString`, `getInt`, `getInt64`, `getDouble`, `getBool`, `getList`, `keys`, `getSubcommand`, `hasSubcommand`, `getSubArgs`, `isDone` | 5, 7 |
| Top-level functions | `rawArgs`, `programName`, `rawArgCount` | 8 |

`getSubcommand()`, `hasSubcommand()`, and `getSubArgs()` are `Namespace` methods; the examples call them on the parsed parent result in the subcommand section. Members starting with `_` are parser internals and are not part of the public API covered here.

## Summary

Typical workflow:

1. Create a parser with `new argparse.ArgumentParser(prog, description)`.
2. Register positionals with `addArg*` in required → optional → variadic order, and options with `addOpt*` / `addFlag`, choosing `Required`, `Env`, `Choices`, or `Append` variants as needed.
3. For subcommands, build a parser tree with `addSubparser`.
4. Call `parseArgs()` (or `parseArgs(argv)` in tests) and **check `isDone()` first**.
5. Read values with the `Namespace` `get*` / `getList` methods, keeping in mind that `has()` reflects defaults too.
6. Call `helpText()` when you want to control help display yourself.

Choosing methods: use `addOptString` / `addOptInt*` / `addOptDouble` for ordinary options, `addFlag` for bare switches, `*Required` when the user must provide a value, `*Env` for an environment fallback, `*Append` plus `getList()` for multiple values, and `*Choices` for fixed value sets. Model a group of operations as subcommands rather than stuffing everything into one parser.

Notes: parse errors do not throw; they go to stderr and set `isDone()`, so forgetting to check it means continuing with an empty result. Environment values skip type and `choices` validation. There are no `double` required / env / choices variants. Do not re-register the automatic `-h` / `--help`. Short-option bundles treat the rest of the token as the value when an option needs one (`-vc3` means `-v -c 3`); a bare `--` makes all following tokens positional. Help layout is fixed: there is no custom width, section title, alias list or negatable flag; mutually exclusive groups are available via `addMutuallyExclusive` / `addMutuallyExclusiveRequired`. Always exit early when `isDone()` is true instead of relying on exceptions.
