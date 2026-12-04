# Object-Oriented Containers and "Object Slicing"

## What is "Object Slicing"? (A Classic C++ Pitfall)

Before introducing Vox's feature, let's look at what happens in traditional C++ when you put a subclass into a base class container:

```cpp
class Screen { public: virtual void start() { /* Empty implementation */ } };
class Meun : public Screen { public: void start() override { cout << "START"; } };

Screen a = Meun();       // Assign to a base class object
std::vector<Screen> v;   
v.push_back(Meun());     // Push into a base class container

a.start();               // Only calls Screen's virtual function, outputs nothing
v[0].start();            // Same as above, polymorphism completely fails!
```

**Why does this happen?**
Because `std::vector<Screen>` allocates only enough memory for a `Screen`. When you push a `Meun` into it, C++ mercilessly **"slices off"** the members and vtable unique to `Meun`, keeping only the `Screen` part. What's actually lying in the container is no longer a `Meun`, so `override` naturally stops working.

---

## How Does Vox Solve This Problem?

**In Vox, you don't need to write any pointers, nor do you need to understand underlying heap/stack allocation.**

Behind the scenes, the Vox compiler quietly does something extremely clever: **automatic detection of polymorphic requirements**.

### The Rules Are Very Simple:
1. Classes (or `struct`s) with **no subclasses**: handled by **value semantics** (stored directly in the container, zero overhead).
2. Classes (or `abstract` / `interface`) with **subclasses**: handled by **reference semantics** (automatically replaced with smart pointers `std::shared_ptr` under the hood).

### Let's Put It into Practice

```vox
using Code;

class Screen {
    void start() {
        Debug.log("Screen START");
    }
}

class Meun(Screen) {
    override void start() {
        Debug.log("Meun START");
    }
}

List<Screen> screens = [];
Meun meun = new Meun();

// Push in a subclass (Vox silently wraps it as shared_ptr)
screens.add(meun); 

// Iterate and call
foreach (Screen s in screens) {
    s.start(); // Output: Meun START
}
```

**The C++ Code Vox Generates Under the Hood**:
```cpp
class Meun : public Screen { ... }; // Meun inherits from Screen

// Vox detects that Screen has subclasses, automatically upgrading List<Screen> to a smart pointer list
vox::List<std::shared_ptr<Screen>> screens;

// The original add is replaced with make_shared
screens.add(std::make_shared<Meun>(meun));

// The original s.start() automatically becomes ->start() dynamic binding
screens[i]->start(); 
```

---

## Why Is This a "Stroke of Genius"?

### 1. Completely Eliminates "Object Slicing" Errors
In C++, the compiler won't stop you from writing `std::vector<Screen>`. If you get it wrong, it compiles fine but runs incorrectly.
In Vox, you never need to manually write `shared_ptr` — the compiler sees that `Screen` has subclasses and automatically avoids the slicing trap for you. **It turns C++'s runtime pitfalls into compile-time automatic decisions.**

### 2. Perfectly Balances Performance and Flexibility
* If you write `class Point` (with no class inheriting from it), `List<Point>` remains pure contiguous memory (`std::vector<Point>`), even faster than Java/C#'s reference arrays.
* If you're doing game development, writing `class Entity` and having `Player` and `Enemy` inherit from it, `List<Entity>` automatically becomes `List<shared_ptr<Entity>>`, with smooth polymorphism.

### 3. Memory Is Absolutely Safe
Using raw pointer containers in C++ is extremely dangerous (prone to dangling pointers and memory leaks). Vox automatically allocates `std::shared_ptr`, which has automatic reference counting. When the `List` is destroyed, or `clear()` is called, the memory of internal objects is automatically released.

---

## Comparison with Other Languages

| Language | Polymorphism Implementation Inside Containers | Development Experience |
| :--- | :--- | :--- |
| **C++** | Must manually write `std::vector<std::shared_ptr<Base>>` | Easy to forget, leading to silent slicing |
| **Java / C#** | All classes are passed by reference (store pointers) | Simple, but even small objects frequently trigger heap allocation and GC |
| **Python** | Everything is a `PyObject*` pointer | Extremely flexible, but with enormous runtime overhead |
| **Vox** | **Compile-time dynamic inference**: polymorphism when subclasses exist, value copy when they don't | **Both zero-overhead and absolutely safe** |

## Summary

In Vox, you simply write `List<BaseClass>` intuitively, then directly `add(subclassInstance)`. The remaining memory allocation, dynamic binding, and slicing prevention work are all handled by the compiler behind the scenes.

This is not only a dimensional strike against C++ object slicing, but also a perfect embodiment of Vox's philosophy of "write low-level hardcore code with minimalist syntax."