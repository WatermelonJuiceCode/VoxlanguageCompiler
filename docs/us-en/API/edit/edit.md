# Input Validation (edit.v)

`Code.edit` is a small family of validators for variables and parameters. They do not collect input; they check a value at the moment it is assigned or passed. A value that is out of range, null, too long, too short, or not in an allowed list raises a `ValueException` with a readable message. The usual form is Vox's `->` constraint expression.

```vox
using Code;
using Code.edit;
```

---

## 1. Minimal Example

```vox
using Code;
using Code.edit;

int score -> edit.Range[0, 100] = 60;
score = 80;                        // accepted
Debug.log(score);                  // 80

string name -> edit.NonNull & edit.MinSize[2] & edit.MaxSize[10] = "Vox";
Debug.log(name);                   // Vox
```

Assigning `101` to `score`, or `"V"` to `name`, raises `ValueException` at the assignment.

---

## 2. Constraint Syntax

```vox
T name -> Validator[args...] = default;
```

- `Validator` can be `edit.Range`, `edit.MaxSize`, a built-in, or your own class.
- The brackets hold **constructor arguments only**; the compiler passes the current value of the variable as the first argument automatically.
- Chain validators with `&`. They run left to right, and the first failure throws.
- Works on local variables, globals, fields, and function parameters.

```vox
void setLevel(int level -> edit.Range[1, 5]) {
    Debug.log(level);
}

string mode -> edit.Equal["r", "w"] & edit.Literal["r", "w"] = "r";
```

---

## 3. Built-in Validators

| Class | Constructor parameters | Check | On failure |
|---|---|---|---|
| `Range` | `number, minNumber, maxNumber` | `minNumber <= number <= maxNumber` | `ValueException` |
| `NonNull` | `text` | Is not null | `ValueException` |
| `MaxSize` | `text, maxNumber` | Byte length `<= maxNumber` | `ValueException` |
| `MinSize` | `text, minNumber` | Byte length `>= minNumber` | `ValueException` |
| `Equal` | `text, *string goalTexts` | Matches one of the listed strings | `ValueException` |
| `Equal` | `num, *int64 goalNums` | Matches one of the listed integers | `ValueException` |
| `Equal` | `num, *double goalNums` | Matches one of the listed doubles | `ValueException` |
| `Literal` | `text, *string IDETexts` | Always passes (placeholder) | Never |
| `LiteralArguments` | `variable, *Dict<string, string> arguments` | Always passes (placeholder) | Never |
| `IDE` | — | Base class for all validators | — |

> The first parameter (`number` / `text` / `num`) is the constrained variable itself. Do **not** pass it yourself in a constraint expression.

### 3.1 `edit.Range`

```vox
int age -> edit.Range[0, 150] = 18;

age = 30;    // accepted
age = -1;    // ValueException
age = 999;   // ValueException
```

- Both bounds are inclusive.
- Works with integer values; negative bounds such as `edit.Range[-10, 10]` are fine.

### 3.2 `edit.NonNull`

```vox
string id -> edit.NonNull = "abc";
```

- Rejects only `null`. **An empty string `""` is accepted.**
- Combine with `edit.MinSize[1]` if empty strings must also be rejected.

### 3.3 `edit.MaxSize` / `edit.MinSize`

```vox
string username -> edit.MinSize[3] & edit.MaxSize[16] = "vox";
```

- Length is `string.size()`, i.e. **bytes**, not characters. A Chinese character usually takes 3 bytes, so `edit.MaxSize[10]` fits roughly three of them.
- Either bound can be used alone.
- `MinSize` currently reuses the `MaxSize` wording in its exception (“is greater than ...”). Catch and re-raise if you need an accurate message.

### 3.4 `edit.Equal`

```vox
string mode -> edit.Equal["r", "w"] = "r";

// Both int and int64 work directly with the integer overload
void setLevel(int64 level -> edit.Equal[1, 2, 3]) {
    Debug.log(string(level));
}
setLevel(1);

// The double overload supports fractional candidates
double ratio -> edit.Equal[0.5, 1.5, 2.5] = 0.5;
ratio = 1.5;
```

- There are separate overloads for `string`, `int64`, `int`, and `double`; the variable's static type normally chooses one.
- `double` candidates may be fractional (`0.5`, `1.5`, etc.), and reassigning an integer literal to either an `int` or `int64` variable no longer produces overload ambiguity.
- An empty allow-list means every value fails.
- String comparison is exact: case-sensitive and no automatic `trim()`.

### 3.5 `edit.Literal` / `edit.LiteralArguments`

```vox
string mode -> edit.Literal["r", "w"] & edit.Equal["r", "w"] = "r";
```

- `Literal` performs **no check**; it only marks the expected literals in a schema, that is, it is for **IDE purposes**.
- The actual restriction comes from `Equal` on the same line, which is why they are often paired.
- `LiteralArguments` is a typed argument-table placeholder and also accepts anything, and is also meant **for the IDE to see**.
- Neither is a security check; they never block a value.

---

## 4. Custom Validators

Subclass `edit.IDE` and write a constructor whose first parameter is the value and whose remaining parameters are the bracket arguments:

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

int n -> Even = 4;   // accepted
n = 5;               // ValueException: must be even
```

- Raise `ValueException(...)` on failure; it propagates from the assignment or call site.
- Keep the constructor fast — it runs on every assignment.

---

## 5. Using Them Directly

The classes can also be constructed as one-shot checks:

```vox
edit.Range range = new edit.Range(5, 0, 10);      // accepted
edit.MaxSize limit = new edit.MaxSize("hi", 3);   // accepted
```

The first argument is the value to check, followed by the validator's own parameters. The object has no further use; validation happens during construction, and an invalid value raises `ValueException` on the `new` line.

---

## 6. Notes & Limitations

- **Runtime checks**: constraints run on assignment, argument passing, and field writes — not at compile time. Avoid long `Equal` lists in hot loops.
- **Byte-based lengths**: `MaxSize` / `MinSize` count UTF-8 bytes, not Unicode characters. Count characters yourself if that is what the rule means.
- **`NonNull` allows empty strings**: it only tests for `null`; whether `""` is valid is up to your logic.
- **Exception type is `ValueException`**: catch it with `try` / `catch` and translate to a friendlier message if needed.
- **`Literal` and `LiteralArguments` always pass**: They are just schema placeholders and for the IDE to see, don't mistakenly think they can restrict input.
- **Validators never modify the value**: they only read and check. No clamping, no trimming.
