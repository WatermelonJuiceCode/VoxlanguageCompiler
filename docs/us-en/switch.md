# `switch` Statement — Smart Matching and Type Dispatch

## What is `switch`?

`switch` is Vox's syntax for **multi-branch selection**, but unlike traditional C/C++, it's not "only compares integers, must write `break`." Vox's `switch` blends **pattern matching**, **type checking**, and **conditional guards** — underneath, it's an **extremely efficient conditional dispatch tree**.

## How to Use?

The most basic `switch` looks just like in C-family languages:

```vox
using Code;

int score = 85;

switch (score) {
    case 100: Debug.log("Perfect score!");
    case 90:  Debug.log("Excellent");
    case 60:  Debug.log("Pass");
    default:  Debug.log("Other");
}
```

But the true power of Vox's `switch` lies in its **`when` guard clauses**. They allow a single `switch` to carry both "equality matching" and "conditional evaluation" capabilities.

---

## Three Core Features

### Feature 1: `when` Conditional Guards

Every `case` can be followed by a `when ...` clause. The branch executes only when **the `switch` value matches the `case` AND the `when` condition is true**.

```vox
any today = "Wednesday";
int xiaoMingAge = 18;

switch (today) {
    case "Monday" when xiaoMingAge == 12: 
        Debug.log("Yes");                      
        // Only executes when today == "Monday" AND xiaoMingAge == 12
}
```

### Feature 2: `when` Type Checking

This is the killer feature of Vox's `switch`. If a **type name** follows `when` (`int`, `string`, `SomeClass`, etc.), it automatically becomes an `is` type check. Perfect for handling `any` variables.

```vox
any userInput = 42;

switch (userInput) {
    case userInput when int: 
        Debug.log("User input is an integer");       // Only executes when userInput's value type is int
    case userInput when string:
        Debug.log("User input is a string");
    case userInput when List<int>:
        Debug.log("User input is a list of integers");
}
```

### Feature 3: `when` Combined Conditions

`when` supports combining **type checks** and **ordinary expressions** with `&&` / `||`:

```vox
switch (today) {
    case "Wednesday" when string && xiaoMingAge == 18:
        Debug.log("Let's go!");  
        // today == "Wednesday" && today is a string && xiaoMingAge == 18
}
```

---

## Complete Example: All Three Features Together

```vox
using Code;

void classify(any value, int age) {
    switch (value) {
        case 0: 
            Debug.log("Zero value");
        case 1 when age < 18: 
            Debug.log("1, and a minor");
        case 1 when age >= 18: 
            Debug.log("1, but an adult");
        case value when int && age >= 18: 
            Debug.log("Other integer, adult");
        case value when string && age < 18: 
            Debug.log("String input from a minor");
        case value when List<int>: 
            Debug.log("List of integers");
        default when age == 0:
            Debug.log("Age is 0");
        default:
            Debug.log("All other cases");
    }
}
```

## `default when ...`: The Fallback of Fallbacks

`default` can also carry a `when` guard. It checks the `when` condition further when **no `case` matches**:

```vox
switch (score) {
    case 100: Debug.log("Perfect");
    case 90:  Debug.log("Excellent");
    default when score >= 60: Debug.log("Pass");    // Not 100/90, but >= 60
    default: Debug.log("Fail");                    // None of the above
}
```

---

## No `break` Needed

The traditional C-family `switch` has an infuriating feature: **fallthrough**. You must manually write `break;` at the end of each block, otherwise execution slides into the next case.

**Vox's `switch` has no concept of `break`.** Each `case` is completely independent — once matched, the block executes and jumps out directly. This eliminates the classic "forgot to write break causing logic errors" bug from the ground up.

---

## How Is It Implemented Under the Hood?

Although Vox's `switch` looks extremely powerful, it doesn't generate `switch-case` underneath (because C++'s `switch` doesn't support strings or type checks). The Vox compiler **lowers it into a chain of if/else if**.

### 1. Generated Structure

`Parser::parseSwitch` generates a `SwitchNode`, where each branch is a `SwitchCase { value, whenCond, body }`.

`SwitchNode::toC()` generates roughly this structure:

```cpp
{
    auto _vox_switch_val = <expr>;
    if (vox_truthy(_vox_switch_val == <case1.value>) && vox_truthy(<case1.whenCond>)) {
        <case1.body>
    }
    else if (vox_truthy(_vox_switch_val == <case2.value>) && vox_truthy(<case2.whenCond>)) {
        <case2.body>
    }
    // ...
    else if (vox_truthy(<defaultCase.whenCond>)) {
        <default.body>
    }
    else {
        <default.body>
    }
}
```

### 2. How Does `when int` Become an `is` Check?

When a type name follows `when`, `Parser` recognizes it as an `IsNode`:

