# `Reactive` Reactive Variables

## What is `Reactive`?

`Reactive` is a **killer feature in Vox that revolutionizes the traditional development experience**. It's similar to the "reactive state" in frontend frameworks (Vue, React), or SwiftUI's `@State`.
In traditional programming, if you want a variable's change to update the UI, you have to manually call `updateUI()` after each modification. In Vox, you just declare a `Reactive` variable — **the moment it changes, all logic listening to it is automatically triggered.**

## How to Use `Reactive`?

In Vox, declaring reactive variables is extremely elegant. You can use the `@reactive` annotation, or explicitly declare the `Reactive<T>` generic:

```vox
using Code;

// Method 1: Syntactic sugar (recommended)
@reactive
int progress = 0;

// Method 2: Native generic
Reactive<string> status = "loading";

// 1. Register a listener (triggered when progress changes)
progress.onChange((newValue) => {
    Debug.log($"Progress changed! Current value: {newValue}%");
    // You can directly write UI update code here — no setInterval polling needed!
});

// 2. Modify it, and the callback triggers automatically
progress = 50;  // Output: Progress changed! Current value: 50%
progress = 100; // Output: Progress changed! Current value: 100%
```

### Why Can It Participate in Arithmetic Like a Normal Variable?
You might wonder: `progress` is now a `Reactive<int>` object — can I still do `progress = progress + 10;` or `if (progress > 50)`?
**Absolutely!**
Vox and the underlying C++ perfectly smooth over the differences, letting you use it just like a normal `int`:
```vox
int nextStep = progress + 10; // Automatically implicitly converted to a plain int for arithmetic
```

---

## How Is `Reactive` Implemented?

The few lines of code you type in Vox trigger a **storm of operator overloading and closure dispatch** at the C++ level. It has no garbage collection or virtual machine overhead — it's all achieved through extreme compile-time magic.

### 1. Core Structure: A Variable with a "Listener Queue"
In `vox_runtime.h`, `Reactive<T>` is a very lean template class:

```cpp
template <typename T>
class Reactive {
    T _value; // The actual data
    std::vector<std::function<void(const T&)>> _listeners; // Listener queue

public:
    Reactive(T initial = T{}) : _value(initial) {}
    // ...
};
```
It has one extra `_listeners` array compared to a plain `T`, used to store everyone interested in it.

### 2. Intercepting Assignment: `operator=`
When you write `progress = 50;` in Vox, the backend doesn't simply modify memory — it calls the overloaded assignment operator:

```cpp
    Reactive& operator=(const T& newValue) {
        if (_value != newValue) { // Only notify if the value actually changed
            _value = newValue;
            for (auto& listener : _listeners) {
                listener(_value); // Execute all callbacks in turn
            }
        }
        return *this;
    }
```
This is the soul of reactivity — **"data interception."**

### 3. Perfect Disguise: `operator T()`
If you write `int x = progress + 10;`, how does the compiler know to treat `Reactive` as a plain `int` for arithmetic?
Because we provide an implicit type conversion:

```cpp
    operator T() const { return _value; }
```
With this line, C++ automatically unwraps `Reactive<int>` into a plain `int` wherever an `int` is needed.

### 4. Function Registration and Type Inference
When you write `progress.onChange((val) => {...})`, as soon as the Vox compiler sees `.onChange` during parsing, it automatically looks up the variable's type. Once it determines `progress` is `int`, it infers `(val)` as `int`.
`onChange` returns a listener handle that can later be passed to `removeChange`:
```cpp
    template <typename F>
    int onChange(F&& cb) {
        std::function<void(const T&)> wrapper = [cb = std::forward<F>(cb)](const T& val) {
            if constexpr (std::is_invocable_v<F, Any>) {
                cb(Any(val)); // If Vox inferred any, automatically box it
            } else {
                cb(val);      // If Vox inferred int, pass the raw type directly
            }
        };
        int id = _nextListenerId++;
        _listeners.push_back({id, std::move(wrapper)});
        return id;
    }

    void removeChange(int id) { /* remove by handle */ }
    void offChange(int id)    { removeChange(id); }
    void clearChange()        { _listeners.clear(); }
```
`onChange` **appends** a listener; it does not replace existing ones. The caller and the callee can both register listeners without conflict.

### 5. Parameter Passing Restrictions and `ref` Strong References
If you want to pass a reactive variable to another function, **you must use the `ref` keyword** (or a `Reactive<T>` parameter will automatically be coerced to a reference).
```vox
void watchProgress(ref Reactive<int> p) {
    p.onChange((val) => Debug.log($"Global listener: {val}"));
}
```
You can also use the `@reactive` parameter syntax (`ref` may be omitted):
```vox
void watchProgress(@reactive int p) {
    p.onChange((val) => { Debug.log($"Global listener: {val}"); });
}

watchProgress(ref progress);
```
Because if passed by value, C++ will copy the entire object. When the original variable changes, the copied instance knows nothing about it, and the listener becomes ineffective. Vox's underlying parameter generator `vox_gen_param` forcibly appends `&` to `Reactive<T>`, ensuring you always pass by reference.

> An `@reactive` parameter is effectively `Reactive<T>&`; call it with `ref progress`, because it is a reference parameter.
> If a function will be called repeatedly, register the listener once during setup, or use the returned handle with `removeChange(id)` at the right time to avoid duplicate listeners.

---

## Why Use `Reactive` Instead of `any`?

Some might ask: "Can't `any` hold everything too, and then just write a loop that keeps checking?"
`any` is runtime **type erasure** (heavy, requires heap allocation); `Reactive` is compile-time **template specialization** (extremely light, zero heap allocation). It only executes bound logic at the exact moment the value changes, perfectly embodying the **Event-Driven** philosophy.

If you're writing games or GUIs, try abandoning polling in `while(true) { draw(); }` and switch to `Reactive`:
```vox
@reactive
int playerHp = 100;

playerHp.onChange((hp) => {
    if (hp <= 0) Debug.log("Game Over!");
    uiProgressBar.setValue(hp);
});
```
This is how modern development should look!