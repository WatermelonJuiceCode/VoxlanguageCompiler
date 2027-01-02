# Type Concatenation Notes (Must Read)
> Revised against the current compiler (Nov 2026). The old statement that "`+` does no implicit conversion at all" is no longer fully accurate. The rules below are authoritative.

## 1. Cases requiring explicit `(string)` cast
`+` is treated as concatenation **only when exactly one operand is `string`**. The following types **cannot** be concatenated directly; an explicit cast is mandatory:
```vox
int n = 42;
bool ok = true;

// ❌ TypeException
string a = "n = " + n;
string b = "ok = " + ok;

// ✅
string c = "n = " + (string)n;
string d = "ok = " + (string)ok;
```
This applies to:
- Numeric types: `int` / `int64` / `uint32` / `double` / `float` / `byte`
- `bool`
- Regular objects unknown to the compiler (classes without `_string_()` implementation)

## 2. Cases allowing implicit concatenation
### 2.1 `char`
```vox
string s = "x" + 'a';   // "xa"
```

### 2.2 `List` / `FinalList` / `Dict` / `FinalDict`
Containers are automatically serialized via runtime `vox_str()`:
```vox
Debug.log("list = " + [1, 2, 3]);       // list = [1, 2, 3]
Debug.log("dict = " + {"a": 1});        // dict = {a: 1}
```

### 2.3 Classes implementing `_string_()`
```vox
class Foo {
    public string _string_() { return "foo"; }
}

Foo f = new Foo();
Debug.log("x" + f);   // xfoo
```

### 2.4 Nullable type `T?`
When nullable types participate in `+`, `null` resolves to empty string `""`, with a **warning**:
```vox
string? maybe = null;
Debug.log("x" + maybe);   // outputs "x" + implicit concat warning
```
This is not an error, but do **not** rely on `null → ""` as business logic.

## 3. `+=` is stricter than `+`
`+=` **does not** use the implicit conversion paths for `List` / `char` / `_string_()` above. It only accepts `string`:
```vox
string s = "x";

s += "y";        // ✅
s += 1;          // ❌ Requires s += (string)1;
s += 'a';        // ❌ Requires s += (string)'a';
s += [1, 2];     // ❌ Explicit stringify required
```
`s += maybe;` for nullable types hits the warning branch (null → empty string), while raw numbers, chars and containers still error.

## 4. Variadic `*string` is the formatting channel
`*string` is not arithmetic. It means "format all arguments to text before passing", powered internally by `vox_str()`:
```vox
Debug.log("x = ", 1, ", ok = ", true, ", pi = ", 3.14);

void trace(*string parts) {
    Debug.log(parts);
}
trace("count=", 3);
```
This is why `Debug.log(...)` accepts any stringifiable value. This behaviour does **not** make `"a" + 1` legal.

## 5. Unknown type `?` / `any` remains an unchecked blind spot
If type inference yields `?` (or a variable is declared `any`), concatenation checks are skipped:
```vox
any a = 1;
Debug.log("x" + a);   // Runs, but do not rely on it; compiler cannot know the real type
```
This is a known hole in type checking, not officially supported concatenation for `any`. Cast to a concrete type for reliable behaviour.

## 6. Other operators
`-`, `*`, `/`, `%` will error immediately if either operand is `string`. Strings only support `+` and `+=` for concatenation (`+=` accepts only string).

## 7. Quick Reference Table
| Expression | Result |
| ---- | ---- |
| `"x" + "y"` | ✅ |
| `"x" + 'a'` | ✅ |
| `"x" + 1` | ❌ Requires `(string)1` |
| `"x" + true` | ❌ Requires `(string)true` |
| `"x" + [1, 2]` | ✅ Auto `vox_str` |
| `"x" + {"a": 1}` | ✅ Auto `vox_str` |
| `"x" + foo` (with `_string_`) | ✅ |
| `"x" + maybe` (`string?`) | ✅ + warning |
| `s += 1` / `s += 'a'` | ❌ Explicit cast required |
| `Debug.log("x", 1, true)` | ✅ (`*string` formatting) |
| `"x" + someAny` | ⚠️ Runs, type-check blind spot |