```cpp
if (isType) {
    std::string typeName = parseTypeName();
    whenCond = std::make_shared<IsNode>(expr, typeName, current().line);
    // ...
}
```

And `IsNode::toC()` generates `vox::vox_is_type(expr, "int")` underneath, which goes through `Any`'s runtime type-erasure mechanism.

### 3. Why Not Use a Real `switch`?

Because Vox's `switch` needs to support:

- String comparison (C++ `switch` doesn't support)
- Type checking (`is int` / `is SomeClass`)
- Complex `when` guard expressions

None of these can be done with C++'s native `switch`, so generating an `if/else if` chain is the only correct choice. The trade-off is that **jump table optimization** is unavailable (C++ compilers do jump table optimization for dense integer `case`s), but for the vast majority of scenarios, the performance of an `if/else if` chain is more than sufficient.

---

## When Should You Use `switch`?

| Scenario | Recommendation |
|---|---|
| **Type dispatch for `any` variables** | ⭐⭐⭐ `switch` + `when Type` is a perfect match |
| **Equality matching (numbers / strings)** | ⭐⭐⭐ Prettier than `if (x == a) else if (x == b)` |
| **Multi-condition combined checks** | ⭐⭐ `when` supports chaining `&&` / `||` |
| **Dense integers (state machines, protocol parsing)** | ⭐⭐ Consider hand-writing `if/else if`, or use lookup tables |
| **Needing fallthrough** | ❌ Vox doesn't support fallthrough; write multiple `case`s sharing logic explicitly |

### Typical Scenario 1: Type Dispatch

```vox
void render(any obj) {
    switch (obj) {
        case obj when Button: 
            (Button)obj.draw();
        case obj when Label:
            (Label)obj.draw();
        case obj when Image:
            (Image)obj.draw();
        default:
            Debug.log("Unknown UI component");
    }
}
```

### Typical Scenario 2: HTTP Status Codes

```vox
switch (statusCode) {
    case 200 when jsonBody != null:
        parseJson(jsonBody);
    case 200:
        Debug.log("Success but no content");
    case 404:
        Debug.log("Page not found");
    case statusCode when statusCode >= 500:
        Debug.log("Server error: " + string(statusCode));
    default:
        Debug.log("Unknown status code: " + string(statusCode));
}
```

### Typical Scenario 3: State Machine

```vox
@reactive string state = "idle";

switch (state) {
    case "idle" when hasInput:
        state = "running";
    case "running" when isFinished:
        state = "done";
    case "done":
        state = "idle";
}
```

---

## Pitfalls You Might Overlook Due to the Lowering

Because the backend is an `if/else if` chain, there are a few rules to remember:

### Pitfall 1: The `value` After `case` Can Be Any Expression

```vox
int base = 100;
switch (score) {
    case base + 10: Debug.log("110");
    case base - 10: Debug.log("90");
}
```

This would be wrong in a traditional `switch` (`case` must be a compile-time constant), but in Vox it's completely fine — it's just an ordinary `==` comparison.

### Pitfall 2: `expr` Inside `when` Is the Original Value of `switch (expr)`

```vox
switch (today) {
    case "Monday" when today == "Monday":  
    // ↑ The today here is not re-evaluated; it references the value of the switch expression itself
}
```

So inside `when`, you can safely use the type check on `expr` (`when int` is equivalent to `when is int`), and you can also reference external variables.

### Pitfall 3: `default` Is Not Necessarily the Last Fallback

Because `default` can also carry `when`, **theoretically a `case` can follow `default`**:

```vox
switch (x) {
    case 1:        Debug.log("1");
    default when x > 100: Debug.log("Greater than 100");
    case 2:        Debug.log("2");    // case 2 here is still valid!
}
```

During lowering, `case 2` gets inserted after `default`'s `if` and before the `else`, so the logic is completely correct. But **this is strongly discouraged** — anyone reading the code will get a headache.

### Pitfall 4: Performance Slightly Degrades When Used with `any`

`when int` is `vox::vox_is_type(expr, "int")` underneath, involving `Any`'s type-erasure comparison (`typeid` comparison). This is somewhat more expensive than a native `if (x == 5)`, but usually within acceptable limits.

---

## Summary

Vox's `switch` is a **lightweight pattern matcher**:

- **`case value`** → equality comparison
- **`case value when expr`** → equality + guard
- **`case value when Type`** → equality + type check
- **`case value when Type && expr`** → equality + type + guard combination
- **`default when expr`** → fallback condition
- **`default`** → ultimate fallback

It doesn't have destructuring like Rust (`Some(x)` / tuple expansion), nor full pattern matching like Python 3.10. But for type dispatch of `any`, common state machines, and multi-condition selection, it's already elegant enough and powerful enough.

And none of this requires writing `break` — **forgetting to write break is a nightmare, and in Vox that nightmare will never exist**.