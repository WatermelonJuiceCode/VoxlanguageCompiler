# edit Example Code

This page is a companion to the [edit API reference](edit.md). It covers every built-in validator in `Code.edit`: `Range`, `NonNull`, `MaxSize`, `MinSize`, `Equal` (string / `int64` / `double` overloads), `Literal`, `LiteralArguments`, and their base class `IDE`. Examples start with:

```vox
using Code;
using Code.edit;
```

The usual form is Vox's `->` constraint expression, `T name -> Validator[constructor args...] = initial value;`. The brackets hold **everything except the first constructor parameter**; the compiler passes the variable's current value as the first argument. Chain validators with `&`; they run left to right. A failed check throws `ValueException`.

## 1. Minimal Runnable Example

```vox
using Code;
using Code.edit;

// Initializers below are valid; later assignments are checked again
int score -> edit.Range[0, 100] = 60;
score = 80;
Debug.log(score);   // 80

string name -> edit.NonNull & edit.MinSize[2] & edit.MaxSize[10] = "Vox";
Debug.log(name);    // Vox
```

Assigning `101` to `score`, or `"V"` to `name`, raises `ValueException` at that assignment. The failure examples below put invalid assignments inside `try` / `catch` so the demo continues running.

## 2. `edit.Range`

```vox
using Code;
using Code.edit;

int age -> edit.Range[0, 150] = 18;
age = 30;   // accepted (both bounds are inclusive)
Debug.log(age);

try {
    age = -1;   // below the lower bound
} catch (ValueException e) {
    Debug.log("negative value rejected");
}

try {
    age = 151;  // above the upper bound
} catch (ValueException e) {
    Debug.log("value above the upper bound rejected");
}

int temperature -> edit.Range[-10, 10] = 0;   // bounds may be negative
temperature = -5;
Debug.log(temperature);
```

`Range` has constructor signature `(int number, int minNumber, int maxNumber)` and constraint form `edit.Range[min, max]`. It works with integer ranges, and both bounds are included.

## 3. `edit.NonNull`

```vox
using Code;
using Code.edit;

string id -> edit.NonNull = "abc";
id = "vox";
Debug.log(id);

// NonNull only rejects null; an empty string is accepted
string optionalText -> edit.NonNull = "abc";
optionalText = "";
Debug.log(string(optionalText.size()));   // 0

// Combine with MinSize if empty strings must be rejected too
string requiredText -> edit.NonNull & edit.MinSize[1] = "abc";
requiredText = "x";
Debug.log(requiredText);
```

`NonNull` has constructor signature `(string text)` and constraint form `edit.NonNull`. It only tests for `null`.

## 4. `edit.MaxSize` and `edit.MinSize`

```vox
using Code;
using Code.edit;

string username -> edit.MinSize[3] & edit.MaxSize[16] = "vox";
Debug.log(username);   // length between 3 and 16 bytes

try {
    username = "ab";                    // too short: 2 bytes
} catch (ValueException e) {
    Debug.log("too short, rejected");
}

try {
    username = "this-name-is-too-long"; // too long: 21 bytes
} catch (ValueException e) {
    Debug.log("too long, rejected");
}

string nick -> edit.MaxSize[8] = "vox";    // upper bound only
string code -> edit.MinSize[2] = "ab";     // lower bound only
Debug.log(nick, " ", code);
```

`MinSize` has constructor signature `(string text, int minNumber)` and `MaxSize` has `(string text, int maxNumber)`. Length comes from `string.size()` and counts **UTF-8 bytes**, not Unicode characters; a Chinese character usually takes 3 bytes. `MinSize` currently reuses the `MaxSize` exception wording ("is greater than ..."); catch and re-raise it if the exact message matters.

## 5. `edit.Equal`: Three Overloads

```vox
using Code;
using Code.edit;

// String overload
string mode -> edit.Equal["r", "w"] = "r";
mode = "w";
Debug.log(mode);

// int overload: ordinary int and int64 both work directly in constraints
void setLevel(int level -> edit.Equal[1, 2, 3]) {
    Debug.log(string(level));
}
setLevel(1);
try { setLevel(4); } catch (ValueException e) {
    Debug.log("integer not in the allow-list rejected");
}

// double overload: fractional candidates such as 0.5 and 1.5 are supported
double ratio -> edit.Equal[0.5, 1.5, 2.5] = 0.5;
ratio = 1.5;
Debug.log(string(ratio));
try { ratio = 4.0; } catch (ValueException e) {
    Debug.log("double not in the allow-list rejected");
}

try {
    mode = "x";
} catch (ValueException e) {
    Debug.log("value not in the allow-list rejected");
}
```

The three constructor signatures are `(string text, *string goalTexts)`, `(int64 num, *int64 goalNums)`, and `(double num, *double goalNums)`. The constraint forms shown above are `edit.Equal["r", "w"]`, `edit.Equal[1, 2, 3]`, and `edit.Equal[1.0, 2.0, 3.0]`. String comparison is case-sensitive with no automatic `trim()`. An empty allow-list rejects every value.

## 6. `edit.Literal` and `edit.LiteralArguments`

```vox
using Code;
using Code.edit;

// Literal is only an IDE/schema marker and always passes; Equal does the real restriction
string mode -> edit.Literal["r", "w"] & edit.Equal["r", "w"] = "r";
Debug.log(mode);

// LiteralArguments accepts anything; *Dict<string, string> carries a typed argument table
Dict<string, string> meta = {"source": "config", "format": "text"};
string token -> edit.LiteralArguments[meta] = "demo";
Debug.log(token);
```

