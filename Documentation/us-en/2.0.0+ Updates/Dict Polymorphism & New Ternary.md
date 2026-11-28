# `Dict` Polymorphism and Modern-Oriented Ternary Expressions

## 1. `Dict` Now Has Polymorphism Too!

### How Does It "Hold Everything"?

In object-oriented programming, we often need a base class container to hold various subclasses. In Vox, `List` has long supported polymorphism, and now **`Dict` fully supports polymorphism as well!**
This means you can easily implement data structures like "equipment inventories" and "character managers" without worrying about the underlying "object slicing" disaster.

### How to Use?

```vox
using Code;

class Animal {
    public string name = "";
    public void speak() { Debug.log(name + " makes a sound"); }
}

class Dog (Animal) {
    public void _init_(string n) { self.name = n; }
    public void speak() { Debug.log(name + " barks: Woof!"); }
}

class Cat (Animal) {
    public void _init_(string n) { self.name = n; }
    public void speak() { Debug.log(name + " meows: Meow!"); }
}

// Use Dict polymorphism to hold different subclasses
Dict<string, Animal> pets = {
    "dog": new Dog("Buddy"),
    "cat": new Cat("Whiskers")
};

// Call directly (automatic polymorphic dispatch)
pets["dog"].speak(); // Output: Buddy barks: Woof!
pets["cat"].speak(); // Output: Whiskers meows: Meow!
```

Without polymorphism support, if you write `Dict<string, Animal>` and initialize it directly, C++ will experience **object slicing**, causing `Dog`-specific data to be lost — or even failing to compile.

---

### How Is It Done Under the Hood?

In Vox's C++ backend, `Dict<K, V>`, just like `List<T>`, automatically maps base classes with subclasses (such as `Animal`) to **`std::shared_ptr<Animal>`**.

Combined with the specialized template in `vox_runtime.h`:
```cpp
// Inside the Dict class
template <typename U>
auto add(const K& k, U&& v) -> std::enable_if_t<
    !std::is_same_v<std::decay_t<U>, V> &&
    std::is_base_of_v<typename vox_element_type<V>::type, std::decay_t<U>>
>
{
    _data[k] = std::make_shared<std::decay_t<U>>(std::forward<U>(v));
}
```
When you push `new Dog(...)` into a `Dict<string, Animal>`, the Vox compiler smartly generates `std::make_shared<Dog>(...)`, which in C++ **automatically upcasts** to `std::shared_ptr<Animal>`. Even if you push a literal like `{"dog": new Dog()}`, the backend loops through the specialized `add` method via a Lambda, perfectly avoiding all type inference pitfalls.

---

## 2. Modern-Oriented Ternary Expressions

### A More Human-Intuitive Syntax

The traditional C-family ternary expression is `condition ? result1 : result2`. To type `?`, your pinky has to stretch across half the keyboard to press `Shift`, and the reading order is "look at the condition first, then the result."

In modern languages (like Python), the `result1 if condition else result2` style is preferred. Not only is it faster to type (all letter keys), but it also **matches the human thought flow of "first look at what you want, then decide what to give."**

**Vox fully supports this modern-oriented ternary expression while preserving your old habits!**

### Comparison of the Two Syntaxes

```vox
int score = 85;

// 1. Modern-oriented Python style (recommended)
string result = "Pass" if score >= 60 else "Fail";

// 2. Traditional C style (fully compatible)
string result2 = score >= 60 ? "Pass" : "Fail";
```
In Vox, both statements generate **exactly the same** underlying C++ code.

---

### Nesting and Precedence

Thanks to the recursive-descent parser, Vox's ternary expressions support very elegant bracket-free nesting. It is naturally **right-associative**, consistent with Python's behavior:

```vox
// Determine the grade level
string grade = "A" if score >= 90 
               else "B" if score >= 80 
               else "C" if score >= 70 
               else "D";
```
Even without any parentheses, it is parsed as:
`"A" if score >= 90 else ("B" if score >= 80 else ...)`, with clear logic that reads as smoothly as prose.

If you want to enhance readability, parenthesized nesting is also fully allowed:
```vox
int x = (a if b else c) if d else e;
```

---

### How Is It Done Under the Hood?

To achieve this magic, the Vox compiler performs a clever **syntactic lowering** in `Parser.h`.

At the end of `parseExpression`, the parser first parses the first half (`result1`), then checks whether the `if` keyword follows:
```cpp
// Core logic
if (check(TokenType::KwIf)) {
    advance(); // Consume the if
    AstNodePtr condition = parseExpression(); // Parse the condition
    eat(TokenType::KwElse); // Consume the else
    AstNodePtr elseExpr = parseExpression();  // Parse result2
    
    // Core: directly stuff Python syntax into the traditional TernaryNode(condition, result1, result2)!
    return std::make_shared<TernaryNode>(condition, cond, elseExpr);
}
```

This means that regardless of which syntax the user writes, the underlying AST (Abstract Syntax Tree) is the same `TernaryNode`. During C++ code generation, Vox automatically handles string-type ambiguity (e.g., safely wrapping mixed `int` and `string` cases into `vox::String`), ultimately producing clean `(cond ? a : b)` on the C++ side.

---

### Summary

From the universal wrapping of `any`, to the polymorphic smart pointers of `List` and `Dict`, to the now-perfect coroutines and syntactic sugar. Vox's design philosophy has always been: **"Leave the minimalism to the developer, leave the hardcore to the compiler."**

Behind these highly modern syntaxes is the powerful template and runtime support of C++20, letting you write code with Python-like silky elegance that runs with native C++ performance!