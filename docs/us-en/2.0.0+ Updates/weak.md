# `weak` Weak References — The Blade That Cuts Through Memory Leaks

## Introduction: Why Do We Need `weak`?

In traditional C++ development, memory leaks are every programmer's nightmare. Although Vox doesn't have a massive GC (garbage collector) (see [Why not use GC](<../Some questions/Why not use GC.md>)), it relies on C++'s excellent **reference counting (`std::shared_ptr`)** at the low level to achieve a perfect closed loop of "objects are reclaimed immediately once no longer in use."

However, reference counting has a fatal flaw: **Circular Reference**.

If object A strongly references object B, and object B strongly references object A, their reference counts will always be 1. Even if the main program has long abandoned A and B, the memory can never be released.

**The `weak` keyword is Vox's ultimate blade for severing this deadlock!**

---

## What Happens Without `weak`? (Disaster Scene)

Let's suppose you're writing a parent-child node scenario in Vox:

```vox
using Code;

class Child {
    public string name = "Child";
    public Parent parent = null; // ★ Strong reference to parent
}

class Parent {
    public string name = "Parent";
    public Child child = null;   // ★ Strong reference to child
}


Parent p = new Parent();
Child c = new Child();

// Mutual references
p.child = c;
c.parent = p;

// At this point, even if you clear the main variables:
p = null;
c = null;

// ❌ Disaster strikes: Parent and Child's reference counts remain locked at 1, memory is completely leaked!
// They can never trigger destruction and stay in memory forever.
```

---

## How to Use `weak`?

In Vox, using `weak` is outrageously simple. You just need to prefix the `weak` keyword when declaring class fields or variables, and the low level will automatically turn it into an **"observer that does not increment the reference count."**

```vox
class Child {
    public string name = "Child";
    // ★ Core: Use weak to declare the parent node
    public weak Parent parent = null; 
}
```

**Complete Test Case:**
```vox
using Code;

class Node {
    public string name = "Node";
}

class Container {
    public weak Node child = null; // ★ Weak reference
}


Container c = new Container();
Node n = new Node();

c.child = n; 

if (c.child != null) {
    Debug.log("Exists: ", c.child.name); 
}

n = null; // Destroy the only strong reference

// ✅ Successful output: because child is only a weak reference, once n is destroyed, child automatically detects it!
if (c.child == null) {
    Debug.log("Object safely destroyed, no dangling pointer!");
}
```

---

## When to Use `weak`?

Remember one golden rule: **"If A owns B, A uses a strong reference; if B merely remembers A, B uses a weak reference."**

1. **Bidirectional parent-child binding**: The parent strongly references the child (because the parent manages the child); the child weakly references the parent (the child should not decide the parent's fate).
2. **Circular linked list / Doubly linked list**: `next` uses a strong reference, `prev` uses a weak reference.
3. **Observer pattern / Listeners**: When the observed object holds a reference to the observer, a weak reference should typically be used to prevent the observed object from clinging to memory.

---

## How Is It Implemented Under the Hood? (Hardcore Magic)

Behind Vox's minimalist syntax lies C++20's extremely hardcore **automatic unwrapping** and **memory overloading**.

### 1. Automatically Replaced with `std::weak_ptr`
When the Vox compiler sees `weak Node child`, `mapTypeToC` automatically translates it into the low-level `std::weak_ptr<Node>`.

Meanwhile, to prevent errors from stuffing stack objects into smart pointers, Vox automatically registers this `Node` class into the "has subclasses" set, forcing `Node`'s lifecycle to be managed by `std::shared_ptr`.

### 2. Automatic Locking (Sparing You C++'s Tedium)
In C++, `std::weak_ptr` cannot access members directly with `->`; you must first call `.lock()`.
To spare Vox users this tedium, we hijack it at the compiler level:

When you write in Vox:
```vox
c.child.name
```
The Vox compiler automatically generates low-level C++ code:
```cpp
c.child.lock().get()->name
```
`lock()` safely promotes the weak reference to a strong reference. If the object is long dead, `lock()` returns empty, `.get()` returns `nullptr`, safely intercepting it and completely eliminating dangling pointers.

### 3. Smart Null Checking
To work with `weak`'s null checking, Vox specially specializes `vox_truthy` and `vox_is_null` at the low level for `std::weak_ptr`:

```cpp
// If it's a weak_ptr, check whether it has expired (whether the object has been destroyed)
if constexpr (VoxIsWeakPtr<U>::value) {
    return v.expired();
}
```

When you write `if (c.child != null)` in Vox, what actually executes underneath is `!c.child.expired()` — extremely precise and safe.

---

## Summary

After adding `weak`, Vox's memory management model is completely closed loop:
- **No GC stutter**.
- **No heap memory leaks**.
- **No C++ dangling pointers or tedious syntax**.

By merely adding one word, you gain advanced memory safety comparable to Rust and Swift! Vox's design philosophy is once again perfectly validated: **leave the minimalism to the developer, leave the hardcore to the compiler.**