`Literal` has constructor signature `(string text, *string IDETexts)`, and the template class `LiteralArguments` has `(T variable, *Dict<string, string> arguments)`. Both **always pass** and only provide literal or argument-table information to the IDE / schema. They are not a security check; pair `Literal` with `edit.Equal`, as in the example, to actually restrict values.

## 7. Custom Validator: Subclass `edit.IDE`

```vox
using Code;
using Code.edit;

class Even(edit.IDE) {
    self _init_(int num) {
        if (num % 2 != 0) {
            raise ValueException("must be even");
        }
    }
}

int n -> Even = 4;   // valid initial value
Debug.log(n);

try {
    n = 5;           // assignment invokes Even's constructor
} catch (ValueException e) {
    Debug.log("odd value rejected");
}
```

A custom validator subclasses `edit.IDE`; its constructor's first parameter is the checked value, and the remaining parameters correspond to the `->` bracket arguments. Raise `ValueException(...)` on failure. The constructor runs on every assignment, argument passing, or field write, so keep it fast. `edit.IDE` itself is just a marker base class and stores nothing.

## 8. Constructing Validators Directly

```vox
using Code;
using Code.edit;

// The first argument is the value to check, followed by the validator's own parameters.
// An invalid value throws ValueException on the new line.
edit.Range rangeCheck = new edit.Range(5, 0, 10);
edit.MaxSize sizeCheck = new edit.MaxSize("hi", 3);
edit.NonNull notNullCheck = new edit.NonNull("abc");
edit.MinSize minSizeCheck = new edit.MinSize("abc", 2);

Debug.log("direct validator construction passed");
```

A directly constructed validator has no later use; checking happens during construction. This form is handy for one-shot checks or tests; prefer `->` constraints on variables and parameters.

## 9. Notes & Limitations

- Checks run on assignment, argument passing, and field writes — not at compile time. Avoid long `Equal` lists in hot loops.
- `MaxSize` / `MinSize` count UTF-8 bytes, not Unicode characters.
- `NonNull` accepts empty strings; combine it with `MinSize[1]` if empty strings are invalid.
- Failures raise `ValueException`; catch it and translate to a friendlier message if needed.
- `Literal` and `LiteralArguments` always pass and are only schema / IDE placeholders.
- Validators never modify the value: no clamping and no automatic `trim()`.
- This module has no top-level functions and no public constants; its public surface is the validator classes and their constructors listed in section 10.

## 10. Coverage Check

`Code.edit` has no top-level functions and no public constants. Each class's only public entry is its constructor; the table lists both the direct-construction and constraint forms. Every name appears in a `vox` code block:

| Class / constructor overload | Where it appears in code | Example sections |
|---|---|---|
| `edit.Range(int number, int minNumber, int maxNumber)` | `new edit.Range(...)`, `edit.Range[...]` | 1, 2, 8 |
| `edit.NonNull(string text)` | `new edit.NonNull(...)`, `edit.NonNull` | 1, 3, 8 |
| `edit.MaxSize(string text, int maxNumber)` | `new edit.MaxSize(...)`, `edit.MaxSize[...]` | 1, 4, 8 |
| `edit.MinSize(string text, int minNumber)` | `new edit.MinSize(...)`, `edit.MinSize[...]` | 1, 3, 4, 8 |
| `edit.Equal(string text, *string goalTexts)` | `edit.Equal["r", "w"]` | 5, 6 |
| `edit.Equal(int64 num, *int64 goalNums)` | `edit.Equal[1, 2, 3]` (through an `int64` parameter) | 5 |
| `edit.Equal(double num, *double goalNums)` | `edit.Equal[1.0, 2.0, 3.0]` | 5 |
| `edit.Literal(string text, *string IDETexts)` | `edit.Literal["r", "w"]` | 6 |
| `edit.LiteralArguments(T variable, *Dict<string, string> arguments)` | `edit.LiteralArguments[meta]` | 6 |
| `edit.IDE` | `class Even(edit.IDE)` | 7 |

## Summary

Typical workflow: import `Code.edit` → add `T x -> Validator[...] = valid initial value` to the variable, field, or parameter → let checks run automatically on later assignments and calls → catch `ValueException` with `try` / `catch (ValueException e)` and convert it to a business message. For one-shot checks, construct a validator directly with `new edit.Range(...)`.

Choosing methods: use `Range` for integer ranges; `NonNull` for strings that must not be `null`, paired with `MinSize[1]` if they must not be empty; `MinSize` / `MaxSize` for byte-length bounds; `Equal` for a fixed allow-list (string, integer, and double overloads; see the implementation notes in section 9 for the current integer/double caveats); `Literal` / `LiteralArguments` only as IDE/schema hints, never as validation; subclass `edit.IDE` for domain-specific rules.

Notes: constraints are runtime checks, not compile-time checks. Lengths are UTF-8 bytes, not characters. `NonNull` accepts empty strings. `Literal` and `LiteralArguments` always pass. Validators are read-only (no clamping or trimming). Avoid long `Equal` lists in hot loops. All failures raise `ValueException`. The examples start with valid initial values and then assign invalid values inside `try` blocks to demonstrate rejection.
